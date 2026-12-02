# LA-2A input attenuator and side chain tap (HW-01 step 3, OPT-20)

A small calculation from the Teletronix LA-2A's 1966 schematic, used to derive the `circuit` figures for the Songsmith Optical Leveller in `shared/reference-measurements/optical-leveller.json` ([#409](https://github.com/tonygward/audio-plugins/issues/409)). It is a calculation from a published drawing, not a measurement of a unit.

| File | What it does |
|---|---|
| [sim.mjs](sim.mjs) | The attenuator solved as two nodes (`node figures.mjs` prints the figures) and the side chain's Limit response network |
| [figures.mjs](figures.mjs) | The figures the reference tests use, and the `circuit` entries generated from them |

`test/la2a-circuit.test.mjs` checks that the entries in the reference file are still what the model computes. The C++ engine solves the same attenuator in closed form (`sideChainDropDb` in `OpticalEngine.h`), and `OpticalSideChainTests` checks it against a direct resistor divider, so there are three independent routes to the same numbers.

## The source

**Teletronix Engineering Co., "Schematic, Leveling Amplifier, Model LA-2A", drawing S-1014-1J, dated 12-21-65, revised 3-18-66**, and the Model LA-2A instruction manual (3-66), both in [one PDF at Steam Powered Radio](https://www.steampoweredradio.com/pdf/teletronix/Teletronix%20LA-2A%20Leveling%20Amplifier%20Circa%201966.pdf). The text of the manual and the legible scan of the drawing were read by Claude (not by a person); **every value below is listed so a person can check it against the drawing**.

## What the drawing shows

In series from the input transformer T1 (UTC HA-100X): **R6 (68 kΩ)**, then the **tap**, then **R7 (2.7 kΩ)**, then a node with the **T4A optical cell in parallel with the Gain control R1 (100 kΩ)** to ground; the Gain control's wiper goes to the first valve (V1, 12AX7). The cell is therefore a shunt attenuator after R6 and R7.

The side chain (V3, a 12AX7, then V4, a 6AQ5 that drives the T4A's electroluminescent panel) is fed **from the tap**: a wire runs from the junction of R6 and R7 to the rear control **R37 (1 MΩ, "LIM. RESP. ADJ.") with C12 (.001 µF) across it**, then to the **Peak Reduction control R2 (100 kΩ)**, whose wiper goes to V3. The manual's block diagram (Figure 2) shows the same: the input transformer feeds the attenuator and, through the "gain reduction frequency response control" R37, the control amplifier.

So the side chain hears the input, but from a point inside the attenuator's divider. When the cell conducts, the divider pulls the tap down, so **the cell's own attenuation lowers what the side chain hears**: a partial feedback loop. This is why the manual can say both "a portion of the input signal is fed ... to the control amplifier" and, in the reissue manual, "feed-back style".

### Values read from the scan

| Part | Value | Where on the drawing |
|---|---|---|
| R6 | 68 kΩ | between T1 pin 7 and the tap, top left |
| R7 | 2.7 kΩ | between the tap (marked by the handwritten arrow "another unit") and the T4A |
| R1 (Gain) | 100 kΩ | beside V1, in parallel with the T4A cell |
| R5 | 68 kΩ | across T1's secondary; the source is taken as ideal, so R5 does not change the tap |
| R37 (Limit response) | 1 MΩ | below T4A, "LIM. RESP. ADJ." |
| C12 | .001 µF | across R37 |
| R2 (Peak Reduction) | 100 kΩ | beside V3 |

## What is derived

With the cell dark the audio path's gain is R1 / (R6 + R7 + R1) = 0.586 (4.6 dB of fixed loss) and the tap carries 0.602 of the input. When the cell holds back G dB:

| Gain reduction | Side chain's drive falls by |
|---|---|
| 10 dB | 8.9 dB |
| 20 dB | 16.1 dB |
| 30 dB | 20.6 dB |
| 40 dB | 22.8 dB |
| cell shorted | 24.0 dB, and no further (R7 and R6 form a divider of their own) |

So at first the loop is strong (about 0.9 dB of drop per dB of reduction) and it flattens when the reduction is deep. Each is a `circuit` entry in the reference file, and the engine's value is compared with it.

### The Limit response control (R37 and C12) (audio-plugins#421)

R37 in parallel with C12 in series with R2 gives the side chain a rise above 159 Hz that levels off at 1.75 kHz: about 20 dB between 100 Hz and 15 kHz with R37 at its largest, and flat with R37 at zero. The manual: "if the control is set to the 'flat' position the LA-2A will provide equal gain reduction on all frequencies", and the largest setting gives "approximately 10 dB more reduction at 15 KC than at frequencies below 1 KC". With Compress at about 3 to 1, that statement lies between the 15 kHz against 1 kHz and the 15 kHz against 100 Hz differences of the network (a test checks it). The Inova manual adds that it is "usually set to a flat frequency response". The plugin offers it as **Limit Response**, flat by default (audio-plugins#421); the engine's filter is compared with these figures by three `circuit` entries (`limit-response-*`).

## What is not derived

- **The cell itself.** The T4A is an electroluminescent panel with a photoconductor; no datasheet exists. The attack (10 ms), the first half of the release (about 60 ms) and the long tail (the manual says 1 to 15 s; Universal Audio's specification says 0.5 to 5 s) are published; the engine's two-part cell with a memory is a Songsmith model matched to them. The brightness of the electroluminescent panel depends on frequency as well as level (the manual says so), which is part of why the unit is "frequency dependent"; no figures are published, so it is not modelled.
- **The control amplifier's gain and the cell's resistance against light**, so the loop's strength at a given level is not derived; the engine takes the unit's published static curve (about 3 to 1 in Compress, about infinity to 1 in Limit) and keeps it.
- **The input transformer's source impedance and R5's loading.** The source is taken as ideal.
- **Component tolerance.** Each figure's range is plus or minus 1 dB around the calculation.
- The UREI LA-3A (the Solid State model) is a different circuit, not this one.
