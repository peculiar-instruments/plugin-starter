#pragma once

#include "../../dsp/OutputGain.h"
#include "Parameters.h"

// The example capsule: Output Gain, ramped, nothing else. At 0 dB it passes audio through.
namespace example
{
struct Settings
{
    float gainDb = param::outputGain.defaultValue;
};

class Capsule
{
public:
    // get (parameter table entry) returns that parameter's current value, lock-free.
    template <typename Get>
    static Settings read (Get&& get) noexcept
    {
        return { get (param::outputGain) };
    }

    void prepare (double sampleRate, const Settings& settings) noexcept
    {
        gain.prepare (sampleRate, settings.gainDb);
    }

    // In place, stereo.
    void process (float* left, float* right, int samples, const Settings& settings) noexcept
    {
        gain.process (left, right, left, right, samples, settings.gainDb);
    }

private:
    dsp::OutputGain gain;
};
}
