import { getNativeFunction, getSliderState, getToggleState } from "./index.js";
import { pluginText } from "./plugin-text.js";
import { createValueEntry } from "./value-entry.js";

// REEL's panel, ported from reel-uc4-prototype.html: a parameter-driven tape-machine canvas on
// the left and a Faderfox UC4 dock on the right, laid out like the hardware: encoders E1-E4
// (tape) and E5-E8 (grains) with their pushes, the 4-character display, faders F1-F8, green
// buttons B1-B8 and the crossfader F9. Every control is a host parameter through the WebView
// bridge and carries data-param for MIDI learn (midi.js). The CC under each control is its
// default from midi-map.json (the plugin's midiState).
//
// Each encoder, fader and F9 shows the plugin's readout (plugin-text.js), and takes a typed
// value: double-click it, type ("2.5 s", "800 Hz", "1.2k", "-6"), Enter (value-entry.js).
//
// The canvas: drag across it for Spray, up and down for Pitch; hold a capstan for Tape Stop.
// Focus View (B7) folds the dock into a rail and shows each change as a toast.

const DESIGN_W = 720;
const DESIGN_H = 560;

// [id, tag, label, log]
const ENCODERS = [
  ["delay_time", "E1", "TIME", true], ["tape_speed", "E2", "SPEED", false], ["wow_flutter", "E3", "WOW/FLUT", false], ["diffuse", "E4", "DIFFUSE", false],
  ["grain_pitch", "E5", "PITCH", false], ["grain_size", "E6", "GRN SIZE", true], ["grain_density", "E7", "DENSITY", true], ["grain_spray", "E8", "SPRAY", false],
];
// Encoder pushes P1-P8; P1 is unused in v1.
const PUSHES = [null, ["speed_snap", "P2", "SNAP"], ["tape_stock", "P3", "STOCK"], ["stereo_width", "P4", "STEREO"],
  ["pitch_quantize", "P5", "QUANTIZE"], ["grain_window", "P6", "WINDOW"], ["grain_trigger", "P7", "TRIGGER"], ["grain_rev_prob", "P8", "REV PROB"]];
const FADERS = [
  ["feedback", "F1", "FDBK"], ["grain_mix", "F2", "GRAIN"], ["tape_drive", "F3", "DRIVE"], ["low_cut", "F4", "LO CUT"],
  ["high_cut", "F5", "HI CUT"], ["age_dust", "F6", "AGE"], ["ducking", "F7", "DUCK"], ["output_gain", "F8", "OUT"],
];
// [id, tag, label, momentary]
const BUTTONS = [
  ["freeze", "B1", "FREEZE", false], ["tape_stop", "B2", "STOP", true], ["reverse", "B3", "REV", false], ["splice", "B4", "SPLICE", true],
  ["clear_buffer", "B5", "CLEAR", true], ["wet_lock", "B6", "WET LK", false], ["focus_view", "B7", "FOCUS", false], ["bypass", "B8", "BYPASS", false],
];

const STYLE = `
:root {
  --design-w: ${DESIGN_W}px; --design-h: ${DESIGN_H}px;
  --r-bg: #0c0d0f; --r-dock: #181a1f; --r-border: #2a2e36; --r-text: #e2e5ea; --r-muted: #7c8492;
  --r-oxide: #d96b27; --r-cyan: #38d6e8; --r-green: #2ecc71;
  --r-mono: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
}
html, body { background: var(--r-bg); }
.stage { padding: 0; display: block; color: var(--r-text); }
#product { display: none; }
#controls.reel { display: grid; grid-template-columns: 1fr 276px; height: 100%; gap: 0; align-items: stretch; justify-content: stretch; }
#controls.reel.focus { grid-template-columns: 1fr 36px; }

.reel-canvas-pane { position: relative; overflow: hidden; background: #090a0c; }
.reel-canvas-pane canvas { position: absolute; inset: 0; width: 100%; height: 100%; display: block; touch-action: none; cursor: crosshair; }
.reel-hud { position: absolute; top: 10px; left: 10px; right: 10px; display: flex; gap: 4px; align-items: center; flex-wrap: wrap; pointer-events: none; }
.reel-brand { font: 700 12px/1 var(--r-mono); letter-spacing: .14em; color: var(--r-oxide); margin-right: 4px; }
.reel-pill { background: rgba(20,22,26,.82); border: 1px solid #2b303a; border-radius: 3px; padding: 2px 5px; font: 9px/1.2 var(--r-mono); color: var(--r-muted); }
.reel-pill.on { border-color: var(--r-oxide); color: #ffcca8; }
.reel-pill.freeze { border-color: var(--r-cyan); color: var(--r-cyan); }
.reel-hint { position: absolute; bottom: 10px; left: 12px; font: 10px/1 var(--r-mono); color: rgba(180,190,205,.55); pointer-events: none; }
.reel-toast { position: absolute; bottom: 12px; right: 12px; background: rgba(16,18,22,.92); border: 1px solid var(--r-oxide); border-radius: 4px;
  padding: 5px 9px; font: 12px/1.2 var(--r-mono); color: #ffdec7; opacity: 0; transform: translateY(6px); transition: opacity .15s, transform .15s; pointer-events: none; }
.reel-toast.show { opacity: 1; transform: translateY(0); }

.uc4 { box-sizing: border-box; display: flex; flex-direction: column; gap: 6px; padding: 8px 8px 9px; min-height: 0;
  background: var(--r-dock); border-left: 1px solid var(--r-border); font-family: var(--r-mono); }
.uc4-rail { display: none; }
.focus .uc4 { padding: 8px 4px; }
.focus .uc4 > :not(.uc4-rail) { display: none; }
.focus .uc4-rail { display: flex; flex-direction: column; align-items: center; gap: 10px; height: 100%; }
.uc4-rail .rail-name { writing-mode: vertical-rl; margin: auto 0; font: 11px/1 var(--r-mono); letter-spacing: .2em; color: var(--r-muted); }
.uc4-rail button { width: 26px; height: 22px; font: 8px/1 var(--r-mono); }

.uc4-row { display: grid; grid-template-columns: repeat(4, 1fr); gap: 5px; }
.enc { background: #13151a; border: 1px solid #252932; border-radius: 5px; padding: 4px 3px; display: flex; flex-direction: column; align-items: center; gap: 2px; min-width: 0; }
.enc-tag { font-size: 8px; color: var(--r-muted); white-space: nowrap; }
.enc-knob { width: 34px; height: 34px; border-radius: 50%; position: relative; cursor: ns-resize; touch-action: none;
  background: radial-gradient(circle at 35% 30%, #3a3f4a, #17191e 72%); border: 2px solid #434956; }
.enc-pointer { position: absolute; top: 3px; left: 50%; width: 2px; height: 11px; margin-left: -1px; border-radius: 1px; background: var(--r-oxide); transform-origin: 50% 14px; }
.enc-name { font: 600 8px/1.1 var(--sans); letter-spacing: .04em; text-align: center; white-space: nowrap; }
.enc-val { font-size: 8.5px; color: var(--r-cyan); white-space: nowrap; }
.enc-push { width: 100%; background: #1d2028; border: 1px solid #303542; border-radius: 3px; color: #c7cdd8; font: 7.5px/1.4 var(--r-mono);
  padding: 1px 2px; cursor: pointer; text-align: center; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.enc-push:hover { border-color: var(--r-oxide); }
.enc-push:active { background: #382412; }
.enc-push[disabled] { opacity: .35; cursor: default; }

.uc4-led { display: flex; align-items: center; justify-content: space-between; background: #101215; border: 1px solid #262a32; border-radius: 4px; padding: 3px 8px; }
.uc4-led .sub { font-size: 8px; color: var(--r-muted); text-transform: uppercase; }
.uc4-led .display { background: #1a0606; border: 1px solid #3d1212; border-radius: 3px; padding: 1px 8px; min-width: 62px; text-align: center;
  font: 700 16px/1.2 var(--r-mono); letter-spacing: .2em; color: #ff2a2a; text-shadow: 0 0 8px rgba(255,42,42,.7); }

.uc4-faders { flex: 1; min-height: 0; display: grid; grid-template-columns: repeat(8, 1fr); gap: 3px; }
.fader { background: #13151a; border: 1px solid #242830; border-radius: 4px; padding: 4px 1px; display: flex; flex-direction: column; align-items: center; gap: 3px; min-width: 0; min-height: 0; }
.fader-lbl { font: 600 7.5px/1.1 var(--sans); text-align: center; white-space: nowrap; }
.fader-cc { font-size: 7px; color: var(--r-muted); }
.fader-track { width: 8px; flex: 1; min-height: 0; background: #0a0b0d; border: 1px solid #2c313b; border-radius: 4px; position: relative; cursor: ns-resize; touch-action: none; margin-bottom: 5px; }
.fader-fill { position: absolute; bottom: 0; left: 0; right: 0; background: var(--r-oxide); border-radius: 3px; pointer-events: none; }
.fader-thumb { position: absolute; left: -6px; width: 18px; height: 9px; background: #d0d5df; border: 1px solid #111; border-radius: 2px; transform: translateY(50%); pointer-events: none; }
.fader-val { font-size: 7px; color: var(--r-muted); white-space: nowrap; }

.uc4-buttons { display: grid; grid-template-columns: repeat(8, 1fr); gap: 3px; }
.uc4-btn { background: #17231c; border: 1px solid #2a4736; border-radius: 4px; color: #88b89b; font: 7px/1.2 var(--r-mono); padding: 4px 1px;
  cursor: pointer; text-align: center; white-space: pre; overflow: hidden; }
.uc4-btn[data-on="true"] { background: #1f5c39; border-color: var(--r-green); color: #eafff2; box-shadow: 0 0 8px rgba(46,204,113,.35); }

.uc4-xfade { background: #13151a; border: 1px solid #252932; border-radius: 5px; padding: 5px 9px 8px; display: flex; flex-direction: column; gap: 5px; }
.uc4-xfade .head { display: flex; justify-content: space-between; font-size: 9px; }
.uc4-xfade .head .cc { color: var(--r-muted); }
.uc4-xfade .track { height: 10px; background: #0a0b0d; border: 1px solid #2e333e; border-radius: 6px; position: relative; cursor: ew-resize; touch-action: none; }
.uc4-xfade .fill { position: absolute; top: 0; bottom: 0; left: 0; background: var(--r-oxide); border-radius: 5px; pointer-events: none; }
.uc4-xfade .thumb { position: absolute; top: -4px; width: 14px; height: 16px; background: #d9dee8; border: 1px solid #111; border-radius: 3px; transform: translateX(-50%); pointer-events: none; }
.uc4-xfade[data-locked="true"] .track { cursor: not-allowed; opacity: .5; }
.enc-val, .fader-val, .uc4-xfade .val { cursor: text; }
.reel-entry { width: 100%; height: 12px; padding: 0 2px; font: 8px/12px var(--r-mono); color: var(--r-cyan); background: #0a0b0d;
  border: 1px solid var(--r-oxide); border-radius: 2px; text-align: center; }
.fader .reel-entry { width: 30px; font-size: 7px; }
.uc4-xfade .reel-entry { width: 64px; height: 13px; font-size: 9px; }
`;

const clamp01 = v => Math.max(0, Math.min(1, v));

function formatValue(state, labels) {
  if (labels && labels.length > 1) return labels[Math.round(state.getNormalisedValue() * (labels.length - 1))] ?? "";
  const v = state.getScaledValue();
  const unit = state.properties?.label ?? "";
  if (unit === "Hz") return v >= 1000 ? `${(v / 1000).toFixed(1)}k` : `${Math.round(v)}Hz`;
  if (unit === "x") return `${v.toFixed(2)}x`;
  if (unit === "st") return `${v > 0 ? "+" : ""}${Math.round(v)}st`;
  if (unit === "dB") return `${v > 0 ? "+" : ""}${v.toFixed(1)}dB`;
  if (unit === "ms") return v >= 1000 ? `${(v / 1000).toFixed(2)}s` : `${Math.round(v)}ms`;
  if (unit === "grains/s") return `${Math.round(v)}/s`;
  return `${Math.round(v)}${unit}`;
}

function setNormalised(state, value) {
  state.sliderDragStarted();
  state.setNormalisedValue(clamp01(value));
  state.sliderDragEnded();
}

// Drag a float parameter along one axis; Shift for fine. Returns nothing; calls onDown first.
function dragParameter(element, state, { axis, absolute = false, locked = () => false }) {
  let drag = null;
  const fromPointer = event => {
    const box = element.getBoundingClientRect();
    return axis === "x" ? (event.clientX - box.left) / box.width : 1 - (event.clientY - box.top) / box.height;
  };
  element.addEventListener("pointerdown", event => {
    if (event.button !== 0 || event.ctrlKey || locked()) return;
    event.preventDefault();
    element.setPointerCapture(event.pointerId);
    drag = { x: event.clientX, y: event.clientY, from: state.getNormalisedValue() };
    state.sliderDragStarted();
    if (absolute) state.setNormalisedValue(clamp01(fromPointer(event)));
  });
  element.addEventListener("pointermove", event => {
    if (!drag) return;
    if (absolute && !event.shiftKey) { state.setNormalisedValue(clamp01(fromPointer(event))); return; }
    const box = element.getBoundingClientRect();
    const span = axis === "x" ? box.width : axis === "y" ? box.height : 150 * box.height / element.offsetHeight;
    const delta = axis === "x" ? event.clientX - drag.x : drag.y - event.clientY;
    state.setNormalisedValue(clamp01(drag.from + delta / span / (event.shiftKey ? 8 : 1)));
  });
  for (const type of ["pointerup", "pointercancel"])
    element.addEventListener(type, () => {
      if (!drag) return;
      drag = null;
      state.sliderDragEnded();
    });
}

// The plugin's readout, tightened to fit the dock: no space before the unit, kHz as k,
// Density's "grains/s" left to its label ("340ms", "+6.0dB", "12.0k", "10.0"). The typing
// box starts from this text, and the plugin reads it back as it is (a bare number is in
// the knob's own unit).
const compact = text => text.replace(/ kHz$/, "k").replace(/ grains\/s$/, "").replace(/ (ms|s|Hz|dB|%|st|x)$/, "$1");

// Keeps `element` showing the plugin's readout for `id`, with the same rule as rotary.js:
// at most one request in flight, one more for the latest value when it answers, and a
// request unanswered for a second doesn't stop it. Shows `fallback()` until the first reply.
function liveReadout(element, state, id, fallback) {
  const { format } = pluginText(id);
  let asking = false, askAgain = false, request = 0;
  const describe = () => {
    if (asking) { askAgain = true; return; }
    asking = true;
    const mine = ++request;
    const done = () => {
      if (mine !== request || !asking) return;
      asking = false;
      if (askAgain) { askAgain = false; describe(); }
    };
    const timer = setTimeout(done, 1000);
    Promise.resolve()
      .then(() => format())
      .then(text => { if (mine === request) element.textContent = text ? compact(text) : fallback(); },
            () => { if (mine === request) element.textContent = fallback(); })
      .finally(() => { clearTimeout(timer); done(); });
  };
  if (!element.textContent) element.textContent = fallback();
  state.valueChangedEvent.addListener(describe);
  describe();
}

// A typing box in place of `readout` while it's open.
function addEntry(readout, state, id) {
  const { entry } = createValueEntry(state, { readout, parse: pluginText(id).parse, className: "value-entry reel-entry" });
  readout.after(entry);
}

function createEncoder([id, tag, label], state, defaultNormalised, cc) {
  const cell = document.createElement("div");
  cell.className = "enc";
  cell.dataset.param = id;
  const tagEl = document.createElement("div");
  tagEl.className = "enc-tag";
  tagEl.textContent = cc ? `${tag} ${cc.replace(" ", "")}` : tag;
  const knob = document.createElement("div");
  knob.className = "enc-knob";
  const pointer = document.createElement("div");
  pointer.className = "enc-pointer";
  knob.append(pointer);
  const name = document.createElement("div");
  name.className = "enc-name";
  name.textContent = label;
  const value = document.createElement("div");
  value.className = "enc-val";
  cell.append(tagEl, knob, name, value);

  dragParameter(knob, state, { axis: "knob" });
  knob.addEventListener("dblclick", () => setNormalised(state, defaultNormalised));
  value.title = "Double-click to type a value";
  liveReadout(value, state, id, () => formatValue(state));
  addEntry(value, state, id);
  const render = () => {
    pointer.style.transform = `rotate(${-135 + state.getNormalisedValue() * 270}deg)`;
  };
  state.valueChangedEvent.addListener(render);
  state.propertiesChangedEvent.addListener(render);
  render();
  return cell;
}

// An encoder push: steps its choice on each click, like the UC4 push.
function createPush(entry, state, labels, cc) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = "enc-push";
  if (!entry) {
    button.disabled = true;
    button.textContent = "P1 -";
    return button;
  }
  const [id, tag] = entry;
  button.dataset.param = id;
  button.title = cc ? `${tag} ${cc}` : tag;
  const count = Math.max(2, labels.length);
  const current = () => Math.round(state.getNormalisedValue() * (count - 1));
  const render = () => { button.textContent = `${tag}: ${labels[current()] ?? ""}`; };
  button.addEventListener("click", event => {
    if (event.ctrlKey) return;
    setNormalised(state, ((current() + 1) % count) / (count - 1));
  });
  state.valueChangedEvent.addListener(render);
  render();
  return button;
}

function createFader([id, tag, label], state, defaultNormalised, cc) {
  const col = document.createElement("div");
  col.className = "fader";
  col.dataset.param = id;
  const name = document.createElement("div");
  name.className = "fader-lbl";
  name.textContent = label;
  const ccEl = document.createElement("div");
  ccEl.className = "fader-cc";
  ccEl.textContent = cc ? cc.replace("CC ", "") : tag;
  const track = document.createElement("div");
  track.className = "fader-track";
  const fill = document.createElement("div");
  fill.className = "fader-fill";
  const thumb = document.createElement("div");
  thumb.className = "fader-thumb";
  track.append(fill, thumb);
  const value = document.createElement("div");
  value.className = "fader-val";
  col.append(name, ccEl, track, value);

  dragParameter(track, state, { axis: "y", absolute: true });
  track.addEventListener("dblclick", () => setNormalised(state, defaultNormalised));
  value.title = "Double-click to type a value";
  liveReadout(value, state, id, () => formatValue(state));
  addEntry(value, state, id);
  const render = () => {
    const pct = state.getNormalisedValue() * 100;
    fill.style.height = `${pct}%`;
    thumb.style.bottom = `${pct}%`;
  };
  state.valueChangedEvent.addListener(render);
  state.propertiesChangedEvent.addListener(render);
  render();
  return col;
}

function createCrossfader(state, defaultNormalised, cc, locked) {
  const box = document.createElement("div");
  box.className = "uc4-xfade";
  box.dataset.param = "dry_wet";
  box.innerHTML = `<div class="head"><span>F9 DRY / WET <span class="cc"></span></span><span class="val"></span></div>
    <div class="track"><div class="fill"></div><div class="thumb"></div></div>`;
  box.querySelector(".cc").textContent = cc ?? "";
  const track = box.querySelector(".track"), fill = box.querySelector(".fill"), thumb = box.querySelector(".thumb"), val = box.querySelector(".val");
  dragParameter(track, state, { axis: "x", absolute: true, locked });
  track.addEventListener("dblclick", () => { if (!locked()) setNormalised(state, defaultNormalised); });
  val.title = "Double-click to type a value";
  liveReadout(val, state, "dry_wet", () => formatValue(state));
  // Wet Lock (B6) holds Dry / Wet against edits here too.
  const { entry } = createValueEntry(state, { readout: val, parse: pluginText("dry_wet").parse, accepts: () => !locked(), className: "value-entry reel-entry" });
  val.after(entry);
  const render = () => {
    const pct = state.getNormalisedValue() * 100;
    fill.style.width = `${pct}%`;
    thumb.style.left = `${pct}%`;
    box.dataset.locked = locked() ? "true" : "false";
  };
  state.valueChangedEvent.addListener(render);
  box.refresh = render;
  render();
  return box;
}

// A UC4 green button: latched ones flip on click, momentary ones are on while held.
function createButton([id, tag, label, momentary], state) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = "uc4-btn";
  button.dataset.param = id;
  button.textContent = `${tag}\n${label}`;
  const render = () => { button.dataset.on = state.getValue() ? "true" : "false"; };
  if (momentary) {
    button.addEventListener("pointerdown", event => {
      if (event.button !== 0 || event.ctrlKey) return;
      button.setPointerCapture(event.pointerId);
      state.setValue(true);
    });
    for (const type of ["pointerup", "pointercancel"])
      button.addEventListener(type, () => { if (state.getValue()) state.setValue(false); });
  } else {
    button.addEventListener("click", event => {
      if (event.ctrlKey) return;
      state.setValue(!state.getValue());
    });
  }
  state.valueChangedEvent.addListener(render);
  render();
  return button;
}

// The machine, from the prototype's draw loop: capstans turning at Speed x Snap (backwards on
// Reverse, winding down on Freeze or Tape Stop), feedback arcs, the oxide ribbon with Wow /
// Flutter and Drive glow, Age dust, the grain cloud, and Splice / Clear flashes.
function createMachine(pane, canvas, states, labels, toast) {
  const ctx = canvas.getContext("2d");
  const value = id => states[id].getScaledValue();
  const norm = id => states[id].getNormalisedValue();
  const index = id => Math.round(norm(id) * ((labels[id]?.length ?? 2) - 1));
  const on = id => !!states[id].getValue();

  let width = 1, height = 1;
  let reelAngle = 0, speedActual = 1, grainBudget = 0, last = performance.now();
  let spliceFlash = 0, clearFlash = 0, capstanHeld = false;
  let capL = { x: 0, y: 0, r: 1 }, capR = { x: 0, y: 0, r: 1 };
  const grains = [];

  const resize = () => {
    width = Math.max(1, pane.clientWidth);
    height = Math.max(1, pane.clientHeight);
    const box = pane.getBoundingClientRect();
    const scale = (box.width / width) * (window.devicePixelRatio || 1);
    canvas.width = Math.round(width * scale);
    canvas.height = Math.round(height * scale);
    ctx.setTransform(scale, 0, 0, scale, 0, 0);
  };
  new ResizeObserver(resize).observe(pane);
  window.addEventListener("resize", resize);
  resize();

  const spawn = count => {
    const pitch = value("grain_pitch"), spray = value("grain_spray"), size = norm("grain_size");
    const revProb = index("grain_rev_prob") * 0.5;
    for (let i = 0; i < count; i++) {
      const reversed = Math.random() < revProb;
      grains.push({
        x: width * 0.5 + (Math.random() - 0.5) * (80 + spray * 0.65),
        y: height * 0.54 + (Math.random() - 0.5) * 18,
        vx: (reversed ? -1 : 1) * (0.5 + Math.random() * 1.4),
        vy: -0.35 - (pitch / 24) * 1.4 + (Math.random() - 0.5) * 0.4,
        life: 1, decay: 0.006 + (1 - size) * 0.015, size: 2.5 + size * 9, pitch,
      });
    }
    if (grains.length > 160) grains.splice(0, grains.length - 160);
  };

  states.splice.valueChangedEvent.addListener(() => { if (on("splice")) { spliceFlash = 1; spawn(6); } });
  states.clear_buffer.valueChangedEvent.addListener(() => { if (on("clear_buffer")) { clearFlash = 1; grains.length = 0; } });

  function draw(now) {
    const dt = Math.min(0.05, (now - last) / 1000);
    last = now;
    const w = width, h = height;
    ctx.clearRect(0, 0, w, h);

    const bypass = on("bypass"), freeze = on("freeze"), stop = on("tape_stop") || capstanHeld, rev = on("reverse");
    const speed = value("tape_speed") * [1, 0.5, 2][index("speed_snap")];
    const wow = value("wow_flutter") / 100, feedback = value("feedback") / 110, drive = value("tape_drive") / 24, age = value("age_dust") / 100;

    const target = freeze || stop ? 0 : rev ? -speed : speed;
    speedActual += (target - speedActual) * Math.min(1, dt * (target === 0 ? 3.5 : 5.5));
    reelAngle += speedActual * dt * 2.4;

    const r = Math.min(w * 0.12, h * 0.15);
    capL = { x: w * 0.25, y: h * 0.48, r };
    capR = { x: w * 0.75, y: h * 0.48, r };

    if (feedback > 0.05 && !bypass) {
      ctx.save();
      ctx.strokeStyle = `rgba(217,107,39,${(feedback * 0.35).toFixed(2)})`;
      ctx.lineWidth = 1.2;
      for (let i = 1; i <= 3; i++) {
        ctx.beginPath();
        ctx.moveTo(capL.x, capL.y);
        ctx.quadraticCurveTo(w * 0.5, capL.y - r * (1.2 + i * 0.45), capR.x, capR.y);
        ctx.stroke();
      }
      ctx.restore();
    }

    const ribY = capL.y + r * 0.85;
    ctx.save();
    ctx.beginPath();
    for (let i = 0; i <= 48; i++) {
      const t = i / 48;
      const x = capL.x + (capR.x - capL.x) * t;
      const y = ribY + Math.sin(now * 0.005 + t * 9) * wow * 14 * Math.sin(t * Math.PI);
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    }
    ctx.strokeStyle = bypass ? "#3b404a" : freeze ? "#38d6e8" : "#d96b27";
    ctx.lineWidth = 3 + drive * 3;
    ctx.shadowColor = freeze ? "rgba(56,214,232,0.5)" : `rgba(217,107,39,${0.25 + drive * 0.55})`;
    ctx.shadowBlur = 10 + drive * 16;
    ctx.stroke();
    ctx.restore();

    if (freeze) {
      ctx.strokeStyle = "#38d6e8";
      ctx.lineWidth = 2;
      ctx.strokeRect(w * 0.5 - 55, ribY - 18, 110, 36);
    }

    for (const c of [capL, capR]) {
      ctx.save();
      ctx.translate(c.x, c.y);
      ctx.beginPath();
      ctx.arc(0, 0, c.r, 0, Math.PI * 2);
      ctx.fillStyle = "#15181e";
      ctx.fill();
      ctx.lineWidth = 2;
      ctx.strokeStyle = stop ? "#e74c3c" : "#3a404d";
      ctx.stroke();
      ctx.rotate(reelAngle);
      for (let s = 0; s < 3; s++) {
        ctx.rotate((Math.PI * 2) / 3);
        ctx.beginPath();
        ctx.moveTo(10, 0);
        ctx.lineTo(c.r - 10, 0);
        ctx.strokeStyle = "#626b7a";
        ctx.lineWidth = 4;
        ctx.stroke();
      }
      ctx.beginPath();
      ctx.arc(0, 0, 10, 0, Math.PI * 2);
      ctx.fillStyle = "#d96b27";
      ctx.fill();
      ctx.restore();
    }

    if (age > 0.05 && !bypass) {
      ctx.fillStyle = "rgba(235,210,180,0.35)";
      for (let i = 0; i < Math.floor(age * 16); i++)
        ctx.fillRect(capL.x + Math.random() * (capR.x - capL.x), ribY + (Math.random() - 0.5) * 16, 2, 2);
    }

    if (!bypass && index("grain_trigger") === 0) {
      grainBudget += value("grain_density") * dt;
      while (grainBudget >= 1) { spawn(1); grainBudget -= 1; }
    }
    const mix = 0.25 + 0.75 * value("grain_mix") / 100;
    for (let i = grains.length - 1; i >= 0; i--) {
      const g = grains[i];
      g.x += g.vx; g.y += g.vy; g.life -= g.decay;
      if (g.life <= 0) { grains.splice(i, 1); continue; }
      ctx.fillStyle = `${g.pitch >= 0 ? "rgba(56,214,232," : "rgba(230,100,50,"}${(g.life * mix).toFixed(2)})`;
      ctx.beginPath();
      ctx.arc(g.x, g.y, g.size * g.life, 0, Math.PI * 2);
      ctx.fill();
    }

    if (spliceFlash > 0) {
      ctx.fillStyle = `rgba(255,200,120,${spliceFlash * 0.25})`;
      ctx.fillRect(0, 0, w, h);
      spliceFlash = Math.max(0, spliceFlash - dt * 4);
    }
    if (clearFlash > 0) {
      ctx.fillStyle = `rgba(56,214,232,${clearFlash * 0.2})`;
      ctx.fillRect(0, 0, w, h);
      clearFlash = Math.max(0, clearFlash - dt * 4);
    }
    requestAnimationFrame(draw);
  }

  // Gestures: horizontal drag = Spray, vertical drag = Pitch, hold a capstan = Tape Stop.
  let drag = null;
  canvas.addEventListener("pointerdown", event => {
    if (event.button !== 0 || event.ctrlKey) return;
    canvas.setPointerCapture(event.pointerId);
    const box = canvas.getBoundingClientRect();
    const x = (event.clientX - box.left) * width / box.width, y = (event.clientY - box.top) * height / box.height;
    if ([capL, capR].some(c => Math.hypot(x - c.x, y - c.y) < c.r)) {
      drag = { capstan: true };
      capstanHeld = true;
      states.tape_stop.setValue(true);
      toast("CAPSTAN BRAKE");
      return;
    }
    drag = { x: event.clientX, y: event.clientY, spray: norm("grain_spray"), pitch: norm("grain_pitch"), w: box.width, h: box.height };
    states.grain_spray.sliderDragStarted();
    states.grain_pitch.sliderDragStarted();
  });
  canvas.addEventListener("pointermove", event => {
    if (!drag || drag.capstan) return;
    const fine = event.shiftKey ? 0.15 : 1;
    states.grain_spray.setNormalisedValue(clamp01(drag.spray + fine * (event.clientX - drag.x) / drag.w));
    states.grain_pitch.setNormalisedValue(clamp01(drag.pitch + fine * (drag.y - event.clientY) / drag.h));
  });
  for (const type of ["pointerup", "pointercancel"])
    canvas.addEventListener(type, () => {
      if (!drag) return;
      if (drag.capstan) { capstanHeld = false; states.tape_stop.setValue(false); }
      else { states.grain_spray.sliderDragEnded(); states.grain_pitch.sliderDragEnded(); }
      drag = null;
    });

  requestAnimationFrame(draw);
}

// JUCE's slider and toggle states tell their listeners only about values the plugin sends,
// and the plugin doesn't send back a change the page made (WebParameterSync: the page
// already shows it). Every control here redraws from its listeners, so a change made on this
// page (a drag, a click, a typed value, a canvas gesture) is announced to them here too.
function announceLocal(state) {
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

export function build(panel, data) {
  const style = document.createElement("style");
  style.textContent = STYLE;
  document.head.append(style);
  for (const el of [document.documentElement, document.body]) {
    el.style.setProperty("--design-w", `${DESIGN_W}px`);
    el.style.setProperty("--design-h", `${DESIGN_H}px`);
  }
  window.dispatchEvent(new Event("resize"));
  panel.classList.add("reel");

  const meta = {};
  for (const p of data.rotaryParameters ?? []) meta[p.id] = p;
  const labels = Object.fromEntries(Object.entries(meta).map(([id, p]) => [id, p.valueLabels ?? []]));
  const defaultOf = id => meta[id]?.defaultNormalised ?? 0;
  const states = {};
  for (const id of Object.keys(meta)) states[id] = announceLocal(getSliderState(id));
  for (const [id] of BUTTONS) states[id] = announceLocal(getToggleState(id));

  // Canvas pane.
  const pane = document.createElement("div");
  pane.className = "reel-canvas-pane";
  const canvas = document.createElement("canvas");
  const hud = document.createElement("div");
  hud.className = "reel-hud";
  const hint = document.createElement("div");
  hint.className = "reel-hint";
  hint.textContent = "Drag X: Spray | Drag Y: Pitch | Hold Capstan: Brake";
  const toastBox = document.createElement("div");
  toastBox.className = "reel-toast";
  pane.append(canvas, hud, hint, toastBox);
  let toastTimer = 0;
  const toast = text => {
    toastBox.textContent = text;
    toastBox.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toastBox.classList.remove("show"), 1400);
  };
  const choice = id => labels[id]?.[Math.round(states[id].getNormalisedValue() * ((labels[id]?.length ?? 2) - 1))] ?? "";
  const pills = () => {
    const items = [
      ["STOCK: " + choice("tape_stock"), ""], ["STEREO: " + choice("stereo_width"), ""],
      ["FREEZE", states.freeze.getValue() ? "freeze" : ""], ["REV", states.reverse.getValue() ? "on" : ""],
      ["LOCK", states.wet_lock.getValue() ? "on" : ""], ["BYPASS", states.bypass.getValue() ? "on" : ""],
    ];
    hud.replaceChildren(Object.assign(document.createElement("span"), { className: "reel-brand", textContent: "REEL" }),
      ...items.map(([text, cls]) => Object.assign(document.createElement("span"), { className: `reel-pill ${cls}`, textContent: text })));
  };
  for (const id of ["tape_stock", "stereo_width", "freeze", "reverse", "wet_lock", "bypass"]) states[id].valueChangedEvent.addListener(pills);
  pills();

  // UC4 dock.
  const dock = document.createElement("aside");
  dock.className = "uc4";
  const encoderRows = [document.createElement("div"), document.createElement("div")];
  encoderRows.forEach(row => { row.className = "uc4-row"; });
  const pushes = [];
  const led = document.createElement("div");
  led.className = "uc4-led";
  led.innerHTML = `<span class="sub">Tape E1-E4</span><span class="display">rEEL</span><span class="sub">Grain E5-E8</span>`;
  const display = led.querySelector(".display");
  const faders = document.createElement("div");
  faders.className = "uc4-faders";
  const buttons = document.createElement("div");
  buttons.className = "uc4-buttons";
  const locked = () => !!states.wet_lock.getValue();
  const rail = document.createElement("div");
  rail.className = "uc4-rail";

  // Built once the default CCs are known, so each control shows the CC the UC4 sends it.
  const fill = ccs => {
    ENCODERS.forEach((entry, i) => {
      const [id] = entry;
      const cell = createEncoder(entry, states[id], defaultOf(id), ccs[id]);
      const pushEntry = PUSHES[i];
      const push = createPush(pushEntry, pushEntry ? states[pushEntry[0]] : null, pushEntry ? labels[pushEntry[0]] : [], pushEntry ? ccs[pushEntry[0]] : "");
      cell.append(push);
      pushes.push(push);
      encoderRows[i < 4 ? 0 : 1].append(cell);
    });
    for (const entry of FADERS) faders.append(createFader(entry, states[entry[0]], defaultOf(entry[0]), ccs[entry[0]]));
    for (const entry of BUTTONS) {
      const b = createButton(entry, states[entry[0]]);
      b.title = ccs[entry[0]] ?? "";
      buttons.append(b);
    }
    const xfade = createCrossfader(states.dry_wet, defaultOf("dry_wet"), ccs.dry_wet, locked);
    states.wet_lock.valueChangedEvent.addListener(() => xfade.refresh());
    const railName = document.createElement("span");
    railName.className = "rail-name";
    railName.textContent = "UC4 DOCK";
    rail.append(createButton(BUTTONS[6], states.focus_view), railName);
    dock.append(encoderRows[0], led, encoderRows[1], faders, buttons, xfade, rail);
  };
  panel.append(pane, dock);

  const readState = getNativeFunction("midiState");
  Promise.resolve(readState()).then(s => fill(s?.defaults ?? {}), () => fill({}));

  // Focus View folds the dock into the rail.
  const focus = () => {
    panel.classList.toggle("focus", !!states.focus_view.getValue());
    window.dispatchEvent(new Event("resize"));
  };
  states.focus_view.valueChangedEvent.addListener(focus);
  focus();

  // Every change shows on the 4-character display and, in Focus View, as a toast.
  const names = Object.fromEntries([
    ...ENCODERS.map(([id, tag, label]) => [id, `${tag} ${label}`]),
    ...PUSHES.filter(Boolean).map(([id, tag, label]) => [id, `${tag} ${label}`]),
    ...FADERS.map(([id, tag, label]) => [id, `${tag} ${label}`]), ["dry_wet", "F9 DRY/WET"],
    ...BUTTONS.map(([id, tag, label]) => [id, `${tag} ${label}`]),
  ]);
  let displayTimer = 0;
  const announce = id => {
    const state = states[id];
    const text = meta[id] ? formatValue(state, labels[id]) : state.getValue() ? "ON" : "OFF";
    display.textContent = text.replace(/[^0-9A-Za-z.+-]/g, "").slice(0, 4) || "rEEL";
    clearTimeout(displayTimer);
    displayTimer = setTimeout(() => { display.textContent = "rEEL"; }, 1200);
    if (states.focus_view.getValue()) toast(`${names[id] ?? id}: ${text}`);
  };
  for (const id of Object.keys(states)) states[id].valueChangedEvent.addListener(() => announce(id));

  createMachine(pane, canvas, states, labels, toast);
}
