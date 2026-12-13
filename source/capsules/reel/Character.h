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

// Age / Dust: worn tape on the playback, all scaled by the amount 0-1. Nothing crackles.
//   Wear: a low-pass closing from 20 kHz to 2.5 kHz and a high-pass opening from 20 Hz to
//         150 Hz, so old tape is dull and thin. They sit in the feedback loop, so every repeat
//         comes back darker and thinner than the last.
//   Dropouts: oxide gaps. Each dips the level and, more deeply, the highs, over 15-30 ms
//         ramps. They come alone or in clusters, and the two sides dip by different amounts.
//   Noise: hiss that partly follows the playback level (modulation noise), so it breathes
//         with the music rather than sitting on top of it. It goes through the wear too.
// At 0 the output is the input.
class AgeDust
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        for (auto& c : channels)
        {
            c.gain.prepare (sampleRate, 0.015, 1.0f);
            c.highs.prepare (sampleRate, 0.030, 0.0f);
        }
        darkCoefficient = onePole (900.0);
        hissCoefficient = onePole (6000.0);
        rumbleCoefficient = onePole (200.0);
        envelopeAttack = static_cast<float> (std::exp (-1.0 / (0.005 * sampleRate)));
        envelopeRelease = static_cast<float> (std::exp (-1.0 / (0.080 * sampleRate)));
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : channels)
        {
            c.wear.reset();
            c.thin.reset();
            c.gain.snap (1.0f);
            c.highs.snap (0.0f);
            c.dark = c.hissLow = c.hissRumble = 0.0f;
            c.gainTarget = 1.0f;
            c.highsTarget = 0.0f;
        }
        envelope = 0.0f;
        dropRemaining = clusterRemaining = 0;
        countdown = 0;
        wearAmount = -1.0f;
    }

    // Once per sample, in place on both sides.
    void process (float amount, float& left, float& right) noexcept
    {
        if (countdown-- <= 0)
        {
            countdown = controlInterval;
            updateWear (amount);
        }
        scheduleDropouts (amount);

        envelope = follow (envelope, 0.5f * (std::abs (left) + std::abs (right)));
        const auto noiseLevel = amount * (0.0025f + 0.08f * envelope);

        left = channel (0, left, amount, noiseLevel);
        right = channel (1, right, amount, noiseLevel);
    }

private:
    static constexpr int controlInterval = 16;

    struct Channel
    {
        dsp::Biquad wear, thin;
        dsp::Smoother gain, highs;
        float gainTarget = 1.0f, highsTarget = 0.0f;
        float dark = 0.0f, hissLow = 0.0f, hissRumble = 0.0f;
    };

    float onePole (double hz) const noexcept { return static_cast<float> (std::exp (-2.0 * std::numbers::pi * hz / fs)); }

    float follow (float env, float x) const noexcept
    {
        const auto c = x > env ? envelopeAttack : envelopeRelease;
        return x + c * (env - x);
    }

    void updateWear (float amount) noexcept
    {
        if (std::abs (amount - wearAmount) < 1.0e-4f)
            return;
        wearAmount = amount;
        const auto curve = std::sqrt (amount);
        const auto low = 20000.0f * std::pow (0.125f, curve);
        const auto high = 20.0f * std::pow (7.5f, curve);
        for (auto& c : channels)
        {
            c.wear.lowPass (fs, low, 0.6f);
            c.thin.highPass (fs, high, 0.6f);
        }
    }

    // Clusters start at up to 0.6/s and last 0.3-1.5 s, with dropouts at up to 8/s inside.
    // Lone dropouts come at up to 1.5/s. Each lasts 20-250 ms.
    void scheduleDropouts (float amount) noexcept
    {
        const auto perSample = 1.0f / static_cast<float> (fs);
        if (clusterRemaining > 0)
            --clusterRemaining;
        else if (random.unit() < amount * 0.6f * perSample)
            clusterRemaining = static_cast<int> ((0.3 + 1.2 * static_cast<double> (random.unit())) * fs);

        if (dropRemaining > 0)
        {
            if (--dropRemaining == 0)
                for (auto& c : channels)
                {
                    c.gainTarget = 1.0f;
                    c.highsTarget = 0.0f;
                }
            return;
        }

        const auto rate = clusterRemaining > 0 ? 8.0f : 1.5f;
        if (amount <= 0.0f || random.unit() >= amount * rate * perSample)
            return;

        const auto u = random.unit();
        const auto depth = std::sqrt (amount) * (0.3f + 0.6f * u * u);
        for (auto& c : channels)
        {
            const auto side = depth * (0.7f + 0.6f * random.unit());
            c.gainTarget = 1.0f - std::min (0.9f, side);
            c.highsTarget = std::min (1.0f, side * 1.8f);
        }
        dropRemaining = static_cast<int> ((0.02 + 0.23 * static_cast<double> (random.unit())) * fs);
    }

    float channel (int index, float x, float amount, float noiseLevel) noexcept
    {
        auto& c = channels[static_cast<std::size_t> (index)];

        const auto white = random.bipolar();
        c.hissLow = white + hissCoefficient * (c.hissLow - white);
        c.hissRumble = c.hissLow + rumbleCoefficient * (c.hissRumble - c.hissLow);
        const auto hiss = (c.hissLow - c.hissRumble) * 2.0f * noiseLevel;

        const auto in = x + hiss;
        const auto worn = c.thin.process (c.wear.process (in));
        const auto blend = std::min (1.0f, amount * 20.0f);
        const auto y = in + blend * (worn - in);

        c.dark = y + darkCoefficient * (c.dark - y);
        const auto highs = c.highs.next (c.highsTarget);
        const auto gain = c.gain.next (c.gainTarget);
        return (y + highs * (c.dark - y)) * gain;
    }

    double fs = 48000.0;
    dsp::Random random { 0x2545f491u };
    std::array<Channel, 2> channels;
    float darkCoefficient = 0.0f, hissCoefficient = 0.0f, rumbleCoefficient = 0.0f;
    float envelopeAttack = 0.0f, envelopeRelease = 0.0f, envelope = 0.0f;
    float wearAmount = -1.0f;
    int dropRemaining = 0, clusterRemaining = 0, countdown = 0;
};
}
