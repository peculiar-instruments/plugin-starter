import { getSliderState, getToggleState } from "./index.js";
import { createRotaryControl } from "./rotary.js";

// REEL's panel: a parameter-driven tape-machine canvas on the left (70 %) and a Faderfox UC4
// dock on the right (30 %), laid out like the hardware: encoders E1-E4 (tape) and E5-E8
// (grains) with their pushes, the 4-character display, faders F1-F8, buttons B1-B8 and the
// crossfader F9. Every control carries data-param for MIDI learn (midi.js).
//
// The canvas: drag across it for Spray, up and down for Pitch; hold a reel for Tape Stop.
// Focus View (B7) folds the dock into a rail and shows each change as a toast.

const DESIGN_W = 720;
const DESIGN_H = 560;

const ENCODERS = [
  ["delay_time", "E1", "TIME"], ["tape_speed", "E2", "SPEED"], ["wow_flutter", "E3", "WOW/FL"], ["diffuse", "E4", "DIFFUSE"],
  ["grain_pitch", "E5", "PITCH"], ["grain_size", "E6", "SIZE"], ["grain_density", "E7", "DENSITY"], ["grain_spray", "E8", "SPRAY"],
];
// Encoder pushes; P1 is unused in v1.
const PUSHES = [null, ["speed_snap", "SNAP"], ["tape_stock", "STOCK"], ["stereo_width", "STEREO"],
  ["pitch_quantize", "QUANT"], ["grain_window", "WINDOW"], ["grain_trigger", "TRIG"], ["grain_rev_prob", "REV P"]];
const FADERS = [
  ["feedback", "FDBK"], ["grain_mix", "G MIX"], ["tape_drive", "DRIVE"], ["low_cut", "LO CUT"],
  ["high_cut", "HI CUT"], ["age_dust", "AGE"], ["ducking", "DUCK"], ["output_gain", "OUT"],
];
// [id, label, momentary]
const BUTTONS = [
  ["freeze", "FREEZE", false], ["tape_stop", "STOP", true], ["reverse", "REV", false], ["splice", "SPLICE", true],
  ["clear_buffer", "CLEAR", true], ["wet_lock", "LOCK", false], ["focus_view", "FOCUS", false], ["bypass", "BYPASS", false],
];

const STYLE = `
:root { --design-w: ${DESIGN_W}px; --design-h: ${DESIGN_H}px; }
html, body { background: #0d0f10; }
.stage { padding: 0; display: block; }
#product { display: none; }
#controls.reel { display: grid; grid-template-columns: 1fr 216px; height: 100%; gap: 0; align-items: stretch; justify-content: stretch; }
#controls.reel.focus { grid-template-columns: 1fr 36px; }
.reel-canvas-wrap { position: relative; overflow: hidden; background: radial-gradient(120% 90% at 50% 40%, #23201b, #0e0d0b); }
.reel-canvas-wrap canvas { position: absolute; inset: 0; width: 100%; height: 100%; touch-action: none; cursor: crosshair; }
.reel-legend { position: absolute; left: 14px; bottom: 10px; font: 600 10px/1.4 var(--sans); letter-spacing: .14em; color: rgba(239,228,196,.45); pointer-events: none; }
.reel-title { position: absolute; left: 14px; top: 10px; font: 700 18px/1 var(--sans); letter-spacing: .5em; color: #c9a352; pointer-events: none; }
.reel-toast { position: absolute; right: 12px; top: 10px; padding: 4px 8px; border-radius: 3px; background: rgba(11,21,16,.85);
  box-shadow: 0 0 0 1px rgba(201,163,82,.55); color: var(--trace); font: 600 12px/18px var(--sans); opacity: 0; transition: opacity .15s; pointer-events: none; }
.reel-toast.show { opacity: 1; }

.uc4 { position: relative; box-sizing: border-box; padding: 8px 8px 10px; display: grid; grid-template-rows: auto auto auto auto auto 1fr auto auto; gap: 5px;
  background: linear-gradient(180deg, #2a2d31, #1b1d20); border-left: 1px solid #000; box-shadow: inset 1px 0 0 rgba(255,255,255,.06); }
.focus .uc4 > :not(.uc4-rail) { display: none; }
.uc4-rail { display: none; }
.focus .uc4 { padding: 6px 4px; grid-template-rows: 1fr; }
.focus .uc4-rail { display: flex; flex-direction: column; align-items: center; gap: 6px; }
.uc4-rail .rail-name { writing-mode: vertical-rl; transform: rotate(180deg); font: 700 11px/1 var(--sans); letter-spacing: .4em; color: #c9a352; }

.uc4-row { display: grid; grid-template-columns: repeat(4, 1fr); justify-items: center; }
.uc4 .control { gap: 0; }
.uc4 .dial { width: 34px; height: 34px; margin: 4px 2px 2px; }
.uc4 .dial::after { inset: -5px; }
.uc4 .control > label { font: 700 8px/11px var(--sans); letter-spacing: .08em; }
.uc4 .rotary-value, .uc4 .rotary-entry { min-width: 46px; height: 13px; font: 600 9px/13px var(--sans); padding: 0 3px; }

.uc4-push { margin-top: 2px; width: 44px; height: 14px; border-radius: 7px; border: 1px solid #000; background: #3a3e43; color: #c8ccd0;
  font: 700 7px/12px var(--sans); letter-spacing: .04em; cursor: pointer; padding: 0; white-space: nowrap; overflow: hidden; }
.uc4-push[disabled] { opacity: .25; cursor: default; }
.uc4-push:active { background: #555a60; }
.uc4-push-wrap { position: relative; display: grid; justify-items: center; }
.uc4-push-wrap label { display: none; }

.uc4-display { justify-self: center; padding: 3px 10px; border-radius: 3px; background: #120403; box-shadow: inset 0 0 0 1px #000, 0 1px 0 rgba(255,255,255,.06);
  font: 700 20px/1 "DSEG7 Classic", ui-monospace, monospace; letter-spacing: .18em; color: #ff3b26; text-shadow: 0 0 6px rgba(255,59,38,.6); min-width: 76px; text-align: center; }

.uc4-faders { display: grid; grid-template-columns: repeat(8, 1fr); justify-items: center; align-items: stretch; min-height: 0; }
.uc4-fader { position: relative; display: grid; grid-template-rows: 1fr auto; justify-items: center; height: 100%; min-height: 0; }
.uc4-fader .track { position: relative; width: 6px; border-radius: 3px; background: #050505; box-shadow: inset 0 0 0 1px #000; cursor: ns-resize; touch-action: none; height: 100%; }
.uc4-fader .cap { position: absolute; left: 50%; width: 20px; height: 12px; margin-left: -10px; margin-top: -6px; border-radius: 2px;
  background: linear-gradient(180deg, #4a4e53, #24272a); box-shadow: 0 1px 2px #000; pointer-events: none; }
.uc4-fader .cap::after { content: ""; position: absolute; left: 2px; right: 2px; top: 5px; height: 2px; background: #e8e8e8; }
.uc4-fader label { font: 700 7px/10px var(--sans); color: var(--cream-dim); letter-spacing: .02em; white-space: nowrap; }
.uc4-fader .readout { position: absolute; top: -2px; left: 50%; transform: translateX(-50%); white-space: nowrap; z-index: 2; padding: 0 3px; border-radius: 2px;
  background: var(--glass); color: var(--trace); font: 600 8px/12px var(--sans); opacity: 0; pointer-events: none; }
.uc4-fader:hover .readout, .uc4-fader[data-live="true"] .readout { opacity: 1; }

.uc4-buttons { display: grid; grid-template-columns: repeat(8, 1fr); justify-items: center; }
.uc4-button { position: relative; display: grid; justify-items: center; gap: 2px; }
.uc4-button .led { width: 6px; height: 6px; border-radius: 50%; background: #0f2a10; box-shadow: inset 0 0 0 1px #000; }
.uc4-button[data-on="true"] .led { background: #4dff58; box-shadow: 0 0 6px #4dff58; }
.uc4-button button { width: 20px; height: 20px; border-radius: 50%; border: 1px solid #000; background: radial-gradient(circle at 40% 35%, #4b4f55, #1e2023); cursor: pointer; padding: 0; }
.uc4-button button:active { background: #5a5f66; }
.uc4-button label { font: 700 6px/8px var(--sans); color: var(--cream-dim); letter-spacing: .02em; }

.uc4-xfade { display: grid; justify-items: center; gap: 2px; }
.uc4-xfade .track { position: relative; width: 150px; height: 6px; border-radius: 3px; background: #050505; box-shadow: inset 0 0 0 1px #000; cursor: ew-resize; touch-action: none; }
.uc4-xfade .cap { position: absolute; top: 50%; width: 12px; height: 20px; margin-top: -10px; margin-left: -6px; border-radius: 2px;
  background: linear-gradient(90deg, #4a4e53, #24272a); box-shadow: 0 1px 2px #000; pointer-events: none; }
.uc4-xfade .cap::after { content: ""; position: absolute; top: 2px; bottom: 2px; left: 5px; width: 2px; background: #e8e8e8; }
.uc4-xfade[data-locked="true"] .track { cursor: not-allowed; opacity: .55; }
.uc4-xfade label { font: 700 7px/10px var(--sans); color: var(--cream-dim); letter-spacing: .08em; }
`;

const clamp01 = v => Math.max(0, Math.min(1, v));

function readout(state, labels) {
  const n = state.getNormalisedValue();
  if (labels && labels.length > 1) return labels[Math.round(n * (labels.length - 1))];
  const v = state.getScaledValue();
  const unit = state.properties.label ?? "";
  const digits = Math.abs(v) >= 100 ? 0 : 1;
  return `${v.toFixed(digits)} ${unit}`.trim();
}

function setNormalised(state, value) {
  state.sliderDragStarted();
  state.setNormalisedValue(clamp01(value));
  state.sliderDragEnded();
}

// A vertical (or horizontal) fader bound to a float parameter: drag, Shift for fine,
// double-click resets to the default.
function createFader(id, short, defaultNormalised, horizontal, locked = () => false) {
  const state = getSliderState(id);
  const root = document.createElement("div");
  root.className = horizontal ? "uc4-xfade" : "uc4-fader";
  root.dataset.param = id;
  const track = document.createElement("div");
  track.className = "track";
  const cap = document.createElement("div");
  cap.className = "cap";
  const value = document.createElement("span");
  value.className = "readout";
  const name = document.createElement("label");
  name.textContent = short;
  track.append(cap);
  root.append(track, name);
  if (!horizontal) root.append(value);

  const render = () => {
    const n = state.getNormalisedValue();
    if (horizontal) cap.style.left = `${n * 100}%`;
    else cap.style.top = `${(1 - n) * 100}%`;
    value.textContent = readout(state);
    root.dataset.locked = locked() ? "true" : "false";
  };

  let drag = null;
  track.addEventListener("pointerdown", event => {
    if (event.button !== 0 || event.ctrlKey || locked()) return;
    track.setPointerCapture(event.pointerId);
    drag = { start: horizontal ? event.clientX : event.clientY, from: state.getNormalisedValue() };
    state.sliderDragStarted();
  });
  track.addEventListener("pointermove", event => {
    if (!drag) return;
    const box = track.getBoundingClientRect();
    const span = horizontal ? box.width : box.height;
    const delta = (horizontal ? event.clientX - drag.start : drag.start - event.clientY) / span;
    state.setNormalisedValue(clamp01(drag.from + delta / (event.shiftKey ? 10 : 1)));
  });
  for (const type of ["pointerup", "pointercancel"])
    track.addEventListener(type, () => {
      if (!drag) return;
      drag = null;
      state.sliderDragEnded();
    });
  track.addEventListener("dblclick", () => { if (!locked()) setNormalised(state, defaultNormalised); });

  state.valueChangedEvent.addListener(render);
  state.propertiesChangedEvent.addListener(render);
  root.refresh = render;
  render();
  return root;
}

// An encoder push: steps its choice on each click, like the UC4 push.
function createPush(entry, labels) {
  const wrap = document.createElement("div");
  wrap.className = "uc4-push-wrap";
  const button = document.createElement("button");
  button.type = "button";
  button.className = "uc4-push";
  if (!entry) {
    button.disabled = true;
    button.textContent = "P1";
    wrap.append(button);
    return wrap;
  }
  const [id, short] = entry;
  const state = getSliderState(id);
  const name = document.createElement("label");
  name.textContent = short;
  wrap.dataset.param = id;
  const count = Math.max(2, labels.length);
  const render = () => {
    const index = Math.round(state.getNormalisedValue() * (count - 1));
    button.textContent = `${short} ${labels[index] ?? ""}`;
  };
  button.addEventListener("click", event => {
    if (event.ctrlKey) return;
    const index = Math.round(state.getNormalisedValue() * (count - 1));
    setNormalised(state, ((index + 1) % count) / (count - 1));
  });
  state.valueChangedEvent.addListener(render);
  wrap.append(name, button);
  render();
  return wrap;
}

// A UC4 green button with its LED: latched ones flip on click, momentary ones are on while held.
function createButton([id, short, momentary]) {
  const state = getToggleState(id);
  const root = document.createElement("div");
  root.className = "uc4-button";
  root.dataset.param = id;
  const led = document.createElement("span");
  led.className = "led";
  const button = document.createElement("button");
  button.type = "button";
  button.setAttribute("aria-label", short);
  const name = document.createElement("label");
  name.textContent = short;
  root.append(led, button, name);

  const render = () => { root.dataset.on = state.getValue() ? "true" : "false"; };
  if (momentary) {
    button.addEventListener("pointerdown", event => {
      if (event.button !== 0 || event.ctrlKey) return;
      button.setPointerCapture(event.pointerId);
      state.setValue(true);
      render();
    });
    for (const type of ["pointerup", "pointercancel"])
      button.addEventListener(type, () => { if (state.getValue()) { state.setValue(false); render(); } });
  } else {
    button.addEventListener("click", event => {
      if (event.ctrlKey) return;
      state.setValue(!state.getValue());
      render();
    });
  }
  state.valueChangedEvent.addListener(render);
  render();
  return root;
}

// The machine: two reels turning at Speed x Snap (backwards on Reverse, still on Freeze,
// winding down on Tape Stop), the tape ribbon through the heads, and the grain cloud.
function createMachine(wrap, states, labels, toast) {
  const canvas = document.createElement("canvas");
  wrap.append(canvas);
  const ctx = canvas.getContext("2d");
  const value = id => states[id]?.getScaledValue?.() ?? 0;
  const index = id => Math.round((states[id]?.getNormalisedValue?.() ?? 0) * ((labels[id]?.length ?? 2) - 1));
  const on = id => !!states[id]?.getValue?.();

  let angle = 0, motion = 1, last = performance.now();
  const particles = [];
  let seed = 1;
  const random = () => ((seed = (seed * 1664525 + 1013904223) >>> 0) / 4294967296);

  const reels = () => {
    const w = canvas.width, h = canvas.height;
    const r = Math.min(w * 0.17, h * 0.2);
    return [{ x: w * 0.27, y: h * 0.42, r }, { x: w * 0.73, y: h * 0.42, r }];
  };

  function drawReel({ x, y, r }, turn, hub) {
    ctx.save();
    ctx.translate(x, y);
    ctx.fillStyle = "#3b2415";
    ctx.beginPath(); ctx.arc(0, 0, r * hub, 0, Math.PI * 2); ctx.fill();
    ctx.rotate(turn);
    ctx.strokeStyle = "#b9bcc0"; ctx.lineWidth = r * 0.05;
    ctx.beginPath(); ctx.arc(0, 0, r, 0, Math.PI * 2); ctx.stroke();
    for (let k = 0; k < 3; ++k) {
      ctx.rotate((Math.PI * 2) / 3);
      ctx.fillStyle = "#1a1c1e";
      ctx.beginPath(); ctx.ellipse(0, -r * 0.55, r * 0.16, r * 0.26, 0, 0, Math.PI * 2); ctx.fill();
    }
    ctx.fillStyle = "#d9dcdf";
    ctx.beginPath(); ctx.arc(0, 0, r * 0.12, 0, Math.PI * 2); ctx.fill();
    ctx.restore();
  }

  function frame(now) {
    const dt = Math.min(0.05, (now - last) / 1000);
    last = now;
    const w = canvas.width, h = canvas.height;
    ctx.clearRect(0, 0, w, h);

    const snaps = [1, 0.5, 2];
    const target = on("bypass") || on("freeze") ? 0 : on("tape_stop") ? 0 : value("tape_speed") * snaps[index("speed_snap")];
    motion += (target - motion) * Math.min(1, dt * (on("tape_stop") ? 3 : 6));
    angle += motion * dt * 2.4 * (on("reverse") ? -1 : 1);

    const [a, b] = reels();
    const fb = value("feedback") / 110;
    drawReel(a, angle, 0.55 + 0.35 * fb);
    drawReel(b, angle * 1.1, 0.9 - 0.35 * fb);

    // Tape ribbon past the heads.
    const headY = h * 0.78;
    const stock = index("tape_stock");
    ctx.strokeStyle = ["#6b3a1d", "#7a4b22", "#55402e"][stock] ?? "#6b3a1d";
    ctx.lineWidth = 4;
    ctx.beginPath();
    ctx.moveTo(a.x - a.r * 0.7, a.y + a.r * 0.7);
    ctx.lineTo(w * 0.22, headY);
    ctx.lineTo(w * 0.78, headY);
    ctx.lineTo(b.x + b.r * 0.7, b.y + b.r * 0.7);
    ctx.stroke();
    // Heads: erase, record, play; the play head moves with Time.
    const time = Math.log(value("delay_time") / 20) / Math.log(200);
    const heads = [w * 0.34, w * 0.42, w * (0.48 + 0.24 * clamp01(time))];
    heads.forEach((x, k) => {
      ctx.fillStyle = k === 2 ? "#c9a352" : "#8c9196";
      ctx.fillRect(x - 9, headY + 2, 18, 16);
    });

    // Wow / flutter wobble on the ribbon, Age as dust.
    const wow = value("wow_flutter") / 100, age = value("age_dust") / 100;
    if (wow > 0) {
      ctx.strokeStyle = `rgba(239,228,196,${0.15 * wow})`;
      ctx.lineWidth = 1;
      ctx.beginPath();
      for (let x = w * 0.22; x <= w * 0.78; x += 4)
        ctx.lineTo(x, headY - 6 + Math.sin(x * 0.05 + now * 0.004) * 3 * wow);
      ctx.stroke();
    }
    for (let k = 0; k < age * 60; ++k) {
      ctx.fillStyle = "rgba(239,228,196,.25)";
      ctx.fillRect(random() * w, random() * h, 1.2, 1.2);
    }

    // Grain cloud: spawn at Density (or a pulse in Transient-Spawn), spread by Spray, height by Pitch.
    const cloudX = w * 0.5, cloudY = h * 0.15 + (1 - (value("grain_pitch") + 24) / 48) * h * 0.25;
    const spray = value("grain_spray") / 500, size = value("grain_size") / 800;
    const mix = value("grain_mix") / 100;
    const rate = index("grain_trigger") === 0 ? value("grain_density") : 0;
    let budget = rate * dt * (on("freeze") ? 0.5 : 1);
    while (budget > 0 && particles.length < 160) {
      if (random() < budget) {
        const reversed = random() < index("grain_rev_prob") * 0.5;
        particles.push({ x: cloudX + (random() - 0.5) * w * (0.08 + 0.6 * spray), y: cloudY + (random() - 0.5) * 30,
          life: 0, span: 0.15 + size * 1.6, dir: reversed ? -1 : 1 });
      }
      budget -= 1;
    }
    for (let k = particles.length - 1; k >= 0; --k) {
      const p = particles[k];
      p.life += dt;
      p.x += p.dir * 30 * dt;
      const t = p.life / p.span;
      if (t >= 1) { particles.splice(k, 1); continue; }
      const alpha = Math.sin(Math.PI * t) * (0.25 + 0.75 * mix);
      ctx.fillStyle = p.dir < 0 ? `rgba(159,216,255,${alpha})` : `rgba(255,207,122,${alpha})`;
      ctx.beginPath(); ctx.arc(p.x, p.y, 2 + 6 * size, 0, Math.PI * 2); ctx.fill();
    }

    if (on("freeze")) {
      ctx.fillStyle = "rgba(159,216,255,.08)";
      ctx.fillRect(0, 0, w, h);
    }
    requestAnimationFrame(frame);
  }

  const resize = () => {
    const box = wrap.getBoundingClientRect();
    const scale = window.devicePixelRatio || 1;
    canvas.width = Math.max(1, Math.round(wrap.clientWidth * scale));
    canvas.height = Math.max(1, Math.round(wrap.clientHeight * scale));
    return box;
  };
  new ResizeObserver(resize).observe(wrap);
  resize();

  // Gestures: horizontal drag = Spray, vertical drag = Pitch, hold a reel = Tape Stop.
  let drag = null;
  canvas.addEventListener("pointerdown", event => {
    if (event.button !== 0 || event.ctrlKey) return;
    canvas.setPointerCapture(event.pointerId);
    const box = canvas.getBoundingClientRect();
    const sx = canvas.width / box.width, sy = canvas.height / box.height;
    const x = (event.clientX - box.left) * sx, y = (event.clientY - box.top) * sy;
    if (reels().some(r => Math.hypot(x - r.x, y - r.y) < r.r)) {
      drag = { reel: true };
      states.tape_stop.setValue(true);
      toast("TAPE STOP");
      return;
    }
    drag = { x: event.clientX, y: event.clientY, spray: states.grain_spray.getNormalisedValue(), pitch: states.grain_pitch.getNormalisedValue() };
    states.grain_spray.sliderDragStarted();
    states.grain_pitch.sliderDragStarted();
  });
  canvas.addEventListener("pointermove", event => {
    if (!drag || drag.reel) return;
    const box = canvas.getBoundingClientRect();
    const fine = event.shiftKey ? 0.1 : 1;
    states.grain_spray.setNormalisedValue(clamp01(drag.spray + fine * (event.clientX - drag.x) / box.width));
    states.grain_pitch.setNormalisedValue(clamp01(drag.pitch + fine * (drag.y - event.clientY) / box.height));
  });
  for (const type of ["pointerup", "pointercancel"])
    canvas.addEventListener(type, () => {
      if (!drag) return;
      if (drag.reel) states.tape_stop.setValue(false);
      else {
        states.grain_spray.sliderDragEnded();
        states.grain_pitch.sliderDragEnded();
      }
      drag = null;
    });

  requestAnimationFrame(frame);
}

export function build(panel, data) {
  const style = document.createElement("style");
  style.textContent = STYLE;
  document.head.append(style);
  document.documentElement.style.setProperty("--design-w", `${DESIGN_W}px`);
  document.documentElement.style.setProperty("--design-h", `${DESIGN_H}px`);
  document.body.style.setProperty("--design-w", `${DESIGN_W}px`);
  document.body.style.setProperty("--design-h", `${DESIGN_H}px`);
  panel.classList.add("reel");

  const meta = {};
  for (const p of data.rotaryParameters ?? []) meta[p.id] = p;
  const labels = Object.fromEntries(Object.entries(meta).map(([id, p]) => [id, p.valueLabels ?? []]));
  const states = {};
  for (const id of Object.keys(meta)) states[id] = getSliderState(id);
  for (const [id] of BUTTONS) states[id] = getToggleState(id);

  // Canvas.
  const wrap = document.createElement("div");
  wrap.className = "reel-canvas-wrap";
  const title = document.createElement("div");
  title.className = "reel-title";
  title.textContent = "REEL";
  const legend = document.createElement("div");
  legend.className = "reel-legend";
  legend.textContent = "DRAG ↔ SPRAY  ·  DRAG ↕ PITCH  ·  HOLD A REEL: TAPE STOP";
  const toastBox = document.createElement("div");
  toastBox.className = "reel-toast";
  wrap.append(title, legend, toastBox);
  let toastTimer = 0;
  const toast = text => {
    toastBox.textContent = text;
    toastBox.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toastBox.classList.remove("show"), 1500);
  };

  // Dock.
  const dock = document.createElement("div");
  dock.className = "uc4";
  const encoderRow = (from) => {
    const row = document.createElement("div");
    row.className = "uc4-row";
    for (const [id, , short] of ENCODERS.slice(from, from + 4)) {
      const p = meta[id];
      const control = createRotaryControl(id, states[id], p?.defaultNormalised ?? 0, p?.valueLabels ?? []);
      control.dataset.param = id;
      const label = control.querySelector("label");
      const shorten = () => { label.textContent = short; };
      states[id].propertiesChangedEvent.addListener(shorten);
      states[id].valueChangedEvent.addListener(shorten);
      shorten();
      row.append(control);
    }
    return row;
  };
  const pushRow = (from) => {
    const row = document.createElement("div");
    row.className = "uc4-row";
    for (const entry of PUSHES.slice(from, from + 4)) row.append(createPush(entry, entry ? labels[entry[0]] : []));
    return row;
  };
  const display = document.createElement("div");
  display.className = "uc4-display";
  display.textContent = "rEEL";

  const faders = document.createElement("div");
  faders.className = "uc4-faders";
  for (const [id, short] of FADERS) faders.append(createFader(id, short, meta[id]?.defaultNormalised ?? 0, false));

  const buttons = document.createElement("div");
  buttons.className = "uc4-buttons";
  for (const entry of BUTTONS) buttons.append(createButton(entry));

  const locked = () => !!states.wet_lock.getValue();
  const xfade = createFader("dry_wet", "DRY / WET", meta.dry_wet?.defaultNormalised ?? 0.5, true, locked);
  states.wet_lock.valueChangedEvent.addListener(() => xfade.refresh());

  const rail = document.createElement("div");
  rail.className = "uc4-rail";
  const railName = document.createElement("span");
  railName.className = "rail-name";
  railName.textContent = "rEEL UC4";
  const railButton = createButton(BUTTONS[6]);
  rail.append(railButton, railName);

  dock.append(encoderRow(0), pushRow(0), display, encoderRow(4), pushRow(4), faders, buttons, xfade, rail);

  panel.append(wrap, dock);

  // Focus View folds the dock into the rail.
  const focus = () => panel.classList.toggle("focus", !!states.focus_view.getValue());
  states.focus_view.valueChangedEvent.addListener(focus);
  focus();

  // Every change shows on the display and, in Focus View, as a toast.
  const names = Object.fromEntries([...ENCODERS.map(([id, , s]) => [id, s]), ...PUSHES.filter(Boolean),
    ...FADERS, ["dry_wet", "DRY/WET"], ...BUTTONS.map(([id, s]) => [id, s])]);
  let displayTimer = 0;
  const announce = id => {
    const state = states[id];
    const text = state.getValue && !state.getScaledValue ? (state.getValue() ? "ON" : "OFF") : readout(state, labels[id]);
    display.textContent = text.replace(/\s.*$/, "").slice(0, 4);
    clearTimeout(displayTimer);
    displayTimer = setTimeout(() => { display.textContent = "rEEL"; }, 1200);
    if (states.focus_view.getValue()) toast(`${names[id] ?? id}  ${text}`);
  };
  for (const id of Object.keys(states)) states[id].valueChangedEvent.addListener(() => announce(id));

  createMachine(wrap, states, labels, toast);
}
