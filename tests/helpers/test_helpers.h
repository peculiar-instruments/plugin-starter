#pragma once
#include <PluginProcessor.h>
#include <Parameters.h>
#include <params/MidiMap.h>
#include <catch2/catch_test_macros.hpp>
#include <array>

// The framework tests run with whichever capsule CAPSULE_DIR builds. They drive the capsule's
// first knob (the first float parameter) and its default CC, and learn only CCs the capsule's
// map leaves free. A capsule with no knob skips the tests that need one.
namespace test
{
inline const char* const knobId = capsule::param::floats.empty() ? nullptr : capsule::param::floats.front()->id;

inline const params::FloatParameter& knob()
{
    if constexpr (capsule::param::floats.empty())
    {
        SKIP ("the capsule has no float parameter");
        throw std::logic_error ("unreachable");
    }
    else
        return *capsule::param::floats.front();
}

// The knob's CC in the capsule's midi-map.json: the first default CC.
inline int knobCc()
{
    const auto* entry = midimap::find (knob().id);
    REQUIRE (entry != nullptr);
    return entry->cc;
}

// Eight CCs the capsule's default map does not use, lowest first from CC 20.
inline std::array<int, 8> freeCcs()
{
    std::array<int, 8> found {};
    std::size_t n = 0;
    for (int cc = 20; cc < 128 && n < found.size(); ++cc)
    {
        bool used = false;
        for (const auto& e : midimap::entries)
            used = used || e.cc == cc;
        if (!used)
            found[n++] = cc;
    }
    REQUIRE (n == found.size());
    return found;
}
}

/* This is a helper function to run tests within the context of a plugin editor.
 *
 * Read more here: https://github.com/sudara/pamplejuce/issues/18#issuecomment-1425836807
 *
 * Example usage (screenshots the plugin)
 *
  runWithinPluginEditor ([&] (PluginProcessor& plugin) {
    auto snapshot = plugin.getActiveEditor()->createComponentSnapshot (plugin.getActiveEditor()->getLocalBounds(), true, 2.0f);
    auto file = juce::File::getSpecialLocation (juce::File::SpecialLocationType::userDocumentsDirectory).getChildFile ("snapshot.jpeg");
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::JPEGImageFormat jpeg;
    jpeg.writeImageToStream (snapshot, stream);

    REQUIRE (file.existsAsFile());
   });

 */
[[maybe_unused]] static void runWithinPluginEditor (const std::function<void (PluginProcessor& plugin)>& testCode)
{
    PluginProcessor plugin;
    const auto editor = plugin.createEditorAndMakeActive();

    testCode (plugin);

    plugin.editorBeingDeleted (editor);
    delete editor;
}
