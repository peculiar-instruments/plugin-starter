## 0. Boundary Check

* **Plugin type:** Stereo audio effect (`FITS`).
* **Channel layout:** Stereo in, stereo out (`FITS`).
* **Host tempo / transport:** Not needed; `P1 SYNC` is cut for v1 (`FITS`).
* **Sidechain:** Not needed; `F7 DUCKING` is keyed internally from the dry stereo input (`FITS`).
* **Engine-to-UI data:** Not needed; canvas animation is purely parameter-driven in v1 (`FITS`).
* **Per-channel MIDI filtering:** Not available: the starter listens on all 16 channels (`midi-map.json` `channel` must be `all`). The UC4 sends on channel 16, so it works there.

## 1. Identity

* **Product name:** REEL
* **4-character plugin code:** `Reel`
* **Bundle ID:** `com.peculiarinstruments.reel`
* **Capsule folder name:** `reel`

## 2. Purpose

REEL is a stereo granular tape delay combining a variable-speed magnetic tape loop with a series granular cloud engine reading from the same delay buffer. It features selectable tape stocks, feedback filtering, degradation, all-pass diffusion, mid/side stereo width, and internal input-keyed ducking, mapped to a single Faderfox UC4 group.

**Not in v1:** Host tempo sync (`P1 SYNC`), audio-reactive metering or waveform telemetry from engine to UI, external sidechain input.

## 3. Parameters Table

| id | Display Name | Type | Range | Default | Unit | Curve | Smoothing | Reaction | Tuning | Mockup Element |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `delay_time` | Time | continuous | 20 to 4000 | 340 | ms | log | 20 ms | - | false | `E1 TIME` |
| `tape_speed` | Speed | continuous | 0.25 to 2.0 | 1.0 | x | linear | 20 ms | - | false | `E2 SPEED` |
| `wow_flutter` | Wow / Flutter | continuous | 0 to 100 | 15 | % | linear | 20 ms | - | false | `E3 WOW / FLUT` |
| `diffuse` | Diffuse | continuous | 0 to 100 | 0 | % | linear | 20 ms | - | false | `E4 DIFFUSE` |
| `grain_pitch` | Pitch | continuous | -24 to +24 | 0 | st | linear | 20 ms | - | false | `E5 PITCH` |
| `grain_size` | Grain Size | continuous | 10 to 800 | 120 | ms | log | 20 ms | - | false | `E6 GRAIN SIZE` |
| `grain_density` | Density | continuous | 1 to 50 | 10 | grains/s | log | 20 ms | - | false | `E7 DENSITY` |
| `grain_spray` | Spray | continuous | 0 to 500 | 50 | ms | linear | 20 ms | - | false | `E8 SPRAY` |
| `speed_snap` | Speed Snap | choice | 1.0x / 0.5x / 2.0x | 1.0x | - | - | - | step | false | `P2 SNAP` |
| `tape_stock` | Tape Stock | choice | Studio / 70s Oxide / Lo-Fi | Studio | - | - | - | step | false | `P3 STOCK` |
| `stereo_width` | Stereo Width | choice | 0% / 100% / 200% | 100% | % | - | 20 ms | step | false | `P4 STEREO` |
| `pitch_quantize` | Pitch Quantize | choice | Free / Octave / Fifths / Chromatic | Free | - | - | - | step | false | `P5 QUANTIZE` |
| `grain_window` | Grain Window | choice | Hann / Gauss / Pluck / Rect | Hann | - | - | - | step | true | `P6 WINDOW` |
| `grain_trigger` | Grain Trigger | choice | Continuous / Transient-Spawn | Continuous | - | - | - | step | false | `P7 TRIGGER` |
| `grain_rev_prob` | Reverse Prob | choice | 0% / 50% / 100% | 0% | % | - | - | step | false | `P8 REV PROB` |
| `feedback` | Feedback | continuous | 0 to 110 | 45 | % | linear | 20 ms | - | false | `F1 FEEDBACK` |
| `grain_mix` | Grain Mix | continuous | 0 to 100 | 50 | % | linear | 20 ms | - | false | `F2 GRAIN MIX` |
| `tape_drive` | Tape Drive | continuous | 0 to 24 | 6 | dB | linear | 20 ms | - | false | `F3 TAPE DRIVE` |
| `low_cut` | Low Cut | continuous | 20 to 1000 | 80 | Hz | log | 50 ms | - | false | `F4 LOW CUT` |
| `high_cut` | High Cut | continuous | 1000 to 20000 | 12000 | Hz | log | 50 ms | - | false | `F5 HIGH CUT` |
| `age_dust` | Age / Dust | continuous | 0 to 100 | 20 | % | linear | 20 ms | - | false | `F6 AGE / DUST` |
| `ducking` | Ducking | continuous | 0 to 24 | 0 | dB | linear | 20 ms | - | false | `F7 DUCKING` |
| `output_gain` | Output | continuous | -24 to +12 | 0 | dB | linear | 20 ms | - | false | `F8 OUTPUT` |
| `dry_wet` | Dry / Wet | continuous | 0 to 100 | 50 | % | linear | 20 ms | - | false | `F9 DRY / WET` |
| `freeze` | Freeze | toggle | Off / On | Off | - | - | - | latched | false | `B1 FREEZE` |
| `tape_stop` | Tape Stop | toggle | Off / On | Off | - | - | - | momentary | false | `B2 TAPE STOP` |
| `reverse` | Reverse | toggle | Off / On | Off | - | - | - | latched | false | `B3 REVERSE` |
| `splice` | Splice | trigger | - | - | - | - | - | trigger | false | `B4 SPLICE` |
| `clear_buffer` | Clear | trigger | - | - | - | - | - | trigger | false | `B5 CLEAR` |
| `wet_lock` | Wet Lock | toggle | Off / On | Off | - | - | - | latched | false | `B6 WET LOCK` |
| `focus_view` | Focus View | toggle | Off / On | Off | - | - | - | latched | false | `B7 FOCUS VIEW` |
| `bypass` | Bypass | toggle | Off / On | Off | - | - | - | latched | false | `B8 BYPASS` (host bypass) |

## 4. MIDI Map Table

Channel 16. CCs match the UC4's setup 17 as it is programmed for Time Looper: encoder group 1 (Shift + encoder 1) for E1-E8 and P1-P8, fader/button group 3 (Shift + green 3) for F1-F9 and B1-B8. Time Looper uses the same CCs, so don't run both on one MIDI input.

| id | CC | Behaviour | UC4 Group & Control |
| --- | --- | --- | --- |
| `delay_time` | 14 | Continuous | Group 1, `E1` |
| `tape_speed` | 17 | Continuous | Group 1, `E2` |
| `wow_flutter` | 86 | Continuous | Group 1, `E3` |
| `diffuse` | 18 | Continuous | Group 1, `E4` |
| `grain_pitch` | 16 | Continuous | Group 1, `E5` |
| `grain_size` | 19 | Continuous | Group 1, `E6` |
| `grain_density` | 26 | Continuous | Group 1, `E7` |
| `grain_spray` | 15 | Continuous | Group 1, `E8` |
| `speed_snap` | 22 | Choice step on 127 (multiplies Speed) | Group 1, `P2` |
| `tape_stock` | 35 | Choice step on 127 | Group 1, `P3` (off in setup 17) |
| `stereo_width` | 78 | Choice step on 127 | Group 1, `P4` |
| `pitch_quantize` | 23 | Choice step on 127 | Group 1, `P5` |
| `grain_window` | 62 | Choice step on 127 | Group 1, `P6` (off in setup 17) |
| `grain_trigger` | 38 | Choice step on 127 | Group 1, `P7` (off in setup 17) |
| `grain_rev_prob` | 39 | Choice step on 127 | Group 1, `P8` (off in setup 17) |
| `feedback` | 112 | Continuous | Group 3, `F1` |
| `grain_mix` | 113 | Continuous | Group 3, `F2` |
| `tape_drive` | 114 | Continuous | Group 3, `F3` |
| `low_cut` | 115 | Continuous | Group 3, `F4` |
| `high_cut` | 116 | Continuous | Group 3, `F5` |
| `age_dust` | 90 | Continuous | Group 3, `F6` |
| `ducking` | 89 | Continuous | Group 3, `F7` |
| `output_gain` | 88 | Continuous | Group 3, `F8` |
| `dry_wet` | 28 | Continuous | Group 3, `F9` (crossfader) |
| `freeze` | 103 | Latched toggle on 127 | Group 3, `B1` |
| `tape_stop` | 105 | Momentary (127 on, 0 off) | Group 3, `B2` |
| `reverse` | 102 | Latched toggle on 127 | Group 3, `B3` |
| `splice` | 106 | Trigger on 127 | Group 3, `B4` |
| `clear_buffer` | 77 | Trigger on 127 | Group 3, `B5` |
| `wet_lock` | 75 | Latched toggle on 127 | Group 3, `B6` |
| `focus_view` | 33 | Latched toggle on 127 | Group 3, `B7` |
| `bypass` | 117 | Latched toggle on 127 | Group 3, `B8` |

**CCs:** as the prototype had them, from setup 17. Unused: `P1` (cut, the UC4 sends CC 21). `P3`, `P6`, `P7` and `P8` need those pushes turned on in setup 17 (CC 35, 62, 38, 39) before the UC4 reaches them; until then they are click-only.

## 5. DSP

**Signal Flow (Stereo):**

1. Input Split (Dry tap for Ducking, Transient Detector, and Dry/Wet)
2. Tape Drive & Stock Character
3. Tape Delay Loop (`delay_time`, `tape_speed`, `reverse`, `tape_stop`, `wow_flutter`, `freeze`, `splice`, `clear_buffer`) -> Low Cut -> High Cut -> Age / Dust -> Feedback
4. Diffuse (4x Series All-Pass)
5. Granular Engine (reads from Tape Delay buffer, blended via `grain_mix`)
6. Stereo Width (Mid/Side)
7. Ducking (Wet path only, keyed from Dry input)
8. Dry / Wet Mix
9. Output Gain -> Bypass -> Out

**Block Behaviour:**

* **Tape Drive & Stock:** Applies `tape_drive` (0 to +24 dB). `Studio`: tanh soft clip, flat EQ, -90 dB noise floor. `70s Oxide`: +6 dB extra into saturation curve, -6 dB high shelf at 8 kHz, +2 dB bell at 120 Hz, -70 dB hiss. `Lo-Fi`: hard clip, 300 Hz to 4 kHz band-limit, -50 dB noise.
* **Tape Delay Loop:** Variable-speed circular buffer (up to 4 s). `tape_speed` sets playback rate magnitude; `reverse` flips direction with a 20 ms crossfade. `tape_stop` (momentary) ramps speed to 0 over 600 ms (exponential) on press and back to `tape_speed` over 400 ms on release. `wow_flutter` modulates read position with dual low-frequency drift/wobble. `freeze` locks buffer writes and loops the active window. `splice` jumps the read head to a random offset within `delay_time` with a 5 ms crossfade. `clear_buffer` zeroes the buffer.
* **Feedback Path:** `low_cut` (20 to 1000 Hz) and `high_cut` (1000 to 20000 Hz) filters followed by `age_dust` (dropouts/crackle/hiss scaled 0 to 100%) and `feedback` (0 to 110%, soft-limited to prevent blowup).
* **Diffuse:** 4 series all-pass filters on the wet path; `diffuse` scales all-pass coefficient from 0.0 to 0.7.
* **Granular Engine:** Reads grains directly from the shared tape delay buffer (no second buffer), placed in series after Diffuse and blended via `grain_mix`. Controlled by `grain_size`, `grain_density`, `grain_pitch` (quantized per `pitch_quantize`), `grain_spray`, `grain_window`, and `grain_rev_prob`. In `Transient-Spawn` mode (`grain_trigger`), a dry-input envelope detector (-30 dB threshold, 1 ms attack, 50 ms release) spawns a 4-grain burst at the current read head per transient.
* **Stereo Width:** Mid/Side matrix on the wet signal: `0%` (mono), `100%` (unity stereo), `200%` (wide).
* **Ducking:** Envelope follower on dry input attenuates wet signal up to `ducking` (0 to 24 dB).
* **Dry / Wet & Output:** Linear crossfade via `dry_wet`, followed by `output_gain` (-24 to +12 dB).

## 6. UI

* **Layout:** 70% left parameter-driven visual canvas (machined capstans, iron-oxide tape ribbon, grain cloud) + 30% right 1:1 dark anodized Faderfox UC4 dock (top row `E1-E4` Tape, 4-char `rEEL` display, bottom row `E5-E8` Granular, `F1-F8` faders, `B1-B8` buttons, `F9` crossfader).
* **Wet Lock and Focus View:** host parameters, so both a click and the UC4 reach them. `B6 WET LOCK` locks `dry_wet` against edits; `B7 FOCUS VIEW` collapses the UC4 dock to a 36 px edge rail with a parameter toast.
* **Typed values:** each encoder, fader and F9 shows the plugin's readout and takes a typed value on double-click (the starter's `value-entry.js` and `plugin-text.js`).
* **Window:** 720 x 560 (`editorWidth`, `editorHeight` in `Capsule.h`).
* **Canvas Gestures:** Horizontal drag adjusts `grain_spray`, vertical drag adjusts `grain_pitch`, click-hold capstan engages momentary `tape_stop`.
* **Framework Work:** None in v1 (audio-reactive meters/waveforms cut).

## 7. State

None beyond standard plugin parameters.

## 8. Capsule Tests

* **Defaults:** Verify all 32 parameters initialize to table defaults and produce clean, bounded stereo output.
* **Full-Range Sweeps:** Sweep every continuous parameter min-to-max and step every choice/toggle/trigger with impulse and noise inputs; assert zero NaN/inf.
* **Sample Rate & Block Size:** Run at 44.1, 48, 88.2, 96 kHz and block sizes 32, 64, 512, 2048; verify stable buffer allocation and no glitches.
* **Per-Block Behavioural Tests:**
* Tape Drive & Stock: verify RMS/harmonic increase with drive and distinct spectral tilt across `Studio`, `70s Oxide`, and `Lo-Fi`.
* Tape Delay: verify impulse delay timing at `delay_time`, speed/reverse pitch shift, `tape_stop` ramp to silence, `freeze` infinite sustain, `splice` read-head jump, and `clear_buffer` silence.
* Feedback Filters & Age/Dust: verify low-cut/high-cut attenuation and bounded self-oscillation at 110% feedback.
* Diffuse: verify impulse dispersion increases when `diffuse` > 0%.
* Granular: verify grain output at `grain_mix` 100%, pitch shift, and 4-grain burst on dry transient in `Transient-Spawn` mode.
* Stereo Width: verify L == R at 0% and increased side energy at 200%.
* Ducking: verify wet RMS drops when high-level dry input is present.



## 9. Acceptance

* All formats (AU, AUv3, VST3, CLAP, Standalone) build with no warnings.
* Framework tests unchanged and passing.
* Capsule tests pass.
* `pluginval` strictness 10 passes.
* `auval` including MIDI passes.
* Diff against the starter tag touches only the `reel` capsule folder, identity lines in `CMakeLists.txt`, `VERSION`, and `CONTROLS.md`.
* UC4 setup generated from `midi-map.json`.

## 10. Instructions for the Build Session

* Verify Section 0 against the starter before writing code; stop if any `FRAMEWORK WORK` item is in scope.
* Treat `reel-uc4-prototype.html` as visual reference for `ui/capsule.js`, not code to copy verbatim.
* Make small commits, run `git push` after each commit, do not rewrite pushed commits, and do not create tags.

## 11. Decisions

* `B6 WET LOCK` and `B7 FOCUS VIEW` work from both a click and MIDI (CC 75, 33), as host parameters.
* `speed_snap` (`P2 SNAP`) multiplies `tape_speed` (x1.0, x0.5, x2.0); the result is kept within 0.125 to 4.0.
