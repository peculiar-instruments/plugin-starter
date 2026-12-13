// Which thread a CC changes parameters on. It must be the audio thread, inside processBlock,
// so a VST3 host hears about it through that process call. Changed on the message thread,
// JUCE's VST3 wrapper calls the host's IComponentHandler from it, and on Linux with no
// editor open that is a thread inside the plug-in, not the host's: a host can hang its
// audio thread on that.

#include "helpers/test_helpers.h"
#include <PluginProcessor.h>
#include <params/MidiMap.h>
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <thread>

namespace
{
juce::RangedAudioParameter& parameter (PluginProcessor& processor, const char* id)
{
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->getParameterID() == id)
            return *ranged;
    FAIL ("no parameter " << id);
    throw std::logic_error ("unreachable");
}

struct Threads final : juce::AudioProcessorParameter::Listener
{
    std::thread::id audioThread, messageThread;
    std::atomic<int> onAudio { 0 }, onMessage { 0 }, elsewhere { 0 };

    void parameterValueChanged (int, float) override
    {
        const auto me = std::this_thread::get_id();
        ++(me == audioThread ? onAudio : me == messageThread ? onMessage : elsewhere);
    }
    void parameterGestureChanged (int, bool) override {}
};

// The host's audio thread plays `blocks` blocks, each with the CCs `midiFor (block)` gives,
// while this (message) thread runs its loop, the plugin's 10 ms timer included.
template <typename MidiFor>
void play (PluginProcessor& processor, Threads& threads, int blocks, MidiFor&& midiFor)
{
    threads.messageThread = std::this_thread::get_id();
    std::atomic<bool> done { false };
    std::thread audio ([&] {
        threads.audioThread = std::this_thread::get_id();
        juce::AudioBuffer<float> buffer (2, 256);
        for (int b = 0; b < blocks; ++b)
        {
            auto midi = midiFor (b);
            buffer.clear();
            processor.processBlock (buffer, midi);
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
        }
        done = true;
    });
    while (!done)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    audio.join();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
}
}

TEST_CASE ("MIDI threads: a CC moves its parameter on the audio thread, never the message thread", "[midi][thread]")
{
    PluginProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    Threads threads;
    auto& gain = parameter (processor, test::knob().id);
    gain.addListener (&threads);
    const auto cc = test::knobCc();

    play (processor, threads, 300, [&] (int b) {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (16, cc, (b * 3) % 128), 0);
        return midi;
    });
    gain.removeListener (&threads);

    INFO ("audio " << threads.onAudio.load() << ", message " << threads.onMessage.load() << ", elsewhere " << threads.elsewhere.load());
    CHECK (threads.onAudio > 100);
    CHECK (threads.onMessage == 0);
    CHECK (threads.elsewhere == 0);
}

TEST_CASE ("MIDI threads: a learned CC also moves its parameter on the audio thread", "[midi][thread]")
{
    PluginProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    processor.midiLearn (test::knob().id);
    const auto cc = test::freeCcs()[0];
    {
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (3, cc, 1), 0);
        processor.processBlock (buffer, midi);
        processor.applyMidi();
    }
    REQUIRE (processor.midiState()["mappings"][test::knob().id].size() == 1);

    Threads threads;
    auto& gain = parameter (processor, test::knob().id);
    gain.addListener (&threads);
    play (processor, threads, 200, [&] (int b) {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (3, cc, (b * 5) % 128), 0);
        return midi;
    });
    gain.removeListener (&threads);
    CHECK (threads.onAudio > 50);
    CHECK (threads.onMessage == 0);
}
