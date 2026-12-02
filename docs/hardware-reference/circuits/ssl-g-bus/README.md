# SSL G series bus compressor: the Auto release network (HW-01 step 4, BUS-02)

A calculation from the SSL "Compressor Time Constants" drawing, used to derive the `circuit` figures for the Songsmith Bus Compressor's **Auto release** in `shared/reference-measurements/bus-compressor.json` ([#410](https://github.com/tonygward/audio-plugins/issues/410)). It is a calculation from a drawing, not a measurement of a unit.

| File | What it does |
|---|---|
| [sim.mjs](sim.mjs) | The network's two time constants (by the quadratic formula) and the release after any hold (`node figures.mjs` prints them) |
| [figures.mjs](figures.mjs) | The figures the reference tests use, and the `circuit` entries generated from them |

`test/ssl-g-bus-circuit.test.mjs` checks that the entries in the reference file are still what the model computes. The C++ engine solves the same network with its own step (`autoNetworkRate` in `BusEngine.h`), and `BusAutoNetworkTests` checks it against these figures, so there are two independent routes to the same numbers.

## The source

**SSL drawing 82E27, "Compressor Time Constants, Quad Fader, Autofade" (CF82E27-710-7911-0)**, in two forms that agree on every value read: the [scan at KA Electronics](https://www.ka-electronics.com/images/SSL/ssl_82E27.pdf) and [Gyraf's redrawing of it](https://gyraf.dk/gy_pd/ssl/ssl_82e27.gif). Nothing from either is committed here, only values. The values were read by Claude (not by a person); **every one is listed so a person can check it against the drawing**.

## What the drawing shows

The Release switch has five positions, each of which hangs a different network on the compressor's timing node (pin 11, the node T below), which a 3.3 MΩ resistor R13 also loads to ground; the Attack switch selects a resistor from the rectifier into the same node.

- **Fixed positions 0.1, 0.3, 0.6 and 1.2 s:** one 0.47 µF capacitor (C6, C5, C4, C3) in parallel with one resistor (R12 180 kΩ, R11 270 kΩ, R10 560 kΩ, R9 1.2 MΩ).
- **Auto:** C1 (0.47 µF) **in parallel with R7 (91 kΩ)**, in series with C2 (6.8 µF) **in parallel with R8 (750 kΩ)**, from the node to ground.

**This answers the question a GroupDIY thread asked about Gyraf's clone page.** That page quotes the Auto release as "91k+6u8 and 750k+u47", which pairs each resistor with the other capacitor. The drawing shows the opposite and in a different arrangement: the 91 kΩ is across the **small** capacitor and the 750 kΩ across the **large** one, and the two parallel pairs are in series, not two separate release networks.

### Values read from the scan

| Part | Value | Where on the drawing |
|---|---|---|
| C1 | 0.47 µF | the Auto position's column, upper capacitor |
| R7 | 91 kΩ | across C1 |
| C2 | 6.8 µF ("6µ8") | below C1 |
| R8 | 750 kΩ | across C2 |
| R13 | 3.3 MΩ | from the timing node to ground, beside the buffer T1 |
| C3 to C6 | 0.47 µF each | "C3, 4, 5, 6 = 0µ47" |
| R9, R10, R11, R12 | 1.2 MΩ, 560 kΩ, 270 kΩ, 180 kΩ | the four fixed positions |
| R1 to R6 (attack) | 820 Ω, 2.7 kΩ, 8.2 kΩ, 27 kΩ, 82 kΩ, 270 kΩ | for 0.1, 0.3, 1, 3, 10, 30 ms |

## What is derived

Because the gain cell is decibel-linear (the THAT 2180's published 6.1 mV per dB, or the dbx 202's equivalent), the node's voltage is the gain reduction in dB, and a linear network behaves the same at any depth. With v1 the voltage across C1 and r the reduction:

- while the node follows the reduction: `v1' = (C2 r' + r/R8 − v1 (1/R8 + 1/R7)) / (C1 + C2)`
- left to release: `r' = −( r (1/C1 + 1/C2) / R13 + v1/(R7 C1) + (r − v1)/(R8 C2) )`

| | |
|---|---|
| The network's two time constants | **42 ms** (the small capacitor's charge) and **4.2 s** (the large one's) |
| After a push of 0.1 s | half has gone in 0.039 s; nine tenths in 2.6 s |
| After 0.5 s | half in 0.21 s; nine tenths in 6.9 s |
| After 2 s | half in 2.2 s; nine tenths in 8.9 s |
| After 10 s or more | half in 2.3 s; nine tenths in 9.0 s |

A short push charges mostly the small capacitor, which lets go in about 40 ms, and a long push charges the large one, whose charge lasts seconds: a programme-dependent release from the passive parts alone. The engine follows these figures within 6 % (eight `circuit` entries, `auto-release-*`).

For comparison, the four fixed positions work out to time constants of **0.080, 0.117, 0.225 and 0.414 s** (R times 0.47 µF with R13 across it), against labels of 0.1, 0.3, 0.6 and 1.2 s. The labels are closer to three times the time constant (the time to let go about 95 %), but the ratio is not constant, so the engine keeps using each label as a time constant (a Songsmith reading of the panel, unchanged by this work).

## What is not derived

- **Whether the real unit's Auto behaves as slowly as the passive network.** The network's slow tail (90 % gone only after about 9 s) is much slower than the dual 0.1 s and 1.2 s that is usually quoted for Auto. Parts of the circuit are not modelled (the buffer T1 and its 470 kΩ feedback R14, the attack resistor loading the node, the side chain's own dynamics), and the drawing is not a measurement. **A comparison with a real unit, such as the Solid State Bus-Comp data set of a measured SSL 500 G-Bus, would settle it; this has not been done.**
- **The knee.** The 0.6 V diode threshold of the full-wave rectifier moves where the detector starts to charge (an offset), not how wide the knee is, and the gain cell's decibel-linear law is what the engine already does. The knee widths (8, 4 and 2 dB) stay Songsmith choices.
- **The attack side of the network.** The node is taken to follow the reduction, with the engine's own attack; the attack resistors are not loaded into the model.
- The dbx 202's own colour, and component tolerance.
