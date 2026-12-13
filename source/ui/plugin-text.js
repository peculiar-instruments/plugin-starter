import { getNativeFunction } from "./index.js";

// The plugin's own readout for a control and its reading of typed text
// (PluginProcessor::describeParameter, positionForText; params/TypedValue.h): "340 ms",
// "+6.0 dB", a step's name; typed "2.5 s", "800 Hz", "1.2k", "Lo-Fi". Hand them to
// createRotaryControl (format, parse) or createValueEntry (value-entry.js, parse) and show
// format()'s text.
//
// format describes the control's value in the plugin now, not the position it is given:
// the page sends a value to the plugin before it asks for the readout, and both go the same
// way in order, so they agree.
//
// The native functions are looked up on first use, so loading this module does nothing.
let native = null;
const functions = () => (native ??= {
  describeParameters: getNativeFunction("describeParameters"),
  positionForText: getNativeFunction("positionForText"),
});

export function pluginText(id) {
  return {
    format: () => Promise.resolve(functions().describeParameters([id])).then(texts => texts?.[id] ?? ""),
    parse: text => functions().positionForText(id, text),
  };
}
