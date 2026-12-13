#pragma once

#include "DspBasics.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

// The variable-speed tape loop: one stereo circular buffer, a write head and a read head.
//
// The read head sits `offset` samples behind the write head: offset = delay + drift + wow.
// Each sample the write head moves 1 (0 when frozen) and the read head moves speed x
// direction, so drift changes by their difference. At speed 1, forward, drift stays at 0 and
// the loop is a plain delay of `delay`. Otherwise drift runs away and, on leaving the window
// [-W/2, W/2] (W = delay, at least 20 ms), wraps by W with a crossfade to a second head, the
// way a tape pitch shifter does. Frozen, the write head stops and the read head loops the
// window behind it. Reverse, splice and wraps all crossfade from the old head to the new.
//
// The buffer is shared with the granular engine (sample(), writePosition()).
namespace capsule
{
class TapeLoop
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        std::size_t size = 1;
        while (static_cast<double> (size) < sampleRate * minimumSeconds)
            size <<= 1;
        if (size != buffer[0].size())
            for (auto& channel : buffer)
                channel.assign (size, 0.0f);
        mask = size - 1;
        guard = static_cast<double> (std::lround (sampleRate * 0.002));
        reset();
    }

    void reset() noexcept
    {
        clear();
        writePos = 0;
        active = { 0.0, 1.0f };
        fading = active;
        fadeRemaining = fadeLength = 0;
    }

    void clear() noexcept
    {
        for (auto& channel : buffer)
            std::fill (channel.begin(), channel.end(), 0.0f);
    }

    std::size_t size() const noexcept { return buffer[0].size(); }
    double guardSamples() const noexcept { return guard; }
    std::size_t writePosition() const noexcept { return writePos; }

    // Linear read at an absolute buffer position (any real number; wrapped).
    float sample (int channel, double position) const noexcept
    {
        const auto& b = buffer[static_cast<std::size_t> (channel)];
        const auto floored = std::floor (position);
        const auto frac = static_cast<float> (position - floored);
        const auto i = static_cast<std::size_t> (static_cast<long long> (floored)) & mask;
        const auto a = b[i];
        return a + frac * (b[(i + 1) & mask] - a);
    }

    // The read offset (samples behind the write head) of the head that is playing now.
    double offset() const noexcept { return lastOffset; }
    bool reversed() const noexcept { return active.direction < 0.0f; }

    // Starts a crossfade to the head running the other way (Reverse, 20 ms).
    void setReverse (bool reverse) noexcept
    {
        if ((active.direction < 0.0f) == reverse)
            return;
        auto next = active;
        next.direction = reverse ? -1.0f : 1.0f;
        startFade (next, seconds (0.020));
    }

    // Sets the direction with no crossfade (prepare).
    void setReverseImmediately (bool reverse) noexcept
    {
        active.direction = reverse ? -1.0f : 1.0f;
        fading = active;
        fadeRemaining = 0;
    }

    // Jumps the read head to a random point within the delay (5 ms crossfade).
    void splice (dsp::Random& random) noexcept
    {
        auto next = active;
        next.drift = -random.unit() * 0.5 * window (currentDelay);
        startFade (next, seconds (0.005));
    }

    // Reads the playing head(s): delay and wow in samples, speed >= 0.
    void read (double delay, double wow, double speed, bool frozen, float& left, float& right) noexcept
    {
        currentDelay = delay;
        const auto writeAdvance = frozen ? 0.0 : 1.0;
        const auto w = window (delay);
        advance (active, writeAdvance, speed);
        if (fadeRemaining > 0)
            advance (fading, writeAdvance, speed);

        if (std::abs (active.drift) > 0.5 * w)
        {
            auto next = active;
            next.drift -= std::copysign (w, active.drift);
            startFade (next, std::min (seconds (0.010), static_cast<int> (w * 0.25)));
        }

        lastOffset = std::clamp (delay + active.drift + wow, guard, static_cast<double> (size()) - 4.0);
        left = readHermite (0, lastOffset);
        right = readHermite (1, lastOffset);

        if (fadeRemaining > 0)
        {
            const auto t = 1.0f - static_cast<float> (fadeRemaining) / static_cast<float> (fadeLength);
            const auto gainNew = std::sin (0.5f * dsp::pi * t);
            const auto gainOld = std::cos (0.5f * dsp::pi * t);
            const auto oldOffset = std::clamp (delay + fading.drift + wow, guard, static_cast<double> (size()) - 4.0);
            left = left * gainNew + readHermite (0, oldOffset) * gainOld;
            right = right * gainNew + readHermite (1, oldOffset) * gainOld;
            --fadeRemaining;
        }
    }

    // Writes the next sample (skipped when frozen) and moves the write head.
    void write (float left, float right, bool frozen) noexcept
    {
        if (frozen)
            return;
        buffer[0][writePos] = left;
        buffer[1][writePos] = right;
        writePos = (writePos + 1) & mask;
    }

private:
    static constexpr double minimumSeconds = 8.0;

    struct Head
    {
        double drift;
        float direction;
    };

    int seconds (double s) const noexcept { return std::max (1, static_cast<int> (std::lround (s * fs))); }

    double window (double delay) const noexcept { return std::max (delay, fs * 0.020); }

    static void advance (Head& head, double writeAdvance, double speed) noexcept
    {
        head.drift += writeAdvance - speed * static_cast<double> (head.direction);
    }

    void startFade (const Head& next, int length) noexcept
    {
        fading = active;
        active = next;
        fadeLength = fadeRemaining = std::max (1, length);
    }

    float readHermite (int channel, double offsetSamples) const noexcept
    {
        const auto& b = buffer[static_cast<std::size_t> (channel)];
        const auto position = static_cast<double> (writePos) - offsetSamples;
        const auto floored = std::floor (position);
        const auto t = static_cast<float> (position - floored);
        const auto i = static_cast<long long> (floored);
        const auto xm1 = b[static_cast<std::size_t> (i - 1) & mask];
        const auto x0 = b[static_cast<std::size_t> (i) & mask];
        const auto x1 = b[static_cast<std::size_t> (i + 1) & mask];
        const auto x2 = b[static_cast<std::size_t> (i + 2) & mask];
        const auto c1 = 0.5f * (x1 - xm1);
        const auto c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const auto c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    double fs = 48000.0;
    std::array<std::vector<float>, 2> buffer;
    std::size_t mask = 0;
    std::size_t writePos = 0;
    double guard = 96.0;
    double currentDelay = 0.0;
    double lastOffset = 0.0;
    Head active { 0.0, 1.0f };
    Head fading { 0.0, 1.0f };
    int fadeRemaining = 0;
    int fadeLength = 0;
};
}
