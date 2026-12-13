// JUCE's slider and toggle states (getSliderState, getToggleState) call their
// valueChangedEvent listeners only for values the plugin sends, and the plugin doesn't send
// back a change the page made (WebParameterSync: the page already shows it). So a control
// that redraws from its listeners shows the old value after a drag, a click or a typed value
// made on the page.
//
// announceLocal(state) makes the state's setters call its listeners too, so every control
// can redraw from listeners alone, whoever changed the value. Use it on every state a
// capsule's own controls draw from:
//   const state = announceLocal(getSliderState(id));
// Calling it again on the same state does nothing. rotary.js redraws itself and doesn't need it.
export function announceLocal(state) {
  if (!state || state.announcesLocal) return state;
  state.announcesLocal = true;
  for (const setter of ["setNormalisedValue", "setValue"]) {
    if (typeof state[setter] !== "function") continue;
    const set = state[setter].bind(state);
    state[setter] = value => {
      set(value);
      state.valueChangedEvent.callListeners();
    };
  }
  return state;
}
