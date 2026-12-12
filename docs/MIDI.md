# MIDI: user notes

How to play Time Looper from a MIDI controller, and the routing that has been checked to work in each host. Behaviour is specified in [BEHAVIOUR.md](BEHAVIOUR.md) "MIDI control".

## The default CC map

Time Looper listens to MIDI CC on all 16 channels. Every control has a default CC, listed in [`midi/midi-map.json`](../midi/midi-map.json). Where the reference pedal publishes a CC, the map uses it, so a controller set up for the pedal works straight away. A Faderfox UC4 can be programmed from the same file with `uc4ctl` (thegdyne/uc4-sysex-editor).

How a CC moves each kind of control:

| Kind | Reaction |
|---|---|
| continuous (knobs) | 0-127 across the full range |
| toggle (on/off) | 64 or more is on, below 64 is off. Use a toggle-mode button to flip it. On a momentary button it is on only while held: Overdub on a momentary button is hold to overdub |
| trigger (Reset Knobs) | Fires on 64 or more; the release is ignored |
| choice, pedal 3-way switches (Wet Mode CC21, Routing CC22, Loop Mode CC23, Spread On CC32) | The pedal's values: 0-1 first position, 2 middle, 3 and up last. A button press (127 after 0) steps to the next position and wraps. Put these on buttons, not encoders |
| Clock (CC18) | 0-127 across the full range: the 11 steps with Smooth off, a continuous sweep with Smooth on |
| choice, others (the tuning build's Rev Algo and Type) | 0-127 split evenly between the positions |

Only CC messages are used; notes do nothing.

**MIDI learn** overrides the default for one control: right-click it, choose MIDI Learn, move a control on your hardware. The learned CC is then taken over on its channel: it no longer moves the control it was the default for on that channel (on other channels it still does). Learned mappings are saved with the project. The right-click menu shows a control's default CC. Forgetting a control's mapping, or "Forget all learned mappings", gives the defaults back.

Your host's own controller mapping and automation always work too, since every control is a host parameter.

## Bitwig (Linux, Fedora, tested 2026-12-12)

The tested chain was a Faderfox UC4 through a Hapax and a MOTU M6.

1. Plug the UC4 into the Hapax USB host port.
2. On the Hapax: Settings > MIDI THRU > HOST > MIDI A = ON.
3. Connect Hapax MIDI A to the MOTU M6 MIDI IN.
4. Set every Hapax track's INPUT PORT to `--`, then save the settings.
5. In Bitwig Settings > Controllers, add a Generic controller on `M6 MIDI 1`. Set Remote Controls CC 1-8 all to -1, otherwise Bitwig takes those CCs.

**Host mapping works and is the reliable path today:** on the device, right-click a parameter > Map to Controller or Key, then move the hardware control.

**To feed audio into Time Looper and also give it MIDI:** use an instrument track with input `M6 MIDI 1` and monitor On. Put an Audio Receiver first in its chain (source: the audio track you want, Pre), and Time Looper after it. Audio tracks get no MIDI.

**Known issue:** on 2026-12-12 the plugin's own MIDI learn received no CCs in Bitwig, in VST3 or CLAP, even on an instrument track with input `M6 MIDI 1` and monitor On. The default CC map depends on the same input, so expect it not to work there either until this is solved. The cause is not proven; the likely one is the Generic controller not passing CCs on to the track. Use host mapping until then.

## Logic (macOS)

Time Looper's AU is a MIDI-controlled effect (`aumf`). MIDI learn worked in Logic.

**TODO (thegdyne):** write the exact steps after checking them in Logic: which track type and slot to use, how audio is fed in (side chain), how MIDI reaches the plugin, and whether mappings persist after save and reopen.
