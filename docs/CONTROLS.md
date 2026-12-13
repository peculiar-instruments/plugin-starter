# Controls reference

**Generated from the plugin. Do not edit by hand.** It is regenerated when someone runs this, not on every build, so it can be behind the code:

```bash
scripts/run-in-container.sh ./build-linux/Tests "[.write-controls-doc]"
```

How the signal path works: [ARCHITECTURE.md](ARCHITECTURE.md). Default MIDI CCs: the capsule's `midi-map.json` (`source/capsules/<name>/midi-map.json`).

## Every parameter

| Control | Id | Type | Range | Default |
|---|---|---|---|---|
| Speed | `tape_speed` | Knob | 0.3 to 2 x | 1 x |
| Time | `delay_time` | Knob | 20 to 4000 ms | 340 ms |
| Wow / Flutter | `wow_flutter` | Knob | 0 to 100 % | 15 % |
| Diffuse | `diffuse` | Knob | 0 to 100 % | 0 % |
| Pitch | `grain_pitch` | Knob | -24 to 24 st | 0 st |
| Grain Size | `grain_size` | Knob | 10 to 800 ms | 120 ms |
| Density | `grain_density` | Knob | 1 to 50 grains/s | 10 grains/s |
| Spray | `grain_spray` | Knob | 0 to 500 ms | 50 ms |
| Feedback | `feedback` | Knob | 0 to 110 % | 45 % |
| Grain Mix | `grain_mix` | Knob | 0 to 100 % | 50 % |
| Tape Drive | `tape_drive` | Knob | 0 to 24 dB | 6 dB |
| Low Cut | `low_cut` | Knob | 20 to 1000 Hz | 80 Hz |
| High Cut | `high_cut` | Knob | 1000 to 20000 Hz | 12000 Hz |
| Age / Dust | `age_dust` | Knob | 0 to 100 % | 20 % |
| Ducking | `ducking` | Knob | 0 to 24 dB | 0 dB |
| Output | `output_gain` | Knob | -24 to 12 dB | 0 dB |
| Dry / Wet | `dry_wet` | Knob | 0 to 100 % | 50 % |
| Speed Snap | `speed_snap` | Steps | 1.0x, 0.5x, 2.0x | 1.0x |
| Tape Stock | `tape_stock` | Steps | Studio, 70s Oxide, Lo-Fi | Studio |
| Stereo Width | `stereo_width` | Steps | 0%, 100%, 200% | 100% |
| Pitch Quantize | `pitch_quantize` | Steps | Free, Octave, Fifths, Chromatic | Free |
| Grain Window | `grain_window` | Steps | Hann, Gauss, Pluck, Rect | Hann |
| Grain Trigger | `grain_trigger` | Steps | Continuous, Transient-Spawn | Continuous |
| Reverse Prob | `grain_rev_prob` | Steps | 0%, 50%, 100% | 0% |
| Freeze | `freeze` | Switch | Off, On | Off |
| Tape Stop | `tape_stop` | Switch | Off, On | Off |
| Reverse | `reverse` | Switch | Off, On | Off |
| Splice | `splice` | Switch | Off, On | Off |
| Clear | `clear_buffer` | Switch | Off, On | Off |
| Wet Lock | `wet_lock` | Switch | Off, On | Off |
| Focus View | `focus_view` | Switch | Off, On | Off |
| Bypass | `bypass` | Switch | Off, On | Off |
