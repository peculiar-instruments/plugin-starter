#include "capsules/Capsule.h"
#include <PluginProcessor.h>
#include <catch2/catch_test_macros.hpp>
#include <sstream>

// docs/CONTROLS.md is generated from the plugin: every parameter, its type, range and
// default. Write it with
//   scripts/run-in-container.sh ./build-linux/Tests "[.write-controls-doc]"
// Run it when parameters change; nothing checks it in between.
namespace
{
// juce::File, not std::filesystem: Apple marks std::filesystem unavailable below macOS 10.15.
const auto docs = juce::File (__FILE__).getParentDirectory().getParentDirectory().getChildFile ("docs");

const char* kind (juce::RangedAudioParameter& parameter)
{
    if (dynamic_cast<juce::AudioParameterBool*> (&parameter) != nullptr)
        return "Switch";
    for (const auto* stepped : capsule::param::stepped)
        if (parameter.getParameterID() == stepped->id)
            return "Steps";
    return "Knob";
}

// 60, 0.5, -14: no more decimals than the number needs.
juce::String plain (float value)
{
    const auto rounded = std::round (value * 10.0f) / 10.0f;
    return juce::String (rounded, std::abs (rounded - std::round (rounded)) < 0.01f ? 0 : 1);
}

std::string controlsDoc()
{
    PluginProcessor processor;
    std::ostringstream out;
    out << "# Controls reference\n\n"
        << "**Generated from the plugin. Do not edit by hand.** It is regenerated when someone runs this, not on every build, so it can be behind the code:\n\n"
        << "```bash\nscripts/run-in-container.sh ./build-linux/Tests \"[.write-controls-doc]\"\n```\n\n"
        << "How the signal path works: [ARCHITECTURE.md](ARCHITECTURE.md). Default MIDI CCs: the capsule's `midi-map.json` (`source/capsules/<name>/midi-map.json`).\n\n";

    out << "## Every parameter\n\n| Control | Id | Type | Range | Default |\n|---|---|---|---|---|\n";
    for (auto* p : processor.getParameters())
    {
        auto& parameter = *dynamic_cast<juce::RangedAudioParameter*> (p);
        const auto type = juce::String (kind (parameter));
        const auto& r = parameter.getNormalisableRange();
        juce::String range;
        if (type == "Switch")
            range = "Off, On";
        else if (type == "Steps")
        {
            juce::StringArray names;
            for (auto v = r.start; v <= r.end + 0.5f; v += 1.0f)
                names.add (parameter.getText (r.convertTo0to1 (v), 32));
            range = names.joinIntoString (", ");
        }
        else
            range = plain (r.start) + " to " + plain (r.end) + " " + parameter.getLabel();
        const auto defaultText = type == "Knob" ? plain (parameter.convertFrom0to1 (parameter.getDefaultValue())) + " " + parameter.getLabel()
                                                : parameter.getText (parameter.getDefaultValue(), 32);
        out << "| " << parameter.getName (64) << " | `" << parameter.getParameterID() << "` | " << type << " | "
            << range.trim() << " | " << defaultText.trim() << " |\n";
    }
    return out.str();
}
}

TEST_CASE ("Write docs/CONTROLS.md from the plugin", "[.write-controls-doc]")
{
    const auto file = docs.getChildFile ("CONTROLS.md");
    REQUIRE (file.replaceWithText (juce::String (controlsDoc()), false, false, "\n"));
    SUCCEED ("wrote " << file.getFullPathName());
}
