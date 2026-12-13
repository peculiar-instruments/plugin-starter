#pragma once

#include "../../params/Params.h"

// REEL's parameters (namespace capsule::param, the same in every capsule). Every one needs an
// entry in midi-map.json, beside this file. Log-curve knobs use a skew that puts the geometric
// mean of the range at the knob's centre.
namespace capsule::param
{
// Encoders E1-E8.
inline constexpr params::FloatParameter delayTime { "delay_time", "Time", 20.0f, 4000.0f, 340.0f, 0.2551f, "ms", 1 };
inline constexpr params::FloatParameter tapeSpeed { "tape_speed", "Speed", 0.25f, 2.0f, 1.0f, 1.0f, "x", 1 };
inline constexpr params::FloatParameter wowFlutter { "wow_flutter", "Wow / Flutter", 0.0f, 100.0f, 15.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter diffuse { "diffuse", "Diffuse", 0.0f, 100.0f, 0.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter grainPitch { "grain_pitch", "Pitch", -24.0f, 24.0f, 0.0f, 1.0f, "st", 1 };
inline constexpr params::FloatParameter grainSize { "grain_size", "Grain Size", 10.0f, 800.0f, 120.0f, 0.3018f, "ms", 1 };
inline constexpr params::FloatParameter grainDensity { "grain_density", "Density", 1.0f, 50.0f, 10.0f, 0.3319f, "grains/s", 1 };
inline constexpr params::FloatParameter grainSpray { "grain_spray", "Spray", 0.0f, 500.0f, 50.0f, 1.0f, "ms", 1 };

// Faders F1-F9.
inline constexpr params::FloatParameter feedback { "feedback", "Feedback", 0.0f, 110.0f, 45.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter grainMix { "grain_mix", "Grain Mix", 0.0f, 100.0f, 50.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter tapeDrive { "tape_drive", "Tape Drive", 0.0f, 24.0f, 6.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter lowCut { "low_cut", "Low Cut", 20.0f, 1000.0f, 80.0f, 0.3319f, "Hz", 1 };
inline constexpr params::FloatParameter highCut { "high_cut", "High Cut", 1000.0f, 20000.0f, 12000.0f, 0.4078f, "Hz", 1 };
inline constexpr params::FloatParameter ageDust { "age_dust", "Age / Dust", 0.0f, 100.0f, 20.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter ducking { "ducking", "Ducking", 0.0f, 24.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter outputGain { "output_gain", "Output", -24.0f, 12.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter dryWet { "dry_wet", "Dry / Wet", 0.0f, 100.0f, 50.0f, 1.0f, "%", 1 };

// Encoder pushes P2-P8.
inline constexpr params::SteppedParameter speedSnap { "speed_snap", "Speed Snap", { "1.0x", "0.5x", "2.0x" }, 3, 0, 1 };
inline constexpr params::SteppedParameter tapeStock { "tape_stock", "Tape Stock", { "Studio", "70s Oxide", "Lo-Fi" }, 3, 0, 1 };
inline constexpr params::SteppedParameter stereoWidth { "stereo_width", "Stereo Width", { "0%", "100%", "200%" }, 3, 1, 1 };
inline constexpr params::SteppedParameter pitchQuantize { "pitch_quantize", "Pitch Quantize", { "Free", "Octave", "Fifths", "Chromatic" }, 4, 0, 1 };
inline constexpr params::SteppedParameter grainWindow { "grain_window", "Grain Window", { "Hann", "Gauss", "Pluck", "Rect" }, 4, 0, 1 };
inline constexpr params::SteppedParameter grainTrigger { "grain_trigger", "Grain Trigger", { "Continuous", "Transient-Spawn" }, 2, 0, 1 };
inline constexpr params::SteppedParameter grainRevProb { "grain_rev_prob", "Reverse Prob", { "0%", "50%", "100%" }, 3, 0, 1 };

// Buttons B1-B8. Splice and Clear are momentary in the map (on while held) and fire on the
// press, so the capsule needs nothing to turn them off. Wet Lock and Focus View are host
// parameters so the UC4 (CC 60, 61) and a click both reach them.
inline constexpr params::BoolParameter freeze { "freeze", "Freeze", false, 1 };
inline constexpr params::BoolParameter tapeStop { "tape_stop", "Tape Stop", false, 1 };
inline constexpr params::BoolParameter reverse { "reverse", "Reverse", false, 1 };
inline constexpr params::BoolParameter splice { "splice", "Splice", false, 1 };
inline constexpr params::BoolParameter clearBuffer { "clear_buffer", "Clear", false, 1 };
inline constexpr params::BoolParameter wetLock { "wet_lock", "Wet Lock", false, 1 };
inline constexpr params::BoolParameter focusView { "focus_view", "Focus View", false, 1 };
inline constexpr params::BoolParameter bypass { "bypass", "Bypass", false, 1 };

// Host parameter order: floats, then stepped, then bools. The framework tests drive the first
// knob and expect CC steps to land exactly on 0-127, which a strongly skewed knob (Time) misses
// by float rounding near its minimum, so Speed (linear) comes first.
inline constexpr std::array floats { &tapeSpeed, &delayTime, &wowFlutter, &diffuse, &grainPitch, &grainSize, &grainDensity, &grainSpray,
                                     &feedback, &grainMix, &tapeDrive, &lowCut, &highCut, &ageDust, &ducking, &outputGain, &dryWet };
inline constexpr std::array stepped { &speedSnap, &tapeStock, &stereoWidth, &pitchQuantize, &grainWindow, &grainTrigger, &grainRevProb };
inline constexpr std::array bools { &freeze, &tapeStop, &reverse, &splice, &clearBuffer, &wetLock, &focusView, &bypass };
}
