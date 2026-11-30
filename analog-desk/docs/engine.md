# Songsmith Analog Desk: engine reference

What the engine does, which parts follow the published description of the SSL 4000 E channel strip, which are Songsmith design choices, and the test that checks each. The engine is `Source/DeskEngine.h`; the tests are in `Tests/DeskEngineTests.cpp`, `Tests/DeskPluginTests.cpp` and, against the unit's published figures, `Tests/ReferenceTests.cpp` (audio-plugins#397). Songsmith Analog Desk is an original design, not a copy, and is not affiliated with or endorsed by Solid State Logic.

## Hardware reference

The reference is the SSL 4000 E series channel strip as published in Waves' *SSL E-Channel and G-Channel user manual*, which was read in full for audio-plugins#397 ([text on archive.org](https://archive.org/stream/SSL_Channel_owners_manual/SSL_Channel_owners_manual_djvu.txt)). Universal Audio's manual refused automated access. Every source, and how well it could be read, is in [docs/hardware-reference/sources.md](../../docs/hardware-reference/sources.md). Levels in dBFS use the manual's alignment: **-18 dBFS = 0 dBu**.

Before audio-plugins#397 most of these figures could not be read, and the ranges were Songsmith guesses. Since 0.5.93 they are the manual's.

## Signal flow

```
input trim -> drive -> high-pass and low-pass -> [dynamics] -> four-band EQ -> [dynamics] -> output trim
```

The dynamics (a gate or expander, then a compressor) sit either before the EQ (the default) or after it, as the strip's own switch does. The EQ and the dynamics each have an independent bypass. No latency, no look-ahead.

## Published behaviour (Waves SSL E-Channel manual)

| Behaviour | The manual | The engine | Test |
|---|---|---|---|
| High-pass | "16 Hz to 350 Hz", "18 dB/octave", -3 dB point | the same (a first-order and a second-order stage) | `Filters`; reference `high-pass-*` |
| Low-pass | "3 kHz to 22 kHz", "12 dB/octave", -3 dB point | the same (second-order Butterworth) | `Filters`; reference `low-pass-*` |
| LF band | "Range 30 Hz - 450 Hz", "±16.5 dB shelving, ±18 dB, bell shape" | the same | `Equaliser`; reference `lf-*` |
| LMF band | "Range 200 Hz - 2.5 kHz", "Q ... from 0.1 to 3.5", "Gain varies from ±18 dB when Q is set at 3.5 to ±15 dB when Q is set at 0.1" | the same; the gain limit moves in a straight line with Q between those two | `Equaliser`; reference `lmf-*` |
| HMF band | "Range 600 Hz - 7 kHz", the same Q and gain as LMF | the same | reference `hmf-*` |
| HF band | "Range 1.5 kHz - 16 kHz", "±18 dB for bell shape, ±16.5 dB for shelving" | the same | reference `hf-*` |
| Compressor ratio | "from 1 to infinity (limiter)" | 1 to 100 on the knob, the top is the limiter (infinity to 1) | `Compressor`; reference `compressor-limiter` |
| Compressor threshold | "+10 dB to -20 dB" | -8 to -38 dBFS | reference `compressor-threshold-*` |
| Attack | "Slow (F.ATK off) ... auto-sensing and program dependent"; "Fast setting (F.ATK) attack time is 1 ms" | a Fast Attack switch each for the compressor and the gate: 1 ms on, automatic off | `Compressor attack`; reference `fast-attack` |
| Release | "adjustable from 0.1 to 4 seconds" (compressor and expander) | the same | `Compressor attack`; reference `release-*` |
| Expander and gate threshold | "-30 dB to +10 dB" | -48 to -8 dBFS | reference `gate-threshold-*` |
| Range | "variable from 0-40 dB" | the same | `Gate and expander`; reference `gate-range` |
| Gate or expander | "toggles the section from an expander (default mode) into a gate" | a gate cuts by the full Range below its threshold; the expander turns down 1:2 (Sound On Sound) | `Gate and expander` |
| Hold | not on the E channel | none (the old Gate Hold control does nothing) | `Gate and expander` |
| Input trim | "± 18db" | the same; Output Trim too | reference `input-trim` |
| Dynamics before or after the EQ | "pre-equalizer (default) or post-equalizer (CH OUT)" | the same | `Dynamics order` |

## Songsmith design choices

| Choice | Value | Test |
|---|---|---|
| The automatic attack | the manual gives no figures. A sudden jump in the reduction asked for is caught in 3 ms, a slow rise followed in 30 ms; between, the time is 30 ms / (1 + jump / 3 dB), so a 6 dB jump takes 10 ms. Measured: 4.8 ms for a 27 dB jump, 21.9 ms for a 1.8 dB jump | `Compressor attack` |
| Drive | a smooth symmetric soft clip, `tanh (g x) / g`, with `g` from 1 to 8; 0 is exactly transparent. The console has no Drive control | `Drive` |
| Drive aliasing | first-order antiderivative correction | `Drive` |
| Compressor | stereo-linked, feed-forward, in decibels; make-up 0 to 20 dB | `Compressor` |
| Compressor soft knee | 6 dB, quadratic, centred on the threshold | `Compressor` |
| Detector | the louder channel's peak, rising at once, letting go over 10 ms | `Compressor`, `Stereo link` |
| Gate hysteresis | 2 dB, so it does not chatter without a Hold | `Gate and expander` |
| Shelf slope | 1 (the standard shelf); the bells on LF and HF use Q 1 | `Equaliser` |
| Colour from the console's circuits | not modelled beyond the drive | none |
| Parameter smoothing in the engine | the trims, drive and make-up are smoothed over 20 ms; filter and EQ coefficients change at once, so the plugin smooths those controls | `Block size` |

## Saved sessions and presets from before audio-plugins#397

State version 3, preset file version 2.

- A continuous **Attack** of 2 ms or less becomes **Fast Attack** on; a longer one becomes the automatic attack. This is done for the compressor and the gate, only when the session saved an Attack.
- **Compressor Attack**, **Gate Attack** and **Gate Hold** stay as host parameters, named "(Not Used)", so sessions and automation that name them still load; they have no control on the strip and change nothing.
- Values outside the console's ranges are held at the nearest end: a compressor threshold below -38 dBFS goes to -38, a gate threshold below -48 dBFS to -48, trims beyond ±18 dB to ±18.

Tests: `audio-plugins#397: a session or preset saved before keeps a fast attack as Fast Attack, and the retired controls do nothing`.

## Other checks

- Identity: a new strip leaves the sound exactly as it is, and each stage that is switched off does nothing.
- The filter and EQ responses the engine reports (`responseDb`) match the sound that comes out of the audio path.
- Block-size independence, with everything switched on.
- Damaged input (not a number, infinite) leaves the output finite, and silence in, once the filters have settled, gives silence out, across 40 random combinations of every setting.
- Mono and stereo: with one channel the second is not touched, and two identical channels stay identical.

## In the plugin

- Filter and equaliser coefficients change at once in the engine, so the plugin smooths those controls over 20 ms and applies them every 32 samples (test: `Moving a filter or equaliser control while playing does not click`). The trims, Drive and make-up are smoothed inside the engine.
- The High-Pass Filter's lowest setting and the Low-Pass Filter's highest setting mean off.
- Every setting is a host parameter with a stable ID (`DeskParams.h`); a test pins the full list and defaults.

## Not verified

The engine has not been compared with a measurement of a real SSL console, and it has not been listened to. The plugin has not been tried in a DAW.
