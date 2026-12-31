#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "PluginUI.h"

namespace
{
std::optional<juce::WebBrowserComponent::Resource> loadResource (const juce::String& path)
{
    const auto name = path == "/" ? juce::String ("index.html") : path.fromFirstOccurrenceOf ("/", false, false);
    for (int i = 0; i < PluginUI::namedResourceListSize; ++i)
    {
        if (name != PluginUI::originalFilenames[i])
            continue;

        int size = 0;
        const auto* data = reinterpret_cast<const std::byte*> (
            PluginUI::getNamedResource (PluginUI::namedResourceList[i], size));
        const auto* mime = name.endsWith (".html")  ? "text/html"
                        : name.endsWith (".css")   ? "text/css"
                        : name.endsWith (".png")   ? "image/png"
                        : name.endsWith (".woff2") ? "font/woff2"
                                                   : "text/javascript";
        return juce::WebBrowserComponent::Resource { { data, data + size }, mime };
    }

    return std::nullopt;
}
}

PluginEditor::PluginEditor (PluginProcessor& owner)
    : AudioProcessorEditor (owner)
{
    auto options = juce::WebBrowserComponent::Options{}
                       .withNativeIntegrationEnabled()
                       .withKeepPageLoadedWhenBrowserIsHidden()
                       .withResourceProvider (loadResource)
                       // The page's heading: PRODUCT_NAME from CMakeLists.txt.
                       .withInitialisationData ("productName", juce::String (JucePlugin_Name))
                       // MIDI learn (midi.js): arm, cancel, forget, and what is mapped where.
                       .withNativeFunction ("midiLearn",
                                            [&owner] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                                                if (!args.isEmpty())
                                                    owner.midiLearn (args[0].toString());
                                                completion ({});
                                            })
                       .withNativeFunction ("midiCancelLearn",
                                            [&owner] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                                                owner.midiCancelLearn();
                                                completion ({});
                                            })
                       .withNativeFunction ("midiForget",
                                            [&owner] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                                                if (!args.isEmpty())
                                                    owner.midiForget (args[0].toString());
                                                completion ({});
                                            })
                       .withNativeFunction ("midiForgetAll",
                                            [&owner] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                                                owner.midiForgetAll();
                                                completion ({});
                                            })
                       .withNativeFunction ("midiState",
                                            [&owner] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                                                completion (owner.midiState());
                                            })
                       // Typed values: each control's readout in its own units...
                       .withNativeFunction ("describeParameters",
                                            [&owner] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                                                auto* texts = new juce::DynamicObject();
                                                if (const auto* ids = args.isEmpty() ? nullptr : args[0].getArray())
                                                    for (const auto& id : *ids)
                                                        texts->setProperty (id.toString(), owner.describeParameter (id.toString()));
                                                completion (juce::var (texts));
                                            })
                       // ...and where to put a control for a value typed in those units.
                       .withNativeFunction ("positionForText",
                                            [&owner] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion completion) {
                                                completion (args.size() < 2 ? juce::var() : owner.positionForText (args[0].toString(), args[1].toString()));
                                            })
                       // The page has handled the last frame of parameter values (WebParameterSync).
                       .withEventListener ("pluginFrameHandled",
                                           [this] (const juce::var&) {
                                               if (sync != nullptr)
                                                   sync->frameHandled();
                                           });

    std::vector<juce::RangedAudioParameter*> controls;
    std::vector<juce::RangedAudioParameter*> toggles;
    for (auto* parameter : owner.getParameters())
    {
        if (auto* sliderParameter = dynamic_cast<juce::AudioParameterFloat*> (parameter))
        {
            controls.push_back (sliderParameter);
            auto& relay = relays.emplace_back (std::make_unique<juce::WebSliderRelay> (sliderParameter->getParameterID()));
            auto metadata = std::make_unique<juce::DynamicObject>();
            metadata->setProperty ("id", sliderParameter->getParameterID());
            metadata->setProperty ("defaultNormalised", static_cast<double> (parameter->getDefaultValue()));

            // Stepped knobs show the name of each step.
            const auto& range = sliderParameter->getNormalisableRange();
            const auto interval = range.interval;
            if (interval > 0.0f)
            {
                juce::Array<juce::var> labels;
                const auto steps = juce::roundToInt ((range.end - range.start) / interval);
                for (int i = 0; i <= steps; ++i)
                    labels.add (static_cast<juce::AudioProcessorParameter*> (sliderParameter)->getText (range.convertTo0to1 (range.start + static_cast<float> (i) * interval), 32));
                metadata->setProperty ("valueLabels", labels);
            }

            options = options.withOptionsFrom (*relay)
                          .withInitialisationData ("rotaryParameters", juce::var (metadata.release()));
        }
        else if (auto* boolParameter = dynamic_cast<juce::AudioParameterBool*> (parameter))
        {
            toggles.push_back (boolParameter);
            auto& relay = toggleRelays.emplace_back (std::make_unique<juce::WebToggleButtonRelay> (boolParameter->getParameterID()));
            options = options.withOptionsFrom (*relay)
                          .withInitialisationData ("toggleParameters", boolParameter->getParameterID());
        }
    }

   #if JUCE_WINDOWS
    // The host executable can be installed in a directory the user cannot write to.
    const auto webViewData = juce::File::getSpecialLocation (juce::File::windowsLocalAppData)
                                 .getChildFile ("Peculiar Instruments")
                                 .getChildFile (JUCE_STRINGIFY (JucePlugin_CFBundleIdentifier))
                                 .getChildFile ("WebView2");
    webViewData.createDirectory();
    options = options.withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
                     .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2{}
                                                  .withUserDataFolder (webViewData));
   #endif

    browser = std::make_unique<juce::WebBrowserComponent> (options);
    addAndMakeVisible (*browser);

    sync = std::make_unique<WebParameterSync> ([this] {
        browser->emitEventIfBrowserIsVisible ("pluginFrame", juce::var());
    });
    for (std::size_t i = 0; i < controls.size(); ++i)
        sync->addSlider (*controls[i], *relays[i]);
    for (std::size_t i = 0; i < toggles.size(); ++i)
        sync->addToggle (*toggles[i], *toggleRelays[i]);
    sync->start();

    // The page is drawn at the capsule's design size (capsule::editorWidth and editorHeight,
    // matching --design-w and --design-h on the page) and scales to the window, so the window
    // opens at that size and resizes at its aspect ratio.
    const auto width = capsule::editorWidth, height = capsule::editorHeight;
    setResizable (true, true);
    setResizeLimits (width * 3 / 4, height * 3 / 4, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (width) / height);
    setSize (width, height);
    browser->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
}

void PluginEditor::resized()
{
    browser->setBounds (getLocalBounds());
}
