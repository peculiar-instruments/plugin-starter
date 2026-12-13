import { getSliderState } from "./index.js";
import { createRotaryControl } from "./rotary.js";

// The example capsule's controls: one knob per float parameter the plugin declares
// (PluginEditor.cpp sends their ids and defaults). data-param names the control for MIDI
// learn (midi.js) and the stylesheet.
export function build(panel, data) {
  for (const { id, defaultNormalised, valueLabels } of data.rotaryParameters ?? []) {
    const control = createRotaryControl(id, getSliderState(id), defaultNormalised, valueLabels ?? []);
    control.dataset.param = id;
    panel.append(control);
  }
}
