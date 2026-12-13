#pragma once

// The plugin's capsule: its parameters, DSP and UI, in source/capsules/<name>/. The framework
// (PluginProcessor, PluginEditor, params/MidiMap.h, the tests) reaches it only through the
// `capsule` namespace below. A capsule provides:
//   capsule::param::floats, stepped, bools   its parameters, in host order (params/Params.h types)
//   capsule::Capsule                         its DSP:
//       static Settings read (Get&& get)     the settings, from get (parameter) = current value
//       void prepare (double sampleRate, const Settings&)
//       void process (float* left, float* right, int samples, const Settings&) noexcept
//   ui/capsule.js                            export function build (panel, data): its controls
//   midi-map.json                            the default MIDI CC map, one entry per parameter
// To use another capsule, include its header here and point the alias at its namespace, and
// set CAPSULE_DIR in CMakeLists.txt to its folder.
#include "example/ExampleCapsule.h"

namespace capsule = example;
