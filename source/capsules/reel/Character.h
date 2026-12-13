#pragma once

#include "DspBasics.h"
#include <array>
#include <cmath>
#include <vector>

// REEL's colour stages: the tape stock's drive and EQ, the all-pass diffuser and Age / Dust.
namespace capsule
{
enum class TapeStock
{
    studio,
    oxide,
    lofi
};

// Tape Drive & Stock, on what goes onto the tape. Studio: tanh, flat. 70s Oxide: 6 dB more
// into the tanh, +2 dB at 120 Hz before it, -6 dB above 8 kHz after it. Lo-Fi: 300 Hz to
// 4 kHz, hard clip. The level rises by half the drive in dB, so drive adds weight and
// harmonics without the full gain. Each stock's noise floor is hiss() for the playback.
class TapeStage
{
public:
    void prepare (double sampleRate) noexcept
    {
        for (auto& c : channels)
        {
            c.bell.peak (sampleRate, 120.0f, 0.8f, 2.0f);
            c.shelf.highShelf (sampleRate, 8000.0f, -6.0f);
            c.bandLow.highPass (sampleRate, 300.0f);
            c.bandHigh.lowPass (sampleRate, 4000.0f);
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : channels)
        {
            c.bell.reset();
            c.shelf.reset();
            c.bandLow.reset();
            c.bandHigh.reset();
        }
    }

    float process (int channel, float x, float driveGain, TapeStock stock) noexcept
    {
        auto& c = channels[static_cast<std::size_t> (channel)];
        switch (stock)
        {
            case TapeStock::studio:
                return std::tanh (x * driveGain) / std::sqrt (driveGain);
            case TapeStock::oxide:
            {
                const auto g = driveGain * 2.0f;
                return c.shelf.process (std::tanh (c.bell.process (x) * g) / std::sqrt (g));
            }
            case TapeStock::lofi:
            {
                const auto band = c.bandHigh.process (c.bandLow.process (x));
                return std::clamp (band * driveGain, -1.0f, 1.0f) / std::sqrt (driveGain);
            }
        }
        return x;
    }

    static float hiss (TapeStock stock) noexcept
    {
        switch (stock)
        {
            case TapeStock::studio: return 3.16e-5f;   // -90 dB
            case TapeStock::oxide: return 3.16e-4f;    // -70 dB
            case TapeStock::lofi: return 3.16e-3f;     // -50 dB
        }
        return 0.0f;
    }

private:
    struct Channel
    {
        dsp::Biquad bell, shelf, bandLow, bandHigh;
    };
    std::array<Channel, 2> channels;
};

// Four all-passes in series per side. Diffuse 0-100 % sets the coefficient 0-0.7 and blends
// in the diffused sound, so 0 % is the input untouched.
class Diffuser
{
public:
    void prepare (double sampleRate)
    {
        static constexpr std::array<std::array<double, 4>, 2> ms { { { 4.77, 7.13, 11.03, 16.91 }, { 5.21, 7.79, 10.37, 17.63 } } };
        for (std::size_t c = 0; c < 2; ++c)
            for (std::size_t i = 0; i < 4; ++i)
            {
                auto& stage = stages[c][i];
                stage.line.assign (static_cast<std::size_t> (std::max (1L, std::lround (ms[c][i] * 0.001 * sampleRate))), 0.0f);
                stage.index = 0;
            }
    }

    void clear() noexcept
    {
        for (auto& side : stages)
            for (auto& stage : side)
                std::fill (stage.line.begin(), stage.line.end(), 0.0f);
    }

    float process (int channel, float x, float amount) noexcept
    {
        if (amount <= 0.0f)
        {
            // Keep the lines moving so turning Diffuse up starts from a settled state.
            for (auto& stage : stages[static_cast<std::size_t> (channel)])
                stage.run (x, 0.0f);
            return x;
        }
        const auto g = 0.7f * amount;
        auto y = x;
        for (auto& stage : stages[static_cast<std::size_t> (channel)])
            y = stage.run (y, g);
        return x + amount * (y - x);
    }

private:
    struct Stage
    {
        std::vector<float> line;
        std::size_t index = 0;

        float run (float x, float g) noexcept
        {
            const auto delayed = line[index];
            const auto v = x + g * delayed;
            line[index] = v;
            if (++index == line.size())
                index = 0;
            return delayed - g * v;
        }
    };
    std::array<std::array<Stage, 4>, 2> stages;
};

// Age / Dust on the tape's playback: dropouts (short dips in level), crackle (clicks) and
// hiss, all scaled by the amount 0-1.
class AgeDust
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        dropGain.prepare (sampleRate, 0.008, 1.0f);
        dropRemaining = 0;
        dropTarget = 1.0f;
        crackle = 0.0f;
        crackleDecay = static_cast<float> (std::exp (-1.0 / (0.0004 * sampleRate)));
    }

    // Once per sample: the gain and the added noise for both sides.
    void next (float amount, float& gain, float& addLeft, float& addRight) noexcept
    {
        if (amount <= 0.0f)
        {
            gain = dropGain.next (1.0f);
            crackle *= crackleDecay;
            addLeft = addRight = crackle;
            return;
        }

        const auto perSample = 1.0f / static_cast<float> (fs);
        if (dropRemaining > 0)
            --dropRemaining;
        else
        {
            dropTarget = 1.0f;
            if (random.unit() < amount * 0.4f * perSample)
            {
                dropTarget = 1.0f - amount * (0.4f + 0.5f * random.unit());
                dropRemaining = static_cast<int> ((0.03 + 0.09 * static_cast<double> (random.unit())) * fs);
            }
        }
        gain = dropGain.next (dropTarget);

        if (random.unit() < amount * 15.0f * perSample)
            crackle += random.bipolar() * amount * 0.3f;
        crackle *= crackleDecay;

        const auto hiss = amount * 0.002f;
        addLeft = crackle + random.bipolar() * hiss;
        addRight = crackle + random.bipolar() * hiss;
    }

private:
    double fs = 48000.0;
    dsp::Random random { 0x2545f491u };
    dsp::Smoother dropGain;
    int dropRemaining = 0;
    float dropTarget = 1.0f;
    float crackle = 0.0f;
    float crackleDecay = 0.9f;
};
}
