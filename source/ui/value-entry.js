const clampUnit = value => Math.max(0, Math.min(1, value));
const decimalNumber = /^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?$/i;

// A box for typing a control's value, for any control with a readout element (a knob's
// value, a fader's, a crossfader's). Double-click the readout to open it: Enter sets the
// value, Escape or clicking away closes it, text that reads as nothing marks it invalid.
//
// `parse`, if given, turns text into a position (0..1), or a promise of it: -1 for text that
// matches nothing, nothing at all for "not mine, read it as a plain number" (plugin-text.js).
// Without it, or when it passes, the text is a plain number on the parameter's own scale,
// its unit allowed after it ("40 %").
// `accepts` says whether the control takes typing now. `commit (position)` sets the
// value; the default sets it as one gesture and calls the state's valueChangedEvent
// listeners, so a control that redraws from them shows the new value.
//
// Returns { entry, open, close }: put `entry` beside the readout (it starts hidden, and is
// shown in the readout's place while open). Call open() for keyboard activation. The
// default class, value-entry, has plain styles in style.css; restyle it per control.
export function createValueEntry(state, { readout, parse = undefined, accepts = () => true, commit = undefined, className = "value-entry" }) {
  const entry = document.createElement("input");
  entry.className = className;
  entry.type = "text";
  entry.inputMode = parse ? "text" : "decimal";
  entry.hidden = true;

  // The default sets the value as one gesture and tells the state's listeners, as a value
  // from the plugin would (local-state.js), so the control redraws.
  const set = commit ?? (position => {
    state.sliderDragStarted();
    state.setNormalisedValue(clampUnit(position));
    state.sliderDragEnded();
    if (!state.announcesLocal) state.valueChangedEvent?.callListeners?.();
  });

  let ticket = 0;   // which box (and which Enter in it) a reply from `parse` is for

  function open() {
    if (!accepts() || readout.disabled || !entry.hidden) return;
    ++ticket;   // a reply still on its way from an earlier box doesn't count
    // Start from what the readout says, so the units are there to edit.
    entry.value = parse && readout.textContent ? readout.textContent.replace(/^~/, "") : String(state.getScaledValue());
    entry.removeAttribute("aria-invalid");
    readout.hidden = true;
    entry.hidden = false;
    entry.focus();
    entry.select();
  }

  function close(restoreFocus) {
    if (entry.hidden) return;
    ++ticket;
    readout.hidden = false;
    entry.hidden = true;
    if (restoreFocus) readout.focus?.();
  }

  readout.addEventListener("dblclick", open);
  entry.addEventListener("blur", () => close(false));
  entry.addEventListener("input", () => entry.removeAttribute("aria-invalid"));
  entry.addEventListener("keydown", async event => {
    if (event.key === "Escape") {
      event.preventDefault();
      close(true);
      return;
    }
    if (event.key !== "Enter") return;
    event.preventDefault();
    const text = entry.value.trim();
    if (parse) {
      const mine = ++ticket;
      let position;
      try {
        position = await parse(text);
      } catch {
        position = -1;
      }
      if (mine !== ticket || entry.hidden) return;
      if (typeof position === "number" && position >= 0) {
        set(position);
        close(true);
        return;
      }
      if (typeof position === "number") {
        entry.setAttribute("aria-invalid", "true");
        return;
      }
    }
    // A plain number on the parameter's own scale; its unit may follow ("40 %").
    const { start, end, skew, label } = state.properties;
    const plain = label && text.toLowerCase().endsWith(label.toLowerCase()) ? text.slice(0, -label.length).trim() : text;
    const number = Number(plain);
    if (!decimalNumber.test(plain) || !Number.isFinite(number) || !(end > start)) {
      entry.setAttribute("aria-invalid", "true");
      return;
    }
    set(Math.pow(clampUnit((number - start) / (end - start)), skew));
    close(true);
  });

  return { entry, open, close };
}
