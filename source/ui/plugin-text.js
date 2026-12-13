import { getNativeFunction } from "./index.js";

const describeParameters = getNativeFunction("describeParameters");
const positionForText = getNativeFunction("positionForText");

// The plugin's own readout for a control and its reading of typed text
// (PluginProcessor::describeParameter, positionForText; params/TypedValue.h): "340 ms",
// "+6.0 dB", a step's name; typed "2.5 s", "800 Hz", "1.2k", "Lo-Fi". Hand them to
// createRotaryControl (format, parse) or createValueEntry (value-entry.js, parse) and show format()'s text.
export function pluginText(id) {
  return {
    format: () => Promise.resolve(describeParameters([id])).then(texts => texts?.[id] ?? ""),
    parse: text => positionForText(id, text),
  };
}
