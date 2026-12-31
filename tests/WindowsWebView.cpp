#include <PluginProcessor.h>

#if JUCE_WINDOWS
#include <catch2/catch_test_macros.hpp>
#include <juce_gui_extra/juce_gui_extra.h>

namespace
{
bool waitFor (const std::function<bool()>& condition)
{
    const auto deadline = juce::Time::getMillisecondCounterHiRes() + 15000.0;
    while (! condition() && juce::Time::getMillisecondCounterHiRes() < deadline)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (25);

    return condition();
}

bool waitForJavascript (juce::WebBrowserComponent& browser, const juce::String& expression)
{
    // The callback may outlive a timeout. Keep its state independent of the stack.
    const auto result = std::make_shared<std::optional<bool>> (false);
    return waitFor ([&] {
        if (! result->has_value())
            return false;
        if (result->value())
            return true;

        result->reset();
        browser.evaluateJavascript (expression, [result] (auto evaluation) {
            const auto* value = evaluation.getResult();
            *result = value != nullptr && static_cast<bool> (*value);
        });
        return false;
    });
}
}

TEST_CASE ("Windows WebView2 renders the editor and relays parameters", "[webview]")
{
    PluginProcessor processor;
    auto* parameter = dynamic_cast<juce::AudioParameterFloat*> (processor.getParameters().getFirst());
    REQUIRE (parameter != nullptr);

    auto editor = std::unique_ptr<juce::AudioProcessorEditor> (processor.createEditor());
    REQUIRE (editor != nullptr);
    editor->addToDesktop (juce::ComponentPeer::windowHasTitleBar);
    editor->setVisible (true);

    auto* browser = dynamic_cast<juce::WebBrowserComponent*> (editor->getChildComponent (0));
    REQUIRE (browser != nullptr);
    REQUIRE (waitForJavascript (*browser, R"JS(
        Boolean(document.querySelector("#product")?.textContent &&
                document.querySelector("#controls [data-param]")?.getBoundingClientRect().width)
    )JS"));

    browser->evaluateJavascript (R"JS(
        void import("./index.js").then(({ getSliderState }) => {
            const { id } = window.__JUCE__.initialisationData.rotaryParameters[0];
            window.acceptanceSlider = getSliderState(id);
            window.acceptanceSlider.setNormalisedValue(0.25);
        })
    )JS");
    REQUIRE (waitFor ([&] { return juce::approximatelyEqual (parameter->getValue(), 0.25f); }));

    parameter->setValueNotifyingHost (0.75f);
    REQUIRE (waitForJavascript (*browser, R"JS(
        Math.abs(window.acceptanceSlider?.getNormalisedValue() - 0.75) < 0.001
    )JS"));
}
#endif
