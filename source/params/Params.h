#pragma once

#include <array>

// The parameter table: every host parameter is declared here, once, and the processor,
// the editor, the MIDI map checks (MidiMap.h) and the state validation all read these
// lists. To add a parameter: declare it, add it to its list, and give it an entry in
// midi/midi-map.json.
namespace params
{
struct FloatParameter
{
    const char* id;
    const char* name;
    float minimum;
    float maximum;
    float defaultValue;
    float skew;
    const char* unit;
    int versionHint;
};

// A knob with named positions. Up to 11 labels; count says how many are used.
struct SteppedParameter
{
    const char* id;
    const char* name;
    std::array<const char*, 11> labels;
    int count;
    int defaultIndex;
    int versionHint;
};

struct BoolParameter
{
    const char* id;
    const char* name;
    bool defaultValue;
    int versionHint;
};

inline constexpr FloatParameter outputGain { "output_gain", "Output Gain", -60.0f, 0.0f, 0.0f, 1.0f, "dB", 1 };

// Host parameter order: floats, then stepped, then bools.
inline constexpr std::array floats { &outputGain };
inline constexpr std::array<const SteppedParameter*, 0> stepped {};
inline constexpr std::array<const BoolParameter*, 0> bools {};
}
