# Pultec HLF-3C filter sections (HW-01 step 2, PEQ-08)

A calculation from the Pulse Techniques HLF-3C's own schematic, used to derive the `circuit` figures for the Songsmith Passive EQ's **Frequency Filter** in `shared/reference-measurements/passive-eq.json` ([#416](https://github.com/tonygward/audio-plugins/issues/416)). It is a calculation from a drawing, not a measurement of a unit.

| File | What it does |
|---|---|
| [sim.mjs](sim.mjs) | Each position of both sections solved as a ladder between a 500 ohm source and a 500 ohm load (`node figures.mjs` prints the corner and the fall at every position) |
| [figures.mjs](figures.mjs) | The figures the reference tests use, and the `circuit` entries generated from them |

`test/hlf3c-circuit.test.mjs` checks that the entries in the reference file are still what the model computes, and that every position passes its band at 0 dB, is within 10 % of its panel frequency, and falls at about 18 dB per octave.

## The source

The HLF-3C data sheet and hand-drawn schematic in [one PDF at Gyraf Audio](http://www.gyraf.dk/schematics/Pultec_HLF3.pdf) (page 1: the Pulse Techniques data sheet with attenuation curves, "Circuit: Constant 'K'", "Impedance: 500-600 ohms", "Insertion loss: Zero"; page 2: the filter sections drawn by hand, with a table of values). The drawing was read by Claude from the scan (not by a person); **every value below is listed so a person can check it against the drawing**. It is handwritten, and the sheet carries two versions of the high cut table (see below).

## What the drawing shows

Two sections, each a constant-K tee between 500 ohm terminations, with a switch for each:

- **Low cut-off** (a high-pass): **C-1** in series, **L-1** from the junction to the common line (a large tapped coil), **C-2** in series (C-1 equals C-2).
- **High cut-off** (a low-pass): **L-2** in series, **C-3** from the junction to the common line, **L-3** in series (L-2 equals L-3; small tapped coils).

A constant-K tee with L/2, C and L/2 (or its high-pass dual) between its own characteristic resistance is exactly a **third-order Butterworth** filter: 3.01 dB down at its corner and 18 dB per octave beyond. That is what the simulation finds at every position (17.8 to 19.5 dB one octave beyond the corner; the spread is the handwritten values' rounding and the 500 ohm termination).

### Values read from the scan

| Part | Values | Where on the drawing |
|---|---|---|
| Low cut C-1 = C-2 (µF) | 50 Hz 5.13, 80 Hz 4.13, 100 Hz 3.13, 150 Hz 2.13, 250 Hz 1.13, 500 Hz 0.63, 750 Hz 0.38, 1 kHz 0.26, 1.5 kHz 0.19, 2 kHz 0.13 | the table "C-1, C-2, L-1", lower left |
| Low cut L-1 (mH) | 800, 500, 390, 260, 160, 80, 52, 39, 26, 20 (50 Hz to 2 kHz) | the tapped coil beside the 50 to 2 kHz positions on the wiring drawing |
| High cut C-3 (µF) | 1.5 kHz 0.42, 2 kHz 0.32, 3 kHz 0.21, 4 kHz 0.15, 5 kHz 0.12, 6 kHz 0.11, 8 kHz 0.08, 10 kHz 0.063, 12 kHz 0.053 | the capacitor values on the wiring drawing |
| High cut L-2 = L-3 (mH) | 52, 39, 26, 20, 16, 13, 10, 8, 6.5 (1.5 kHz to 12 kHz) | the second tapped coil on the wiring drawing |
| High cut 15 kHz | C-3 0.039 µF (the newer table); L-2 = L-3 from L = R² C / 2 with R = 500 ohms, 4.9 mH | the table "C-3, L-2, L-3", lower right |

Two things a person should check:

1. **The two versions of the high cut table.** The wiring drawing (an earlier unit, with positions from 1 to 12 kHz) and the newer table (1.5 to 15 kHz, the panel the data sheet prints) give slightly different capacitors (0.4 against 0.42 µF at 1.5 kHz, 0.1066 against 0.12 µF at 5 kHz, for example). The earlier drawing's inductor and capacitor pairs all follow the 500 ohm constant-K relation to within 4 %, so they are used here; the newer table's 5 kHz value (0.1066) looks like a misreading or a misprint of 0.1266, which would match.
2. **The 15 kHz position** exists only in the newer table; its inductor is derived, not read.

## What is derived

| Position | −3 dB at (Hz) | Of the panel frequency | One octave beyond |
|---|---|---|---|
| Low cut 50 / 80 / 100 / 150 / 250 Hz | 54 / 79 / 102 / 152 / 260 | 1.08 / 0.98 / 1.02 / 1.01 / 1.04 | 19.5 / 17.9 / 18.1 / 18.0 / 18.9 dB |
| Low cut 500 / 750 / 1000 / 1500 / 2000 Hz | 500 / 789 / 1088 / 1579 / 2142 | 1.00 / 1.05 / 1.09 / 1.05 / 1.07 | 18.2 / 18.7 / 19.3 / 18.7 / 19.4 dB |
| High cut 1.5 / 2 / 3 / 4 / 5 kHz | 1521 / 2006 / 3041 / 4152 / 5190 | 1.01 / 1.00 / 1.01 / 1.04 / 1.04 | 18.1 / 18.0 / 18.1 / 18.5 / 18.5 dB |
| High cut 6 / 8 / 10 / 12 / 15 kHz | 5895 / 7958 / 10052 / 12088 / 16324 | 0.98 / 0.99 / 1.01 / 1.01 / 1.09 | 17.8 / 18.1 / 18.2 / 18.0 / 18.1 dB |

Every position's corner is within 9 % of the frequency printed on the panel, which cross-checks the handwritten values against each other. The plugin keeps each corner at the panel frequency (the published position) and takes the **shape** from the circuit; each `circuit` entry in the reference file is the circuit's attenuation one octave beyond that position's own corner, compared with the engine's one octave beyond the panel frequency, within 1.5 dB.

## What is not derived

- **Coil losses and the source and load impedances.** The data sheet says 500 to 600 ohms; the model uses 500 ohms both ways and ideal coils. Real coils lose a little in the pass band (the sheet says "insertion loss: zero") and round the corner.
- **Each corner's exact frequency.** The plugin uses the panel frequency; the circuit's own corner differs by up to 9 %.
- **The data sheet's attenuation curves.** They are printed graphs, not figures, and were not read off; they show curves of about 40 dB reached about two octaves beyond the corner, which agrees with 18 dB per octave but is not a measurement of one.
- **The Mid Shaper (MEQ-5).** The only drawing of its filter sections is a reverse-engineered one that its author says he never built, and builders report the real unit differs. It is left as it is.
- Component tolerance, and a comparison with a real unit.
