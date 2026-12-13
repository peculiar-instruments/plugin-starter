#include "helpers/test_helpers.h"
#include <params/TypedValue.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

// Typed values (params/TypedValue.h): every control's default readout, and a value typed in
// those terms turned back into a position. The parser and readout tests use their own
// parameters; the plugin tests run over whichever capsule CAPSULE_DIR builds.
namespace
{
namespace typed = params::typed;

constexpr params::FloatParameter delayTime { "t", "Time", 20.0f, 4000.0f, 340.0f, 0.2551f, "ms", 1 };
constexpr params::FloatParameter cut { "c", "Cut", 1000.0f, 20000.0f, 12000.0f, 0.4078f, "Hz", 1 };
constexpr params::FloatParameter gain { "g", "Gain", -24.0f, 12.0f, 0.0f, 1.0f, "dB", 1 };
constexpr params::FloatParameter mix { "m", "Mix", 0.0f, 100.0f, 50.0f, 1.0f, "%", 1 };
constexpr params::FloatParameter speed { "s", "Speed", 0.25f, 2.0f, 1.0f, 1.0f, "x", 1 };
constexpr params::FloatParameter plain { "p", "Plain", 0.0f, 1.0f, 0.5f, 1.0f, "", 1 };
constexpr params::SteppedParameter stock { "k", "Stock", { "Studio", "70s Oxide", "Lo-Fi" }, 3, 0, 1 };

// The value at a knob position, as JUCE's NormalisableRange with a skew.
float valueAt (const params::FloatParameter& p, float position)
{
    return p.minimum + (p.maximum - p.minimum) * std::exp (std::log (position) / p.skew);
}

template <typename P>
auto describer (const P& p)
{
    if constexpr (std::is_same_v<P, params::SteppedParameter>)
        return [&p] (float position) { return params::readout (p, position * static_cast<float> (p.count - 1)); };
    else
        return [&p] (float position) { return params::readout (p, valueAt (p, position)); };
}

// The value typed text lands on, starting from the parameter's default.
template <typename P>
float typedValue (const P& p, const char* text, float from = 0.5f)
{
    const auto position = typed::positionFor (text, describer (p), from);
    REQUIRE (position.has_value());
    return valueAt (p, *position);
}

juce::RangedAudioParameter& parameter (PluginProcessor& plugin, const char* id)
{
    for (auto* p : plugin.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->getParameterID() == id)
            return *ranged;
    FAIL ("no parameter " << id);
    throw std::logic_error ("unreachable");
}
}

TEST_CASE ("Typed values: default readouts show the value in its unit", "[typed]")
{
    CHECK (params::readout (delayTime, 340.0f) == "340 ms");
    CHECK (params::readout (delayTime, 1200.0f) == "1.20 s");
    CHECK (params::readout (cut, 12000.0f) == "12.0 kHz");
    CHECK (params::readout (cut, 1500.0f) == "1.50 kHz");
    CHECK (params::readout (gain, 6.0f) == "+6.0 dB");
    CHECK (params::readout (gain, -12.0f) == "-12.0 dB");
    CHECK (params::readout (gain, 0.01f) == "0.0 dB");
    CHECK (params::readout (gain, -0.01f) == "0.0 dB");
    CHECK (params::readout (mix, 45.4f) == "45 %");
    CHECK (params::readout (speed, 1.0f) == "1.00 x");
    CHECK (params::readout (plain, 0.5f) == "0.50");
    CHECK (params::readout (stock, 2.0f) == "Lo-Fi");
    CHECK (params::readout (stock, 7.0f) == "Lo-Fi");
    CHECK (params::fixed (1234.5, 0) == "1235");
    CHECK (params::fixed (-0.004, 2) == "0.00");
}

TEST_CASE ("Typed values: units convert, bare numbers read in the shown unit, out of range goes to the end", "[typed]")
{
    CHECK (typedValue (delayTime, "2.5 s") == Catch::Approx (2500.0f).epsilon (0.01));
    CHECK (typedValue (delayTime, "2500ms") == Catch::Approx (2500.0f).epsilon (0.01));
    CHECK (typedValue (delayTime, "40 ms") == Catch::Approx (40.0f).margin (0.5));
    CHECK (typedValue (delayTime, "40") == Catch::Approx (40.0f).margin (0.5));
    CHECK (typedValue (delayTime, "9 s") == Catch::Approx (4000.0f));
    CHECK (typedValue (delayTime, "1 ms") == Catch::Approx (20.0f));
    CHECK (typedValue (cut, "1.2k") == Catch::Approx (1200.0f).epsilon (0.01));
    CHECK (typedValue (cut, "1200 Hz") == Catch::Approx (1200.0f).epsilon (0.01));
    CHECK (typedValue (cut, "15 kHz") == Catch::Approx (15000.0f).epsilon (0.01));
    CHECK (typedValue (gain, "-6") == Catch::Approx (-6.0f).margin (0.05));
    CHECK (typedValue (gain, "+3 dB") == Catch::Approx (3.0f).margin (0.05));
    CHECK (typedValue (gain, "-3,5 dB") == Catch::Approx (-3.5f).margin (0.05));
    CHECK (typedValue (mix, "40%") == Catch::Approx (40.0f).margin (0.5));
    CHECK (typedValue (speed, "0.5x") == Catch::Approx (0.5f).margin (0.006));
}

TEST_CASE ("Typed values: step names, words that must match, and text that matches nothing", "[typed]")
{
    const auto step = [] (const char* text) {
        const auto position = typed::positionFor (text, describer (stock), 0.0f);
        REQUIRE (position.has_value());
        return static_cast<int> (std::lround (*position * 2.0f));
    };
    CHECK (step ("Lo-Fi") == 2);
    CHECK (step ("lo-fi") == 2);
    CHECK (step ("70s oxide") == 1);
    CHECK_FALSE (typed::positionFor ("Reel", describer (stock), 0.0f).has_value());
    CHECK_FALSE (typed::positionFor ("5 Hz", describer (delayTime), 0.5f).has_value());
    CHECK_FALSE (typed::positionFor ("", describer (delayTime), 0.5f).has_value());
    CHECK_FALSE (typed::positionFor ("soon", describer (gain), 0.5f).has_value());

    // Enter on the readout as it was moves nothing.
    const auto here = 0.3141f;
    const auto same = typed::positionFor (describer (delayTime) (here), describer (delayTime), here);
    REQUIRE (same.has_value());
    CHECK (*same == Catch::Approx (here).margin (0.0));
}

TEST_CASE ("Typed values: every control the plugin has reads back what it shows", "[typed]")
{
    PluginProcessor plugin;

    for (const auto* p : capsule::param::floats)
    {
        INFO (p->id);
        auto& control = parameter (plugin, p->id);
        const auto shown = plugin.describeParameter (p->id);
        CHECK (shown.toStdString() == params::readout (*p, control.convertFrom0to1 (control.getValue())));

        // Type what another position shows: the control lands where it shows that again.
        for (const auto at : { 0.0f, 0.2f, 0.65f, 1.0f })
        {
            const auto text = params::readout (*p, control.convertFrom0to1 (at));
            const auto position = plugin.positionForText (p->id, juce::String (text));
            REQUIRE (position.isDouble());
            REQUIRE (static_cast<double> (position) >= 0.0);
            control.setValueNotifyingHost (static_cast<float> (static_cast<double> (position)));
            CHECK (plugin.describeParameter (p->id).toStdString() == text);
        }
        CHECK (static_cast<double> (plugin.positionForText (p->id, "nothing at all")) < 0.0);
    }

    for (const auto* p : capsule::param::stepped)
    {
        INFO (p->id);
        auto& control = parameter (plugin, p->id);
        for (int i = 0; i < p->count; ++i)
        {
            const auto position = plugin.positionForText (p->id, p->labels[static_cast<std::size_t> (i)]);
            REQUIRE (position.isDouble());
            control.setValueNotifyingHost (static_cast<float> (static_cast<double> (position)));
            CHECK (plugin.describeParameter (p->id) == juce::String (p->labels[static_cast<std::size_t> (i)]));
        }
    }

    // On/off controls and unknown ids have no readout to type into.
    for (const auto* p : capsule::param::bools)
    {
        CHECK (plugin.describeParameter (p->id).isEmpty());
        CHECK (plugin.positionForText (p->id, "1").isVoid());
    }
    CHECK (plugin.positionForText ("no_such_control", "1").isVoid());
}
