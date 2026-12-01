# EQP-1A passive network (HW-01 step 2, PEQ-07)

A small AC simulation of the Pultec EQP-1A's passive equaliser, used to derive the `circuit` figures for the Songsmith Passive EQ's Tone Shaper in `shared/reference-measurements/passive-eq.json` ([#408](https://github.com/tonygward/audio-plugins/issues/408)). It is a simulation of published drawings, not a measurement of a unit.

| File | What it does |
|---|---|
| [sim.mjs](sim.mjs) | The network and an AC nodal solver (`node sim.mjs` prints the main figures for both readings) |
| [figures.mjs](figures.mjs) | The figures the reference tests use, and the `circuit` entries generated from them (`node figures.mjs`) |

`test/eqp1a-circuit.test.mjs` checks that the entries in the reference file are still what the model computes.

## The network

The topology is the same in the Gyraf and RecPro drawings and in Barrera, Lizarraga-Seijas and Font (SMC 2024). In series from the source to ground:

1. the **high boost** pot: the part above the wiper in series, the part below it in parallel with the resonant branch (capacitor, coil and the **Bandwidth** pot in series);
2. two branches in parallel:
   - the **high cut** pot, its lower part bridged by a capacitor and a small resistor;
   - the **low cut** capacitor, bridged by the low cut pot, then 1 kΩ, then 10 kΩ. **The output is taken between the 1 kΩ and the 10 kΩ;**
3. the **low boost** pot, bridged by its capacitor, to ground.

Pot positions run from 0 (no effect) to 1 (most effect). The network was rebuilt from the drawings; no code from the GPL-3.0 EQP1A-WDF repository is used.

## Two readings of the values

| Part | Drawing reading | Where it comes from | SMC 2024 fitted |
|---|---|---|---|
| High boost pot | 10 kΩ | RecPro, Gyraf | 12 kΩ |
| Bandwidth pot | 2.5 kΩ, no coil resistance | RecPro (Gyraf: 2.2 kΩ) | 3.9 kΩ plus 390 Ω |
| High boost capacitor and coil, 3 to 16 kHz | 18 nF 150 mH, 18 nF 82 mH, 15 nF 68 mH, 8.2 nF 47 mH, 8.2 nF 33 mH, 5.6 nF 33 mH, 3.3 nF 27 mH | RecPro. The pairs are inferred from each coil's resonance with the labelled capacitors. | One L/C ratio (12 × 10⁶) at each frequency |
| High cut pot, resistor | 1 kΩ, 75 Ω | RecPro, Gyraf | 1 kΩ, 91 Ω |
| High cut capacitor, 5, 10 and 20 kHz | 150 nF, 94 nF, 47 nF | Gyraf (47, 47 and 150 nF, read as switched in together) | 270, 135, 68 nF |
| Low cut pot | 100 kΩ | RecPro, Gyraf | 110 kΩ |
| Low cut capacitor, 20, 30, 60 and 100 Hz | 100, 47, 22, 15 nF | Gyraf | the boost capacitor ÷ 30 |
| Low boost pot | 10 kΩ | RecPro, Gyraf | 8.2 kΩ |
| Low boost capacitor | 2.2 µF, 1 µF, 470 nF, 330 nF | Gyraf | 2.2, 1.1 µF, 560, 330 nF |
| Source, load | 300 Ω (a 600 Ω source and the input transformer's termination, simplified); 10 kΩ (the interstage transformer) | Gyraf | none (the authors removed them and adjusted the values) |

The fitted values are the authors' adjustments to match Sound On Sound's measurements of the 2019 reissue. Each figure's range spans both readings plus a margin, because neither reading is certain.

**The drawing values were read from the drawing images by Claude, not by a person.** The drawings are scans, and HW-01 asks for a person to check them; the owner chose to go ahead on this reading and check it afterwards. `pultec-eq/Source/PassiveCircuit.h` uses the drawing reading.

## The panel's decibels

The panel's 0 to 10 marks are not decibels, but the Passive EQ's knobs are. Each knob's dB is what that control does on its own, with every other control at zero: Low Boost and Low Cut at 0.1 Hz, High Boost at its resonance at Bandwidth 0, High Cut at 1 MHz (`panelPots` in sim.mjs, `Taper` in PassiveCircuit.h). This is a Songsmith choice. The figures are taken at the published largest amounts: 13.5, 17.5 and 18 dB.

## What it shows

| Figure | Drawing | Fitted | Classic Tone Shaper (sessions saved before) |
|---|---|---|---|
| Low Boost 13.5 dB and Low Cut 17.5 dB at 30 Hz: the dip | −7.0 dB at 277 Hz | −5.8 dB at 293 Hz | −9.5 dB at 45 Hz |
| The same at 60 Hz | −7.0 dB at 591 Hz | −5.8 dB at 575 Hz | −9.5 dB at 90 Hz |
| High Boost 18 dB at 8 kHz, Bandwidth 0 (sharp) | +18 dB, 1.9 octaves wide at half | +18 dB, 1.7 octaves | +18.0 dB, 0.45 octaves |
| The same at Bandwidth 10 (broad) | +10.3 dB, 3.3 octaves | +9.4 dB, 3.2 octaves | +18.0 dB, 3.1 octaves |

- **Boost and cut together:** in the circuit, the dip sits 6 to 9 times above the switch frequency. The classic curves put it 1.5 times above, because their low cut's corner is a Songsmith choice ("3 times above the boost corner").
- **Bandwidth:** in the circuit, turning Bandwidth towards broad lowers the peak as it widens it. The classic curves keep the height, and are about four times narrower at the sharpest setting.

New sessions run the Tone Shaper as this network (#408, state version 8); sessions saved before keep the classic curves. The plugin's figures match the circuit's within each range, checked by the reference tests.
