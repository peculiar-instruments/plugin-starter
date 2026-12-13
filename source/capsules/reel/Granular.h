#pragma once

#include "DspBasics.h"
#include "TapeLoop.h"
#include <array>
#include <cmath>

// The granular cloud. Grains read straight from the tape loop's buffer (no buffer of their
// own), starting near the tape's read head, up to `spray` further back. Continuous mode
// spawns `density` grains a second with some jitter; Transient-Spawn spawns a burst of four
// on each transient the capsule reports (spawnBurst).
namespace capsule
{
enum class GrainWindow
{
    hann,
    gauss,
    pluck,
    rect
};

struct GrainSettings
{
    float pitchSemitones = 0.0f;   // already quantized
    float sizeMs = 120.0f;
    float density = 10.0f;
    float sprayMs = 50.0f;
    GrainWindow window = GrainWindow::hann;
    float reverseProbability = 0.0f;
    bool continuous = true;
};

class Granular
{
public:
    static constexpr int maxGrains = 48;
    static constexpr int burstSize = 4;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        for (auto& g : grains)
            g.active = false;
        countdown = 0.0;
    }

    int activeGrains() const noexcept
    {
        int n = 0;
        for (const auto& g : grains)
            n += g.active ? 1 : 0;
        return n;
    }

    void spawnBurst (const TapeLoop& tape, const GrainSettings& s) noexcept
    {
        for (int i = 0; i < burstSize; ++i)
            spawn (tape, s);
    }

    // One stereo sample of the cloud.
    void process (const TapeLoop& tape, const GrainSettings& s, float& left, float& right) noexcept
    {
        if (s.continuous)
        {
            countdown -= 1.0;
            if (countdown <= 0.0)
            {
                spawn (tape, s);
                countdown += fs / static_cast<double> (std::max (s.density, 0.1f)) * (0.75 + 0.5 * static_cast<double> (random.unit()));
            }
        }

        auto l = 0.0f, r = 0.0f;
        for (auto& g : grains)
        {
            if (!g.active)
                continue;
            const auto t = static_cast<float> (g.age) / static_cast<float> (g.length);
            const auto w = windowAt (g.window, t, g.edge);
            l += tape.sample (0, g.position) * w * g.gainLeft;
            r += tape.sample (1, g.position) * w * g.gainRight;
            g.position += g.rate;
            if (++g.age >= g.length)
                g.active = false;
        }

        // Keep the cloud's level about steady as grains overlap more.
        const auto overlap = s.continuous ? s.density * s.sizeMs * 0.001f : static_cast<float> (burstSize);
        const auto norm = 1.0f / std::sqrt (std::max (1.0f, overlap));
        left = l * norm;
        right = r * norm;
    }

private:
    struct Grain
    {
        bool active = false;
        double position = 0.0;
        double rate = 1.0;
        int length = 1;
        int age = 0;
        float edge = 0.01f;
        float gainLeft = 1.0f;
        float gainRight = 1.0f;
        GrainWindow window = GrainWindow::hann;
    };

    static float windowAt (GrainWindow type, float t, float edge) noexcept
    {
        switch (type)
        {
            case GrainWindow::hann: return 0.5f - 0.5f * std::cos (2.0f * dsp::pi * t);
            case GrainWindow::gauss:
            {
                const auto x = (t - 0.5f) / 0.15f;
                return std::exp (-0.5f * x * x);
            }
            case GrainWindow::pluck:
                return t < 0.02f ? t / 0.02f : std::exp (-5.0f * (t - 0.02f)) * (1.0f - t) / 0.98f;
            case GrainWindow::rect:
                return std::min ({ 1.0f, t / edge, (1.0f - t) / edge });
        }
        return 0.0f;
    }

    void spawn (const TapeLoop& tape, const GrainSettings& s) noexcept
    {
        Grain* free = nullptr;
        for (auto& g : grains)
            if (!g.active)
            {
                free = &g;
                break;
            }
        if (free == nullptr)
            return;

        auto& g = *free;
        const auto ratio = std::pow (2.0, static_cast<double> (s.pitchSemitones) / 12.0);
        const auto reversed = random.unit() < s.reverseProbability;
        g.length = std::max (8, static_cast<int> (std::lround (static_cast<double> (s.sizeMs) * 0.001 * fs)));
        const auto lengthD = static_cast<double> (g.length);
        const auto guard = tape.guardSamples() + 4.0;

        // Where it starts, behind the write head; it must not read past the write head going
        // forward, nor wrap the buffer going back.
        auto start = tape.offset() + static_cast<double> (random.unit() * s.sprayMs) * 0.001 * fs;
        const auto maxStart = static_cast<double> (tape.size()) - guard - (ratio + 1.0) * lengthD;
        if (reversed)
            start = std::min (start, maxStart);
        else
            start = std::max (start, ratio * lengthD + guard);
        start = std::clamp (start, guard, static_cast<double> (tape.size()) - guard);

        g.position = static_cast<double> (tape.writePosition()) - start;
        g.rate = reversed ? -ratio : ratio;
        g.age = 0;
        g.edge = std::clamp (static_cast<float> (0.002 * fs / lengthD), 0.001f, 0.5f);
        g.window = s.window;
        const auto pan = random.bipolar() * 0.6f;
        g.gainLeft = 1.0f - std::max (0.0f, pan);
        g.gainRight = 1.0f + std::min (0.0f, pan);
        g.active = true;
    }

    double fs = 48000.0;
    std::array<Grain, maxGrains> grains {};
    double countdown = 0.0;
    dsp::Random random { 0x51ed270bu };
};
}
