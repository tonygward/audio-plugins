# Circuit sources for HW-01 (step 1)

Step 1 of [HW-01](https://github.com/tonygward/audio-plugins/issues/404): what free circuit information exists for each hardware-inspired plugin, whether it is good enough to replace a Songsmith guess with a figure derived from the circuit, and the follow-up tasks. It extends [`docs/hardware-reference/sources.md`](../../../docs/hardware-reference/sources.md), which lists the published specifications; this page lists schematics, datasheets, valve models and modelling papers.

Schematics, manuals and datasheets are cited by link only. They are their owners' copyright and are not copied into this repository. The netlists and fitting scripts we write ourselves go in [`circuits/`](circuits/).

## How each source was read

The same scheme as `sources.md`, with one more status, because this pass was made without web access:

- **Read:** read in full.
- **Summary:** only a summary or an excerpt was seen; check it against the document itself.
- **Blocked:** the page refused automated access.
- **To check:** a source known to exist from earlier reading, not opened for this page. The link and what it gives must be confirmed before a figure is taken from it. Every entry below is **To check** for that reason; nothing here has been used as a reference figure yet.

## The new kind of figure: `circuit`

A `circuit` figure is a value derived by simulating a published schematic. It sits between `published` (printed by the manufacturer) and `capture` (measured on a unit by us). It is labelled as a simulation of the circuit, never as a measurement of a unit. The shared loader, `shared/Tests/SongsmithReference.h`, accepts it and requires two extra fields:

```json
{
  "kind": "circuit",
  "source": "Pultec EQP-1A schematic (the drawing, its revision and where it was found)",
  "url": "https://...",
  "simulator": "LTspice 24.0, AC analysis, 20 Hz to 20 kHz, 200 points per decade",
  "netlist": "shared/docs/hardware-reference/circuits/eqp-1a/eqp-1a-low-band.cir",
  "conditions": { "lowFrequency": 60, "lowBoost": 5, "lowCut": 5 },
  "value": 3.2,
  "tolerance": 0.5,
  "note": "Valves replaced by ideal gain stages; source and load impedances 600 ohms."
}
```

The printed line reads `REFERENCE [circuit] ...: measured X, the simulated circuit Y ± Z`. No `circuit` figure exists yet: each plugin step (2 to 5) adds its own with the netlist that produced it.

## General tools (every step)

| Source | Status | What it gives |
|---|---|---|
| [LTspice, Analog Devices](https://www.analog.com/en/resources/design-tools-and-calculators/ltspice-simulator.html) | To check | Free SPICE simulator; AC, transient and distortion (`.four`) analyses. The netlists in `circuits/` are written for it. |
| [ngspice](https://ngspice.sourceforge.io/) | To check | Free, scriptable alternative, so CI or a contributor without Windows can reproduce a figure from the command line. |
| [Norman Koren, improved valve models for SPICE](https://www.normankoren.com/Audio/Tubemodspice_article.html) | To check | Free triode and pentode models (12AX7, 12AU7, 12BH7 and others) fitted to datasheet curves. The standard free starting point for valve colour. |
| Kurt James Werner, *Virtual Analog Modeling of Audio Circuitry Using Wave Digital Filters*, PhD thesis, Stanford CCRMA, 2016 | To check | Methods for turning passive networks with valves and transformers into real-time models; useful if a simulated curve has to be reproduced exactly rather than fitted. |
| Proceedings of the DAFx conference ([dafx.de](https://www.dafx.de/)) | To check | Open papers on virtual analogue modelling of EQs, optical cells, VCAs and transformers. Search terms are listed under each unit. |

## Pultec EQP-1A, MEQ-5 and HLF-3C (step 2, Passive EQ)

| Source | Status | What it gives |
|---|---|---|
| Pulse Techniques EQP-1A schematic, the original drawing (widely reposted; also in some reissue manuals) | To check | The passive network: inductor, capacitor and resistor values for each frequency switch position, the boost and attenuation potentiometers, the Bandwidth control, and the 12AX7 / 12AU7 make-up stage. Enough to simulate the boost-and-cut curve. |
| [Gyraf Audio, Pultec-style EQ DIY project](http://www.gyraf.dk/gy_pd/pultec/pultec.htm) | To check | A redrawn EQP-1A-style network with component values and build notes from a well-known DIY designer. A cross-check on values that are hard to read on the original drawing. |
| [GroupDIY forum](https://groupdiy.com/) threads on EQP-1A, MEQ-5 and HLF-3C clones | To check | Redrawn schematics, inductor values and builders' measured curves. Builders' curves are one unit each: useful as a sanity check, not as reference figures. |
| MEQ-5 and HLF-3C schematics (original drawings, reposted on DIY sites) | To check | The MEQ-5's peak and dip networks and the HLF-3C's filter sections. Less widely reposted than the EQP-1A. |
| Datasheets of the original inductors | Not expected | The custom inductors' Q and losses are rarely published; they shape the bandwidth of the peaks. |
| DAFx and AES papers: search "Pultec", "passive equaliser", "EQP-1A wave digital filter" | To check | Possible published analyses of the boost-and-cut interaction. |

**Is it good enough?** Yes for the main gap. With the EQP-1A schematic the low-band boost and cut networks can be simulated at every frequency position and boost / cut setting, which replaces two guesses: the "cut corner 3 times above the boost" relationship and the Bandwidth's "Q 3 to 0.35" mapping (`pultec-eq/docs/reference.md`). It also gives the real band interaction, because the bands share one network.

**What would still be a guess:**
- The inductors' losses (their Q), unless a builder's measured value is found: they set how sharp the high boost is at Bandwidth 0. A fitted value, documented as such.
- The source and load impedances the network sees: the simulation will state them (600 ohms is the usual assumption).
- The valve stage's colour and level: a free valve model gives the shape, but the operating point depends on the exact valve and supply, so it is approximate.
- The MEQ-5 and HLF-3C, if their drawings cannot be read with confidence: they stay Songsmith designs and the docs say so.

## Teletronix LA-2A and UREI LA-3A (step 3, Optical Leveller)

| Source | Status | What it gives |
|---|---|---|
| Teletronix / Universal Audio LA-2A schematic (in the reissue manual and widely reposted) | To check | Where the side chain is taken from, the side chain amplifier (12BH7 driving the T4's panel), its coupling capacitors and so its frequency response, and the 12AX7 / 6P1 audio path and output transformer. |
| UREI / UA LA-3A schematic | To check | The solid-state side chain and audio path, for the Solid State model. |
| [GroupDIY forum](https://groupdiy.com/) LA-2A and LA-3A clone threads | To check | Redrawn schematics; builders' notes on T4 substitutes. |
| Excelitas (formerly PerkinElmer) VTL5C series datasheets, for example VTL5C3 and VTL5C4 | To check | Response and decay times and resistance against LED current for commercial light-dependent-resistor cells. Not the T4, which uses an electroluminescent panel, but the same photoresistor family: a check on the shape of the attack and the two-stage release. |
| Silonex NSL-32 datasheet | To check | Another LED / photoresistor cell, as a second point for the decay curve. |
| Free valve models for 12AX7, 12BH7 and 6P1 / 6AQ5 (Koren, above) | To check | Valve colour of the gain and output stages. |
| Transformer datasheets (UTC and modern equivalents) | Partly expected | Turns ratio and primary inductance; core saturation is rarely published, so it will be fitted. |
| DAFx and AES papers: search "LA-2A", "T4 optical cell", "electro-optical compressor model" | To check | Possible published models of the T4's memory effect. |

**The side chain question.** The sources already used disagree: Sound On Sound's WA-2A review says the side chain is drawn from the input, and other descriptions call the LA-2A a feedback design. The schematic settles this directly, so it is the first thing step 3 checks.

**Is it good enough?** Yes for the side chain's source and frequency response (a passive and valve network, straightforward to simulate). Partly for the cell: the VTL5C datasheets check the shape of the attack and release, not the T4's exact figures. Valve colour: yes, approximately, from free models.

**What would still be a guess:** the T4's own timing and its memory (the published 10 ms attack and 0.5 to 5 s release stay the reference); transformer saturation (fitted, documented as approximate); the Grey model's timing (no source).

## SSL G series bus compressor (step 4, Bus Compressor)

| Source | Status | What it gives |
|---|---|---|
| The G series bus compressor schematic, widely redrawn by DIY builders | To check | The side chain rectifier and timing network, including the Auto release's two time constants, the ratio and threshold networks, and the VCA's position (feedback). |
| [Gyraf Audio, SSL-style bus compressor DIY project](http://www.gyraf.dk/gy_pd/ssl/ssl.htm) | To check | A redrawn version with component values; the best-known free source. |
| [THAT Corporation, 2180 series VCA datasheet](https://www.thatcorp.com/) | To check | The gain cell's control law (6 mV/dB at room temperature) and its distortion; used in modern builds. The original console used an earlier dbx VCA; how close the two are should be noted. |
| [GroupDIY forum](https://groupdiy.com/) bus compressor clone threads | To check | Builders' notes on the Auto release and the knee. |

**Is it good enough?** Yes for the Auto release: it comes from resistor and capacitor values in the timing network, so a transient simulation gives the release after short and long bursts directly. Likely for the knee: the rectifier and log converter can be simulated, with the VCA from its datasheet.

**What would still be a guess:** console colour (the bus amplifiers around the compressor are not in the compressor's schematic); the original VCA's distortion if only the THAT datasheet is available.

## SSL 4000 E channel strip (step 5, Analog Desk)

| Source | Status | What it gives |
|---|---|---|
| SSL 4000 E channel module schematics: the dynamics card and the EQ card (the "black" 242 and "brown" 02 EQs), from service documentation reposted on DIY sites | To check | The compressor's automatic attack network, the gate, and each EQ band's network, so how the bandwidth changes with gain can be simulated. Exact document and card numbers to be confirmed when read. |
| [GroupDIY forum](https://groupdiy.com/) SSL E EQ and dynamics clone threads | To check | Redrawn EQ networks with values. |
| The VCA datasheet used by the dynamics card | To check | Control law, as for step 4. |

**Is it good enough?** Probably, if the dynamics card's drawing can be read: the automatic attack is a timing network whose behaviour depends on how fast the level rises, which a transient simulation shows directly, replacing the invented 3 to 30 ms law. The EQ's proportional width (bandwidth narrowing with gain) is a classic active-filter result and simulates well.

**What would still be a guess:** console colour (op-amps and transformers vary by console and year; any Drive replacement would be approximate); the E's precise gate behaviour if the drawing is unclear.

## Universal Audio / UREI 1176 (Analog Compressor, only if time allows)

| Source | Status | What it gives |
|---|---|---|
| UREI 1176LN schematics (Rev A to Rev H; the UA reissue manual includes one) | To check | The ratio and knee networks, the attack and release potentiometers (their tapers), and the differences between revisions behind the Rev A offset. |
| [Hairball Audio](https://www.hairballaudio.com/) Rev A and Rev D kit documentation | To check | Redrawn schematics with values for two revisions. |
| 2N5457 / 2N3819 FET datasheets | To check | The gain FET's spread; why ratios vary from unit to unit. |

**What would still be a guess:** the 1176AE and Lindell offsets: no free schematic of those products is known, so they stay Songsmith choices.

## Follow-up tasks

Each becomes its own GitHub issue, one at a time, with the four contract headings below. The IDs use each plugin's prefix; the number is the next free one, to be checked against the existing issues when they are raised.

### PEQ-next: Passive EQ curves from the EQP-1A schematic

**Objective.** The low boost and cut, their interaction and the Bandwidth control follow a simulation of the EQP-1A's published network, not Songsmith guesses, so the boost-and-cut trick behaves as people who know the unit expect.

**Scope.** Netlists of the EQP-1A low and high networks in `shared/docs/hardware-reference/circuits/eqp-1a/`; `circuit` figures in `shared/reference-measurements/` for the boost-and-cut curve at every low frequency and the Bandwidth's width at 0, 5 and 10; the engine fitted to them; MEQ-5 and HLF-3C only where their drawings can be read. Valve colour and the ~1.13 dB extra level are optional, as a new parameter that is off for older sessions. A `stateVersion` bump and migration if existing sessions would sound different.

**Acceptance criteria.** Each replaced guess is a `circuit` figure checked by `ReferenceTests.cpp`; `pultec-eq/docs/reference.md` says what is published, derived and still a guess; older sessions open and sound as before or move with a migration listed in the README; `CHANGELOG.md` notes under `## Unreleased`.

**Tests.** Frequency response against the simulation within ±0.5 dB from 20 Hz to 20 kHz at every switch position; an older-session test; the existing block-size, sample-rate, silence and damaged-input checks. Not yet verified in a DAW, and not compared with a real unit.

### OPT-next: Optical Leveller side chain and colour from the LA-2A schematic

**Objective.** The side chain is taken from where the LA-2A takes it and has its frequency response, so the leveller reacts to bass and treble as the unit does; optional valve and transformer colour.

**Scope.** Netlist of the side chain amplifier in `circuits/la-2a/`; `circuit` figures for the side chain's response; attack and release shape checked against VTL5C datasheets; colour as a new parameter, off for older sessions, oversampled where it would alias. The Grey model's timing stays a Songsmith choice.

**Acceptance criteria.** As above, in `optical-leveller/docs/engine.md`; the side chain source is stated with the schematic it comes from.

**Tests.** Attack and release with tones at 100 Hz, 1 kHz and 5 kHz; harmonic distortion with colour on; an older-session test; the existing checks.

### BUS-next: Bus Compressor Auto release and knee from the G series circuit

**Objective.** Auto release follows the circuit's two-stage timing network instead of the Songsmith law.

**Scope.** Netlist of the side chain timing network in `circuits/g-bus/`; `circuit` figures for the release after short and long bursts at several levels; the knee from the rectifier and the VCA datasheet. Console colour optional and off for older sessions.

**Acceptance criteria.** As above, in `bus-compressor/README.md` and the engine notes.

**Tests.** Auto release against the simulated curves for 50 ms, 500 ms and 5 s bursts at two levels; an older-session test; the existing checks.

### DESK-next: Analog Desk automatic attack and EQ width from the E channel circuits

**Objective.** The compressor's automatic attack and each EQ band's width against gain follow the E channel's circuits instead of the invented 3 to 30 ms law.

**Scope.** Netlists in `circuits/ssl-e/`; `circuit` figures for the automatic attack at several rise times and the bands' width at several gains. Console colour optional and off for older sessions.

**Acceptance criteria.** As above, in `analog-desk/README.md` and the engine notes.

**Tests.** Automatic attack against the simulated curves at several levels and durations; band width at ±6, ±12 and ±18 dB; an older-session test; the existing checks.

## What this step changes

Nothing that anyone hears. It adds this page, the [`circuits/`](circuits/) folder, and the `circuit` kind in the shared reference loader, which no measurement file uses yet.
