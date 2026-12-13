#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

// Small building blocks for REEL: a random source, a one-pole smoother and an RBJ biquad.
namespace capsule::dsp
{
inline constexpr float pi = std::numbers::pi_v<float>;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }

// xorshift32: allocation-free, deterministic per instance.
class Random
{
public:
    explicit Random (std::uint32_t seed = 0x9e3779b9u) noexcept : state (seed == 0 ? 1u : seed) {}

    std::uint32_t next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    // 0..1 (1 excluded).
    float unit() noexcept { return static_cast<float> (next() >> 8) * (1.0f / 16777216.0f); }
    // -1..1.
    float bipolar() noexcept { return unit() * 2.0f - 1.0f; }

private:
    std::uint32_t state;
};

// One-pole glide to a target, reaching about 95 % in `seconds`.
class Smoother
{
public:
    void prepare (double sampleRate, double seconds, float value) noexcept
    {
        coefficient = seconds > 0.0 ? static_cast<float> (std::exp (-3.0 / (seconds * sampleRate))) : 0.0f;
        current = value;
    }

    float next (float target) noexcept
    {
        current = target + coefficient * (current - target);
        return current;
    }

    // Advance `samples` steps at once (control rate).
    float advance (float target, int samples) noexcept
    {
        const auto c = std::pow (coefficient, static_cast<float> (samples));
        current = target + c * (current - target);
        return current;
    }

    float value() const noexcept { return current; }
    void snap (float value) noexcept { current = value; }

private:
    float coefficient = 0.0f;
    float current = 0.0f;
};

// Transposed direct form II biquad, RBJ cookbook coefficients.
class Biquad
{
public:
    float process (float x) noexcept
    {
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    void identity() noexcept { set (1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f); }

    void lowPass (double fs, float hz, float q = 0.7071f) noexcept
    {
        const auto [cw, alpha] = prewarp (fs, hz, q);
        set ((1.0f - cw) * 0.5f, 1.0f - cw, (1.0f - cw) * 0.5f, 1.0f + alpha, -2.0f * cw, 1.0f - alpha);
    }

    void highPass (double fs, float hz, float q = 0.7071f) noexcept
    {
        const auto [cw, alpha] = prewarp (fs, hz, q);
        set ((1.0f + cw) * 0.5f, -(1.0f + cw), (1.0f + cw) * 0.5f, 1.0f + alpha, -2.0f * cw, 1.0f - alpha);
    }

    void peak (double fs, float hz, float q, float gainDb) noexcept
    {
        const auto a = std::pow (10.0f, gainDb / 40.0f);
        const auto [cw, alpha] = prewarp (fs, hz, q);
        set (1.0f + alpha * a, -2.0f * cw, 1.0f - alpha * a, 1.0f + alpha / a, -2.0f * cw, 1.0f - alpha / a);
    }

    void highShelf (double fs, float hz, float gainDb) noexcept
    {
        const auto a = std::pow (10.0f, gainDb / 40.0f);
        const auto [cw, alpha] = prewarp (fs, hz, 0.7071f);
        const auto root = 2.0f * std::sqrt (a) * alpha;
        set (a * ((a + 1.0f) + (a - 1.0f) * cw + root),
             -2.0f * a * ((a - 1.0f) + (a + 1.0f) * cw),
             a * ((a + 1.0f) + (a - 1.0f) * cw - root),
             (a + 1.0f) - (a - 1.0f) * cw + root,
             2.0f * ((a - 1.0f) - (a + 1.0f) * cw),
             (a + 1.0f) - (a - 1.0f) * cw - root);
    }

private:
    struct Warp
    {
        float cw;
        float alpha;
    };

    static Warp prewarp (double fs, float hz, float q) noexcept
    {
        const auto nyquistSafe = std::min (static_cast<double> (hz), fs * 0.49);
        const auto w = static_cast<float> (2.0 * std::numbers::pi * nyquistSafe / fs);
        return { std::cos (w), std::sin (w) / (2.0f * q) };
    }

    void set (float nb0, float nb1, float nb2, float na0, float na1, float na2) noexcept
    {
        const auto inv = 1.0f / na0;
        b0 = nb0 * inv;
        b1 = nb1 * inv;
        b2 = nb2 * inv;
        a1 = na1 * inv;
        a2 = na2 * inv;
    }

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;
};
}
