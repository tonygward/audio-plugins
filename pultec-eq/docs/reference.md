# Pultec-style EQ: reference notes and engine

Reference and source notes for Songsmith Passive EQ (PEQ-01), written before any final tuning, as the prompt asks. Code: `Source/PassiveEngine.h` and `.cpp`. Tests: `Tests/EngineTests.cpp`, run by `PassiveEQTests`.

The engine is used by the plugin in this folder (see the [README](../README.md)). The product is called Songsmith Passive EQ; "Pultec" is the hardware's name and is used here only to say what the design is inspired by.

## Published panel values (EQP-1A)

These are the values on the hardware's panel, from manufacturer and retailer pages. They are the only hardware facts this design relies on.

- Low shelf boost: 20, 30, 60 or 100 Hz, 0 to 13.5 dB.
- Low shelf attenuation: the same four frequencies, 0 to 17.5 dB.
- High peak boost: 3, 4, 5, 8, 10, 12 or 16 kHz, 0 to 18 dB.
- High shelf attenuation: 5, 10 or 20 kHz, 0 to 16 dB.
- The hardware's bandwidth control is a dial marked 0 to 10, "0=sharp 10=wide", with no published Q value. Since audio-plugins#397 Bandwidth turns the same way (it was 0 broad, 10 narrow).
- Universal Audio states the original unit adds about 1.13 dB of level in the signal path. This design does **not** model that: with every control at zero the signal passes through unchanged.

Sources: [Pulse Techniques EQP-1A](https://www.pulsetechniques.com/products/tube-equalizers/eqp-1a/), [MusicTech: Vintage Pultec EQP-1A](https://musictech.com/2014/05/pultec-eqp-1a/), [Universal Audio help](https://help.uaudio.com/hc/en-us/articles/7183176266260), [Vintage King preset charts](https://vintageking.com/blog/presets-pultec-eqp-1a-program-equalizer/). One retailer listing gives different switch counts; the manufacturer figures were used.

## The Tone Shaper as the EQP-1A circuit (PEQ-07, audio-plugins#408)

New sessions (state version 8) run the Tone Shaper as the EQP-1A's passive network (`Source/PassiveCircuit.h`). Sessions saved at version 7 or earlier keep the classic curves in the next table, bit for bit.

| Behaviour | Status | Test |
|---|---|---|
| The network: high boost pot and resonant branch, high cut, low cut capacitor and pot, the 1 kΩ and 10 kΩ output divider, low boost pot and capacitor | Derived from the circuit: the RecPro and Gyraf drawings, the same topology as Barrera et al., SMC 2024 ([values and sources](../../docs/hardware-reference/circuits/eqp1a/README.md)). The values were read from scanned drawings, not yet checked by a person | `PassiveCircuitTests`; `test/eqp1a-circuit.test.mjs` (the JavaScript model) |
| The boost-and-cut dip: 6 to 9 times above the switch frequency, 6 to 7 dB deep at the largest amounts | Circuit (simulated, not measured on a unit) | reference `boost-and-cut-dip-*` (circuit) |
| Bandwidth lowers the high boost as it widens it; 1.7 to 1.9 octaves wide at 0, 3.2 to 3.3 at 10 | Circuit | reference `high-boost-peak-*`, `high-boost-width-*` (circuit), `bandwidth-direction` |
| Each knob's dB is what it does on its own: Low Boost and Low Cut at the lowest frequencies, High Boost at its peak at Bandwidth 0, High Cut at the highest | Songsmith design choice (the panel's 0 to 10 marks are not decibels) | `Each panel amount is what that control does on its own` |
| Source 300 Ω, load 10 kΩ | Songsmith reading of the drawing (a 600 Ω source into the input transformer's termination; the interstage transformer) | as above |
| The high boost's coil and capacitor are pre-warped at their resonance, and widened to match the analogue curve an octave below the peak | Songsmith design choice (the digital form of the circuit) | `The digital network follows the analogue one`: within 0.5 dB to 5 kHz at 44.1 and 48 kHz (1.5 dB to 10 kHz), to 10 kHz at 88.2 and 96 kHz, and to 20 kHz at 176.4 and 192 kHz (Oversampling 4×) |
| Punchy Kick, Deep, Tight Bass and Mix Bus Air load different amounts in a new session (`Presets::circuitAmounts`) | Songsmith design choice, so each still does what its name says and stays within 6 dB | `PEQ-05: each use-case starting point does what its name says`, `The starting points set every sound parameter` |
| Sessions saved before keep the classic curves | Design principle 1 | `PEQ-07: new sessions use the EQP-1A circuit; sessions saved before version 8 keep the classic curves` |

## What is published and what is a Songsmith design choice (the classic curves, sessions saved before version 8)

| Behaviour | Status | Test |
|---|---|---|
| Switch positions and gain ranges above | Published | `The switch positions and gain ranges are the published panel values` |
| Filter maths (shelves and peak) | Published: the Audio EQ Cookbook by Robert Bristow-Johnson | `Low boost`, `Low cut`, `High boost`, `High cut` |
| Low boost and low cut at the same frequency can be used together | Published behaviour of the hardware, widely documented | `Boost and cut together` |
| The low cut's corner sits **3 times** above the boost corner, which makes a net bump at the bottom with a dip above it | Songsmith design choice, not measured from hardware. The EQP-1A circuit puts the dip 6 to 9 times above the switch frequency, which is what new sessions get (above) | `Boost and cut together` (checks the shape, not a measured match) |
| Bandwidth 0 is sharp and 10 is broad, as on the EQP-1A (audio-plugins#397) | Published direction | `High boost`, and the reference test `bandwidth-direction` |
| Bandwidth 0 to 10 maps to Q 3 (sharp) to 0.35 (broad) | Songsmith design choice | `High boost` (sharp is narrower than broad) |
| Shelves use Q 0.5 (gentle) | Songsmith design choice | `Low boost`, `High cut` |
| Everything at zero is bit-identical to the input | Songsmith design choice | `Everything at zero` |
| Moving a frequency switch while sound plays fades from the old filters to the new ones over 20 ms | Songsmith design choice | `Moving a frequency switch while sound plays fades, without a click` |
| No modelled colour (no tube or transformer saturation) | Songsmith design choice; colour is a later step if wanted | none |

## Saved sessions and presets from before audio-plugins#397

State version 6, preset file version 3. A session (version 5 or older) or preset (version 2 or older) saved before is moved, so it opens close to how it sounded:

- **Bandwidth** is turned round (old 2 becomes 8), which keeps exactly the same width of high boost.
- **Mid Shaper and Frequency Filter** positions move to the nearest new position on a log scale: dip 4.5 kHz to 5 kHz; high-mid 4.5 and 6 kHz to 5 kHz; high-pass 30 Hz to 50 Hz, 120 Hz to 100 Hz, 200 Hz to 250 Hz; low-pass 3 kHz stays, 7 kHz to 8 kHz. 50, 80, 150 and 500 Hz and 5, 10 and 15 kHz stay where they were.
- **High-Mid Boost** above 8 dB is held at 8 dB.

Tests: `audio-plugins#397: a session saved before keeps the same width of high boost...` and `PEQ-05 and audio-plugins#397: a session or a preset file saved with earlier filter steps moves to the nearest HLF-3C step`. Host automation lanes for the changed switches and Bandwidth store positions, not frequencies, so an automation lane recorded before may land on a different step.

## Behaviour notes

- **Minimum phase, no latency.** Four biquads in series per channel, in double precision (a 20 Hz shelf at 48 kHz is inaccurate in single precision).
- **Smoothing.** The four gains glide over 20 ms; coefficients are refreshed every 16 samples on a grid that does not depend on the host's block size (`Block size does not change the result`).
- **Stepped frequency switches crossfade.** Changing a frequency switch while audio plays keeps the old filters running and fades to the new ones over 20 ms, so it does not click. The cost is that, for those 20 ms, both sets of filters run.
- **Sample rates.** Settings sound the same at 44.1, 48 and 96 kHz below 10 kHz (`The same settings sound the same`). At 44.1 kHz the 16 kHz boost and the 20 kHz cut are limited to 0.45 of the sample rate.
- **Real-time safety.** `process()` does not allocate, lock or log. Non-finite input is treated as silence.

## Preset source notes (before tuning)

Joe Gilder's broad tone-shaping tutorials are the named starting point for presets. They have **not** been reviewed, so no preset value comes from them and there is no attribution. The starting points use published practice instead; see [presets.md](presets.md).

## Not yet done

- A real host check and level-matched listening notes. The tests use synthetic signals, so no listening verification is claimed.
- Reviewing Joe Gilder's tone-shaping tutorials for presets.
- Optional colour (tube or transformer saturation, and the valve make-up stage's extra level), and the Mid Shaper's curves from a trustworthy MEQ-5 drawing.
- A measured comparison with a real unit: the low cut's corner ratio and the bandwidth mapping are design choices, not measurements.


## The Frequency Filter as the HLF-3C's ladder (PEQ-08, audio-plugins#416)

| | |
|---|---|
| **Published** | The switch positions and the data sheet's words: "Circuit: Constant 'K'", "Impedance: 500-600 ohms", "Insertion loss: Zero". Universal Audio's manual says "12 dB per octave low and high cut filters" about its own emulation; that is not a statement about the hardware, and the two `published` entries that carry it are held as known deviations (issue #416) |
| **Derived** | From the manufacturer's hand-drawn schematic (values read by Claude, not yet checked by a person: `docs/hardware-reference/circuits/hlf3c`): each section is a constant-K tee between 500 ohms, which is a third-order Butterworth alignment, 3.01 dB down at its corner and 18.1 dB one octave beyond. The simulation finds 17.8 to 19.5 dB at every position, corners within 9 % of the panel's, and a flat pass band |
| **Songsmith choice** | Each corner stays at the panel's frequency (not the circuit's own, up to 9 % away); the filters are digital minimum-phase sections (the bilinear transform bends the top of the band at 44.1 and 48 kHz, as for any digital filter); the pass band has no coil loss |
| **Tests** | `filter_slope`, `low_cut_attenuation_db` and `high_cut_attenuation_db` in `ReferenceTests.cpp` (20 `circuit` figures in `shared/reference-measurements/passive-eq.json`, `hlf3c-*`); "The HLF-3C's third-order Frequency Filter" in `EngineTests.cpp` (corner, 18.1 and 36.1 dB, flat band, first-order sections, block size, both channels, silence, damaged input, no click when a switch or the voicing moves); "PEQ-08: new sessions use the HLF-3C's own filter shape" (old sessions bit-identical) |

The voicing is stored in the saved state as the property `frequencyFilterVoicing` (not a parameter, no control on screen), as PEQ-07's is. A session saved before keeps the 12 dB per octave filters; a new instance has the HLF-3C's shape. The Tone Shaper and Mid Shaper are the same in both. **The Mid Shaper (MEQ-5) is not derived**: the only drawing of its filter sections is a reverse-engineered one its author never built.

## Modes (PEQ-04)

The engine has three modes that share the same four filter slots in series (minimum phase biquads, no latency, double precision). Tone Shaper is the original design above. The two other modes are Songsmith designs inspired by other classic Pultec units. Since audio-plugins#397 their **switch positions and ranges are the units' published ones** (the MEQ-5 and the HLF-3C; sources in [docs/hardware-reference/sources.md](../../docs/hardware-reference/sources.md)); the filter shapes are still Songsmith design choices, and no bit-exact or measured hardware match is claimed.

| Mode | Filters | Status | Test |
|---|---|---|---|
| Tone Shaper | the four above | Unchanged from PEQ-01 (the parameters and sound are the same) | `Backward compatibility: a session saved before the modes loads as Tone Shaper and sounds exactly as it did` (bit-identical output) |
| Mid Shaper | three peak filters: low-mid boost (200, 300, 500, 700 Hz, 1 kHz, 0 to 10 dB), mid dip (200, 300, 500, 700 Hz, 1, 1.5, 2, 3, 4, 5, 7 kHz, 0 to 10 dB), high-mid boost (1.5, 2, 3, 4, 5 kHz, 0 to 8 dB) | The positions and ranges are the MEQ-5's published ones (audio-plugins#397; before, the dip had ten steps with 4.5 kHz, the high-mid had 4.5 and 6 kHz and went to 10 dB). The broad shapes (Q 0.55 for the boosts, 0.6 for the dip) are Songsmith choices; not measured | `Mid Shaper: ...` (each band reaches its amount at its frequency, shapes keep about half the amount an octave either side, every switch position peaks where it says, a boost and a dip together cancel) |
| Frequency Filter | one high-pass (Off, 50, 80, 100, 150, 250, 500, 750 Hz, 1, 1.5, 2 kHz) and one low-pass (Off, 1.5, 2, 3, 4, 5, 6, 8, 10, 12, 15 kHz). **New sessions (audio-plugins#416): each a third-order Butterworth, 18 dB per octave** (a second-order section at Q 1 and a first-order section at the same corner). **Sessions saved before version 9: each a 12 dB per octave section with Q 0.7071.** Both are flat in the pass band and 3 dB down at the chosen frequency | The positions and the 12 dB per octave slope are the HLF-3C's published ones (audio-plugins#397; before, high-pass Off to 500 Hz in eight steps and low-pass Off to 15 kHz in six). The Q is a Songsmith choice | `Frequency Filter: ...` (3 dB down at the frequency at every position, steep below and above, flat in the middle) |

Behaviour notes:

- **Mode changes crossfade.** Changing the mode keeps the old filters running and fades to the new ones over 20 ms, exactly as a frequency switch does. The gains start at their new values instead of gliding from the other mode's amounts. Test: `Changing the mode while sound plays fades, without a click, and settles to the new mode`.
- **Settings of other modes do nothing.** Only the selected mode's controls reach the sound; each mode keeps its own settings for when you return. Test: `Each mode's settings do nothing while another mode is selected`.
- **Neutral means untouched.** With nothing set in a mode (every amount 0, both filters Off) the output is bit-identical to the input, in every mode. Test: `Tone Shaper is the default mode, and a mode with nothing set leaves every sample unchanged`.
- **Backward compatibility.** Parameters added in version 2 of the parameter list (`eq_mode` and eight more) and state version 2. A session or preset without them loads with the mode on Tone Shaper (index 0), amounts at zero and filters Off. Tests: `Backward compatibility: ...` (session, host state path, preset file loaded from another mode).
- **Block size and sample rate.** Results do not depend on the host's block size, and the filters behave at 44.1, 48 and 96 kHz.
- **Response display.** The graph draws the engine's own response in every mode (test: `The response display is the engine's own response in every mode and follows the settings`).
