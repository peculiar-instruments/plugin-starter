#pragma once

#include "../../params/Params.h"

// The example capsule's parameters. Every one needs an entry in midi-map.json, beside this file.
namespace example::param
{
inline constexpr params::FloatParameter outputGain { "output_gain", "Output Gain", -60.0f, 0.0f, 0.0f, 1.0f, "dB", 1 };

// Host parameter order: floats, then stepped, then bools.
inline constexpr std::array floats { &outputGain };
inline constexpr std::array<const params::SteppedParameter*, 0> stepped {};
inline constexpr std::array<const params::BoolParameter*, 0> bools {};
}
