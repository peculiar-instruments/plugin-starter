#pragma once

#include "Character.h"
#include "DspBasics.h"
#include "Granular.h"
#include "Parameters.h"
#include "TapeLoop.h"
#include <algorithm>
#include <array>
#include <cmath>

// REEL: a stereo granular tape delay. Per sample:
//   1. the dry input feeds the ducking and transient detectors
//   2. dry + feedback -> Tape Drive & Stock -> tape loop (write)
//   3. tape loop (read; Time, Speed x Snap, Reverse, Tape Stop, Wow / Flutter, Freeze, Splice,
//      Clear) + stock hiss -> Low Cut -> High Cut -> Age / Dust -> back to 2 as feedback
//   4. -> Diffuse -> blended with the granular cloud (read from the same tape) by Grain Mix
//   5. -> Stereo Width (mid/side) -> Ducking -> Dry / Wet -> Output -> Bypass crossfade
namespace capsule
{
// The editor's size: ui/capsule.js draws the page at this size.
inline constexpr int editorWidth = 720;
inline constexpr int editorHeight = 560;

struct Settings
{
    float delayMs = param::delayTime.defaultValue;
    float tapeSpeed = param::tapeSpeed.defaultValue;
    float wowFlutter = param::wowFlutter.defaultValue;
    float diffuse = param::diffuse.defaultValue;
    float grainPitch = param::grainPitch.defaultValue;
    float grainSizeMs = param::grainSize.defaultValue;
    float grainDensity = param::grainDensity.defaultValue;
    float grainSprayMs = param::grainSpray.defaultValue;
    int speedSnap = param::speedSnap.defaultIndex;
    int tapeStock = param::tapeStock.defaultIndex;
    int stereoWidth = param::stereoWidth.defaultIndex;
    int pitchQuantize = param::pitchQuantize.defaultIndex;
    int grainWindow = param::grainWindow.defaultIndex;
    int grainTrigger = param::grainTrigger.defaultIndex;
    int grainRevProb = param::grainRevProb.defaultIndex;
    float feedback = param::feedback.defaultValue;
    float grainMix = param::grainMix.defaultValue;
    float tapeDriveDb = param::tapeDrive.defaultValue;
    float lowCutHz = param::lowCut.defaultValue;
    float highCutHz = param::highCut.defaultValue;
    float ageDust = param::ageDust.defaultValue;
    float duckingDb = param::ducking.defaultValue;
    float outputDb = param::outputGain.defaultValue;
    float dryWet = param::dryWet.defaultValue;
    bool freeze = param::freeze.defaultValue;
    bool tapeStop = param::tapeStop.defaultValue;
    bool reverse = param::reverse.defaultValue;
    bool splice = param::splice.defaultValue;
    bool clearBuffer = param::clearBuffer.defaultValue;
    bool wetLock = param::wetLock.defaultValue;
    bool bypass = param::bypass.defaultValue;
};

// Speed Snap multiplies Speed: 1.0x, 0.5x, 2.0x.
inline float snapMultiplier (int index) noexcept
{
    static constexpr std::array multipliers { 1.0f, 0.5f, 2.0f };
    return multipliers[static_cast<std::size_t> (std::clamp (index, 0, 2))];
}

// Pitch Quantize: Free, Octave, Fifths (octaves and fifths), Chromatic.
inline float quantizePitch (float semitones, int mode) noexcept
{
    switch (mode)
    {
        case 1: return 12.0f * std::round (semitones / 12.0f);
        case 2:
        {
            static constexpr std::array fifths { -24.0f, -17.0f, -12.0f, -5.0f, 0.0f, 7.0f, 12.0f, 19.0f, 24.0f };
            auto best = fifths[0];
            for (const auto f : fifths)
                if (std::abs (f - semitones) < std::abs (best - semitones))
                    best = f;
            return best;
        }
        case 3: return std::round (semitones);
        default: return semitones;
    }
}

class Capsule
{
public:
    template <typename Get>
    static Settings read (Get&& get) noexcept
    {
        const auto index = [&] (const params::SteppedParameter& p) { return static_cast<int> (std::lround (get (p))); };
        const auto on = [&] (const params::BoolParameter& p) { return get (p) >= 0.5f; };
        Settings s;
        s.delayMs = get (param::delayTime);
        s.tapeSpeed = get (param::tapeSpeed);
        s.wowFlutter = get (param::wowFlutter);
        s.diffuse = get (param::diffuse);
        s.grainPitch = get (param::grainPitch);
        s.grainSizeMs = get (param::grainSize);
        s.grainDensity = get (param::grainDensity);
        s.grainSprayMs = get (param::grainSpray);
        s.speedSnap = index (param::speedSnap);
        s.tapeStock = index (param::tapeStock);
        s.stereoWidth = index (param::stereoWidth);
        s.pitchQuantize = index (param::pitchQuantize);
        s.grainWindow = index (param::grainWindow);
        s.grainTrigger = index (param::grainTrigger);
        s.grainRevProb = index (param::grainRevProb);
        s.feedback = get (param::feedback);
        s.grainMix = get (param::grainMix);
        s.tapeDriveDb = get (param::tapeDrive);
        s.lowCutHz = get (param::lowCut);
        s.highCutHz = get (param::highCut);
        s.ageDust = get (param::ageDust);
        s.duckingDb = get (param::ducking);
        s.outputDb = get (param::outputGain);
        s.dryWet = get (param::dryWet);
        s.freeze = on (param::freeze);
        s.tapeStop = on (param::tapeStop);
        s.reverse = on (param::reverse);
        s.splice = on (param::splice);
        s.clearBuffer = on (param::clearBuffer);
        s.wetLock = on (param::wetLock);
        s.bypass = on (param::bypass);
        return s;
    }

    void prepare (double sampleRate, const Settings& s)
    {
        fs = sampleRate;
        tape.prepare (sampleRate);
        tape.setReverseImmediately (s.reverse);
        grains.prepare (sampleRate);
        stage.prepare (sampleRate);
        diffuser.prepare (sampleRate);
        age.prepare (sampleRate);
        for (auto& f : lowCutFilter)
            f.reset();
        for (auto& f : highCutFilter)
            f.reset();

        lockedWet = s.dryWet;
        const auto t = target (s);
        delay.prepare (sampleRate, 0.020, t.delay);
        speed.prepare (sampleRate, 0.020, t.speed);
        wow.prepare (sampleRate, 0.020, t.wow);
        diffuseAmount.prepare (sampleRate, 0.020, t.diffuse);
        feedbackGain.prepare (sampleRate, 0.020, t.feedback);
        grainMix.prepare (sampleRate, 0.020, t.grainMix);
        drive.prepare (sampleRate, 0.020, t.drive);
        lowCutHz.prepare (sampleRate, 0.050, t.lowCut);
        highCutHz.prepare (sampleRate, 0.050, t.highCut);
        ageAmount.prepare (sampleRate, 0.020, t.age);
        duckingDb.prepare (sampleRate, 0.020, t.ducking);
        output.prepare (sampleRate, 0.020, t.output);
        wet.prepare (sampleRate, 0.020, t.wet);
        width.prepare (sampleRate, 0.020, t.width);
        bypassMix.prepare (sampleRate, 0.020, t.bypass);
        updateFilters();

        duckAttack = coefficient (0.005);
        duckRelease = coefficient (0.200);
        transientAttack = coefficient (0.001);
        transientRelease = coefficient (0.050);
        duckEnvelope = transientEnvelope = 0.0f;
        transientArmed = true;
        stopMultiplier = s.tapeStop ? 0.0f : 1.0f;
        stopDown = static_cast<float> (std::exp (std::log (0.001) / (0.6 * sampleRate)));
        stopUp = static_cast<float> (1.0 / (0.4 * sampleRate));
        wowPhase = flutterPhase = 0.0;
        wowDrift = wowDriftTarget = 0.0f;
        controlCountdown = 0;
        previousSplice = s.splice;
        previousClear = s.clearBuffer;
        previousWetLock = s.wetLock;
        bursts = 0;
    }

    // In place, stereo.
    void process (float* left, float* right, int samples, const Settings& s) noexcept
    {
        edges (s);
        const auto t = target (s);
        const auto stock = static_cast<TapeStock> (std::clamp (s.tapeStock, 0, 2));
        const auto hiss = TapeStage::hiss (stock);
        GrainSettings cloud;
        cloud.pitchSemitones = quantizePitch (s.grainPitch, s.pitchQuantize);
        cloud.sizeMs = s.grainSizeMs;
        cloud.density = s.grainDensity;
        cloud.sprayMs = s.grainSprayMs;
        cloud.window = static_cast<GrainWindow> (std::clamp (s.grainWindow, 0, 3));
        cloud.reverseProbability = 0.5f * static_cast<float> (std::clamp (s.grainRevProb, 0, 2));
        cloud.continuous = s.grainTrigger == 0;
        const auto threshold = dsp::dbToGain (-30.0f);

        for (int i = 0; i < samples; ++i)
        {
            if (controlCountdown-- <= 0)
            {
                controlCountdown = controlInterval - 1;
                lowCutHz.advance (t.lowCut, controlInterval);
                highCutHz.advance (t.highCut, controlInterval);
                updateFilters();
                wowDriftTarget = random.bipolar();
            }

            const auto dryL = left[i];
            const auto dryR = right[i];

            // Detectors on the dry input.
            const auto peak = std::max (std::abs (dryL), std::abs (dryR));
            duckEnvelope = follow (duckEnvelope, peak, duckAttack, duckRelease);
            transientEnvelope = follow (transientEnvelope, peak, transientAttack, transientRelease);
            if (transientArmed && transientEnvelope > threshold)
            {
                transientArmed = false;
                if (!cloud.continuous)
                {
                    grains.spawnBurst (tape, cloud);
                    ++bursts;
                }
            }
            else if (!transientArmed && transientEnvelope < threshold * 0.5f)
                transientArmed = true;

            // Tape Stop: down to a stop over 600 ms, exponentially; back over 400 ms.
            if (s.tapeStop)
            {
                stopMultiplier *= stopDown;
                if (stopMultiplier < 0.001f)
                    stopMultiplier = 0.0f;
            }
            else
                stopMultiplier = std::min (1.0f, stopMultiplier + stopUp);
            const auto stopGain = std::min (1.0f, stopMultiplier * 20.0f);

            // Read the tape.
            const auto wowSamples = wowOffset (wow.next (t.wow));
            float tapeL = 0.0f, tapeR = 0.0f;
            tape.read (static_cast<double> (delay.next (t.delay)), static_cast<double> (wowSamples),
                       static_cast<double> (speed.next (t.speed) * stopMultiplier), s.freeze, tapeL, tapeR);
            tapeL += random.bipolar() * hiss;
            tapeR += random.bipolar() * hiss;

            // Feedback path: Low Cut, High Cut, Age / Dust.
            tapeL = highCutFilter[0].process (lowCutFilter[0].process (tapeL));
            tapeR = highCutFilter[1].process (lowCutFilter[1].process (tapeR));
            float dropout = 1.0f, addL = 0.0f, addR = 0.0f;
            age.next (ageAmount.next (t.age), dropout, addL, addR);
            tapeL = tapeL * dropout + addL;
            tapeR = tapeR * dropout + addR;

            // Write: dry + feedback through the tape stock. The stage saturates, which keeps
            // 110 % feedback bounded.
            const auto fb = feedbackGain.next (t.feedback);
            const auto g = drive.next (t.drive);
            tape.write (stage.process (0, dryL + tapeL * fb, g, stock), stage.process (1, dryR + tapeR * fb, g, stock), s.freeze);

            // Diffuse, then the grain cloud.
            const auto amount = diffuseAmount.next (t.diffuse);
            auto wetL = diffuser.process (0, tapeL, amount);
            auto wetR = diffuser.process (1, tapeR, amount);
            float grainL = 0.0f, grainR = 0.0f;
            grains.process (tape, cloud, grainL, grainR);
            const auto mix = grainMix.next (t.grainMix);
            wetL += mix * (grainL - wetL);
            wetR += mix * (grainR - wetR);

            // Stereo Width (mid/side), Tape Stop's fade, Ducking.
            const auto mid = 0.5f * (wetL + wetR);
            const auto side = 0.5f * (wetL - wetR) * width.next (t.width);
            const auto duckDb = duckingDb.next (t.ducking) * std::clamp ((20.0f * std::log10 (duckEnvelope + 1.0e-9f) + 50.0f) / 40.0f, 0.0f, 1.0f);
            const auto wetGain = stopGain * dsp::dbToGain (-duckDb);
            wetL = (mid + side) * wetGain;
            wetR = (mid - side) * wetGain;

            // Dry / Wet, Output, Bypass.
            const auto w = wet.next (t.wet);
            const auto out = output.next (t.output);
            const auto by = bypassMix.next (t.bypass);
            const auto mixedL = (dryL * (1.0f - w) + wetL * w) * out;
            const auto mixedR = (dryR * (1.0f - w) + wetR * w) * out;
            left[i] = mixedL * (1.0f - by) + dryL * by;
            right[i] = mixedR * (1.0f - by) + dryR * by;
        }
    }

    // For tests.
    double tapeOffsetSamples() const noexcept { return tape.offset(); }
    int activeGrains() const noexcept { return grains.activeGrains(); }
    int transientBursts() const noexcept { return bursts; }
    float tapeStopMultiplier() const noexcept { return stopMultiplier; }

private:
    static constexpr int controlInterval = 16;

    struct Targets
    {
        float delay, speed, wow, diffuse, feedback, grainMix, drive, lowCut, highCut, age, ducking, output, wet, width, bypass;
    };

    Targets target (const Settings& s) const noexcept
    {
        static constexpr std::array widths { 0.0f, 1.0f, 2.0f };
        const auto wetPercent = s.wetLock ? lockedWet : s.dryWet;
        return {
            std::clamp (s.delayMs, param::delayTime.minimum, param::delayTime.maximum) * 0.001f * static_cast<float> (fs),
            std::clamp (s.tapeSpeed * snapMultiplier (s.speedSnap), 0.125f, 4.0f),
            std::clamp (s.wowFlutter, 0.0f, 100.0f) * 0.01f,
            std::clamp (s.diffuse, 0.0f, 100.0f) * 0.01f,
            std::clamp (s.feedback, 0.0f, 110.0f) * 0.01f,
            std::clamp (s.grainMix, 0.0f, 100.0f) * 0.01f,
            dsp::dbToGain (std::clamp (s.tapeDriveDb, 0.0f, 24.0f)),
            std::clamp (s.lowCutHz, param::lowCut.minimum, param::lowCut.maximum),
            std::clamp (s.highCutHz, param::highCut.minimum, param::highCut.maximum),
            std::clamp (s.ageDust, 0.0f, 100.0f) * 0.01f,
            std::clamp (s.duckingDb, 0.0f, 24.0f),
            dsp::dbToGain (std::clamp (s.outputDb, param::outputGain.minimum, param::outputGain.maximum)),
            std::clamp (wetPercent, 0.0f, 100.0f) * 0.01f,
            widths[static_cast<std::size_t> (std::clamp (s.stereoWidth, 0, 2))],
            s.bypass ? 1.0f : 0.0f,
        };
    }

    // Splice and Clear fire on the press; Wet Lock holds Dry / Wet from the moment it's on.
    void edges (const Settings& s) noexcept
    {
        if (s.splice && !previousSplice)
            tape.splice (random);
        if (s.clearBuffer && !previousClear)
        {
            // Everything that holds recent tape, so nothing is written back after the clear.
            tape.clear();
            grains.reset();
            diffuser.clear();
            stage.reset();
            for (auto& f : lowCutFilter)
                f.reset();
            for (auto& f : highCutFilter)
                f.reset();
        }
        if (s.wetLock && !previousWetLock)
            lockedWet = s.dryWet;
        tape.setReverse (s.reverse);
        previousSplice = s.splice;
        previousClear = s.clearBuffer;
        previousWetLock = s.wetLock;
    }

    void updateFilters() noexcept
    {
        for (auto& f : lowCutFilter)
            f.highPass (fs, lowCutHz.value());
        for (auto& f : highCutFilter)
            f.lowPass (fs, highCutHz.value());
    }

    // Wow (slow drift, up to 3.5 ms) and flutter (6.5 Hz, up to 0.3 ms), in samples.
    float wowOffset (float amount) noexcept
    {
        const auto step = 1.0 / fs;
        wowPhase += 0.6 * step;
        flutterPhase += 6.5 * step;
        wowPhase -= std::floor (wowPhase);
        flutterPhase -= std::floor (flutterPhase);
        wowDrift += (wowDriftTarget - wowDrift) * 0.0005f;
        const auto slow = 0.7f * std::sin (2.0f * dsp::pi * static_cast<float> (wowPhase)) + 0.3f * wowDrift;
        const auto fast = std::sin (2.0f * dsp::pi * static_cast<float> (flutterPhase));
        return amount * static_cast<float> (fs) * (0.0035f * slow + 0.0003f * fast);
    }

    float coefficient (double seconds) const noexcept { return static_cast<float> (std::exp (-1.0 / (seconds * fs))); }

    static float follow (float envelope, float input, float attack, float release) noexcept
    {
        const auto c = input > envelope ? attack : release;
        return input + c * (envelope - input);
    }

    double fs = 48000.0;
    TapeLoop tape;
    Granular grains;
    TapeStage stage;
    Diffuser diffuser;
    AgeDust age;
    std::array<dsp::Biquad, 2> lowCutFilter, highCutFilter;
    dsp::Smoother delay, speed, wow, diffuseAmount, feedbackGain, grainMix, drive, lowCutHz, highCutHz, ageAmount, duckingDb, output, wet, width, bypassMix;
    dsp::Random random { 0x6c8e9cf5u };

    float duckAttack = 0.0f, duckRelease = 0.0f, transientAttack = 0.0f, transientRelease = 0.0f;
    float duckEnvelope = 0.0f, transientEnvelope = 0.0f;
    bool transientArmed = true;
    float stopMultiplier = 1.0f, stopDown = 1.0f, stopUp = 0.0f;
    double wowPhase = 0.0, flutterPhase = 0.0;
    float wowDrift = 0.0f, wowDriftTarget = 0.0f;
    int controlCountdown = 0;
    float lockedWet = param::dryWet.defaultValue;
    bool previousSplice = false, previousClear = false, previousWetLock = false;
    int bursts = 0;
};
}
