import { getSliderState } from "./index.js";
import { pluginText } from "./plugin-text.js";
import { createRotaryControl } from "./rotary.js";

// The example capsule's controls: one knob per float parameter the plugin declares
// (PluginEditor.cpp sends their ids and defaults). data-param names the control for MIDI
// learn (midi.js) and the stylesheet. Each knob shows the plugin's readout ("-12.0 dB") and
// takes a typed value in those units (plugin-text.js).
export function build(panel, data) {
  for (const { id, defaultNormalised, valueLabels } of data.rotaryParameters ?? []) {
    const { format, parse } = pluginText(id);
    const control = createRotaryControl(id, getSliderState(id), defaultNormalised, valueLabels ?? [], format, undefined, parse);
    control.dataset.param = id;
    panel.append(control);
  }
}
