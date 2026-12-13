# How it works

What the code does today, briefly. Agent-maintained: update it on the same branch when the
code it describes changes. Behaviour the plugin must have is in [SPEC.md](SPEC.md); each
parameter's range and default is in [CONTROLS.md](CONTROLS.md) (generated).

## Signal path

Stereo out; the input is mono or stereo. In `PluginProcessor::processBlock`:

1. MIDI CCs are applied to parameters (`receiveMidi`, see SPEC.md "MIDI control").
2. A mono input is copied to the right channel.
3. Output Gain (`dsp/OutputGain.h`): -60 to 0 dB, ramped over 20 ms to each new value,
   linear in amplitude. At its default (0 dB) the plugin passes audio through unchanged.

No latency, no tail. Bypassed (`processBlockBypassed`), MIDI is still applied and a mono input
is still copied to both sides; the gain is not applied, and on re-enable it ramps from the
last gain it rendered.

## Parameters

`params/Params.h` declares every host parameter in three lists (floats, stepped, bools), in
host order. The processor builds its parameter layout and its state validation from those
lists, and `params/MidiMap.h` checks them against `midi/midi-map.json` at compile time.

## State

`getStateInformation` saves the parameter tree (root tag `PluginState`, `schemaVersion` 1)
plus the learned MIDI mappings. `setStateInformation` rejects the whole state, keeping the
current values, if the tag or schema version differs, a parameter appears twice, or a value
is not a finite number in range. Unknown parameter ids are dropped.

## MIDI

`engine/MidiLearn.h` holds the default map (from the JSON, via the generated
`MidiMapData.inc`) and the learned mappings, published to the audio thread as one bit mask of
controls per channel and CC. `PluginProcessor` owns it, calls `handle` for each CC on the
audio thread, and `takeLearned` on a 10 ms message-thread timer.

## UI

`PluginEditor` is a `WebBrowserComponent` serving the files in `source/ui/` from binary data
(`PluginUI`). Each float parameter gets a `WebSliderRelay` and a rotary knob (`rotary.js`);
each bool parameter gets a `WebToggleButtonRelay` (the page draws none yet). Parameter values
reach the page through `WebParameterSync`, at most once a frame per control, and the next
frame waits for the page's `pluginFrameHandled`. MIDI learn is native functions (`midiLearn`,
`midiCancelLearn`, `midiForget`, `midiForgetAll`, `midiState`) called from `midi.js`. The page
is drawn at 360 x 280 and scaled to the window, which resizes at that aspect ratio.
