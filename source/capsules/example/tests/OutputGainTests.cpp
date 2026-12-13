// The example capsule's own tests: Output Gain (OutputGain.h). CMakeLists.txt builds every
// .cpp in CAPSULE_DIR/tests into Tests; run them with ./Tests "[capsule]".

#include <Capsule.h>
#include <OutputGain.h>
#include <PluginProcessor.h>
#include <bit>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>

namespace
{
using Catch::Approx;

constexpr std::array sampleRates { 44100.0, 48000.0, 96000.0 };
constexpr std::array blockSizes { 1, 37, 64, 512, 2048 };
constexpr auto& gainParam = capsule::param::outputGain;

bool isFinite (float value)
{
    // Inspect the exponent so the check still works with the template's Release fast-math flags.
    return (std::bit_cast<std::uint32_t> (value) & 0x7f800000u) != 0x7f800000u;
}

std::vector<float> renderGain (double sampleRate, int blockSize, float startDb, float targetDb)
{
    capsule::OutputGain gain;
    gain.prepare (sampleRate, startDb);

    std::vector<float> left (2400, 0.75f);
    std::vector<float> right (left.size(), -0.5f);
    const auto total = static_cast<int> (left.size());
    for (int i = 0; i < total; i += blockSize)
    {
        const auto count = std::min (blockSize, total - i);
        gain.process (left.data() + i, right.data() + i, left.data() + i, right.data() + i, count, targetDb);
    }

    for (std::size_t i = 0; i < left.size(); ++i)
    {
        REQUIRE (isFinite (left[i]));
        REQUIRE (isFinite (right[i]));
        REQUIRE (left[i] == Approx (right[i] * -1.5f));
    }
    return left;
}

juce::RangedAudioParameter& gainParameter (PluginProcessor& processor)
{
    for (auto* parameter : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter); ranged != nullptr && ranged->getParameterID() == gainParam.id)
            return *ranged;
    FAIL ("missing parameter " << gainParam.id);
    throw std::logic_error ("unreachable");
}
}

TEST_CASE ("Output gain is finite and sample-based at supported rates and block sizes", "[capsule][gain]")
{
    for (const auto rate : sampleRates)
    {
        const auto rampSamples = static_cast<std::size_t> (std::lround (rate * 0.020));
        const auto target = 0.75f * 0.5f;
        const auto halfGainDb = 20.0f * std::log10 (0.5f);
        const auto reference = renderGain (rate, 1, gainParam.defaultValue, halfGainDb);

        for (const auto blockSize : blockSizes)
        {
            CAPTURE (rate, blockSize);
            const auto unity = renderGain (rate, blockSize, gainParam.defaultValue, gainParam.defaultValue);
            REQUIRE (unity == std::vector<float> (unity.size(), 0.75f));

            const auto minimum = renderGain (rate, blockSize, gainParam.minimum, gainParam.minimum);
            REQUIRE (minimum.back() == Approx (0.75f * std::pow (10.0f, gainParam.minimum / 20.0f)));

            const auto maximum = renderGain (rate, blockSize, gainParam.maximum, gainParam.maximum);
            REQUIRE (maximum.back() == 0.75f);

            const auto ramp = renderGain (rate, blockSize, gainParam.defaultValue, halfGainDb);
            REQUIRE (ramp == reference);
            REQUIRE (ramp.front() < 0.75f);
            REQUIRE (ramp[rampSamples / 2 - 1] == Approx (0.5625f).margin (0.00005f));
            REQUIRE (ramp[rampSamples - 2] > target);
            REQUIRE (ramp[rampSamples - 1] == Approx (target));
            REQUIRE (ramp.back() == Approx (target));
        }
    }
}

TEST_CASE ("A gain ramp retargets from the last rendered sample", "[capsule][gain]")
{
    capsule::OutputGain gain;
    gain.prepare (48000.0, 0.0f);
    std::array<float, 960> input;
    std::array<float, 960> left {};
    std::array<float, 960> right {};
    input.fill (1.0f);

    gain.process (input.data(), input.data(), left.data(), right.data(), 480, -20.0f);
    const auto halfway = left[479];
    CHECK (halfway == Approx (0.55f).margin (0.00005f));

    gain.process (input.data(), input.data(), left.data(), right.data(), 960, 0.0f);
    CHECK (left[0] == Approx (halfway + (1.0f - halfway) / 960.0f));
    CHECK (left[958] < 1.0f);
    CHECK (left[959] == Approx (1.0f));
}

TEST_CASE ("At its defaults the plugin passes stereo through and duplicates mono", "[capsule][gain]")
{
    PluginProcessor processor;
    juce::MidiBuffer midi;
    const auto stereo = juce::AudioChannelSet::stereo();

    SECTION ("stereo input") {}
    SECTION ("mono input")
    {
        REQUIRE (processor.setBusesLayout ({ { juce::AudioChannelSet::mono() }, { stereo } }));
    }

    processor.prepareToPlay (48000.0, 37);
    juce::AudioBuffer<float> audio (2, 37);
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        audio.setSample (0, i, 0.25f);
        audio.setSample (1, i, -0.5f);
    }

    processor.processBlock (audio, midi);
    const auto expectedRight = processor.getMainBusNumInputChannels() == 1 ? 0.25f : -0.5f;
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        CHECK (audio.getSample (0, i) == Approx (0.25f));
        CHECK (audio.getSample (1, i) == Approx (expectedRight));
    }
}

TEST_CASE ("A reloaded gain is applied", "[capsule][gain][state]")
{
    PluginProcessor original;
    auto& parameter = gainParameter (original);
    parameter.setValueNotifyingHost (parameter.convertTo0to1 (20.0f * std::log10 (0.5f)));
    juce::MemoryBlock state;
    original.getStateInformation (state);

    PluginProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    restored.prepareToPlay (48000.0, 1);
    juce::AudioBuffer<float> audio (2, 1);
    juce::MidiBuffer midi;
    audio.setSample (0, 0, 0.5f);
    audio.setSample (1, 0, -0.5f);
    restored.processBlock (audio, midi);
    CHECK (audio.getSample (0, 0) == Approx (0.25f));
    CHECK (audio.getSample (1, 0) == Approx (-0.25f));
}

TEST_CASE ("After bypass the gain ramps from the last rendered gain to one changed during bypass", "[capsule][gain]")
{
    PluginProcessor processor;
    auto& gain = gainParameter (processor);
    gain.setValueNotifyingHost (gain.convertTo0to1 (-20.0f));
    processor.prepareToPlay (48000.0, 960);
    juce::AudioBuffer<float> audio (2, 960);
    juce::MidiBuffer midi;
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        audio.setSample (0, i, 0.5f);
        audio.setSample (1, i, -0.25f);
    }

    gain.setValueNotifyingHost (gain.convertTo0to1 (0.0f));
    processor.processBlockBypassed (audio, midi);
    processor.processBlock (audio, midi);
    CHECK (audio.getSample (0, 0) == Approx (0.5f * (0.1f + 0.9f / 960.0f)));
    CHECK (audio.getSample (0, 959) == Approx (0.5f));
    CHECK (audio.getSample (1, 959) == Approx (-0.25f));
}
