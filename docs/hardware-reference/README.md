# Hardware reference

How the hardware-inspired plugins are checked against the real units (audio-plugins#397).

| File | What it is |
|---|---|
| [audit-0.5.92.html](audit-0.5.92.html) | The hardware audit of 0.5.92 (29 November 2026): each plugin against the published specifications of its hardware, and its test coverage. A snapshot; what changed because of it is below. |
| [sources.md](sources.md) | Every source used, what it gives and how well it could be read, including the circuit sources for simulating the units and whether they are enough ([HW-01](https://github.com/tonygward/audio-plugins/issues/404)) |
| [capturing.md](capturing.md) | How to measure a real unit and add the result |
| [`shared/reference-measurements/`](../../shared/reference-measurements) | The measurements the tests compare against, one file per plugin |

## What the reference tests do

Each hardware-inspired plugin's test executable has a `ReferenceTests.cpp`. It reads its file in `shared/reference-measurements/`, measures each quantity on the plugin's own engine under the stated conditions, and fails if the result is outside the unit's figure. Every comparison is printed, for example:

```
REFERENCE [published] Teletronix LA-2A / attack: measured 9.6623, the unit 10 ± 4 ms (Universal Audio, Teletronix LA-2A specification)
```

| Plugin | Unit | Figures checked |
|---|---|---:|
| Songsmith Analog Compressor | UREI / UA 1176LN, Rev D | 8 |
| Songsmith Optical Leveller | Teletronix LA-2A, UREI LA-3A | 10 (5 of them circuit figures) |
| Songsmith Passive EQ | Pultec EQP-1A, MEQ-5, HLF-3C | 79 (12 of them circuit figures) |
| Songsmith Bus Compressor | SSL G series bus compressor | 17 |
| Songsmith Analog Desk | SSL 4000 E channel strip | 38 |
| Songsmith Maximiser | Waves L1 | 2 |

## The three kinds of figure

- **published:** measured on real units by the manufacturer (or by a plugin maker who modelled the unit) and printed in a manual or specification: attack and release times, ratios, filter slopes, ranges. These are what the tests use today.
- **circuit:** derived by simulating a published schematic ([HW-01](https://github.com/tonygward/audio-plugins/issues/404)), not measured on a unit. It names the model that computes it (`model`, a script under [circuits/](circuits)), so it can be reproduced. The first are the EQP-1A's boost-and-cut dip and Bandwidth figures ([circuits/eqp1a](circuits/eqp1a/README.md)); then the LA-2A's side chain tap ([circuits/la2a](circuits/la2a/README.md)).
- **capture:** a measurement of a real unit made with [capturing.md](capturing.md), with the unit's serial number and the date. None exist yet: nobody on the project has had one of these units on a bench. When one is added, its test runs with no code change if the plugin can already measure that quantity, and fails until it can.

A figure from a source that could only be read as a summary is still used, and [sources.md](sources.md) says so.

## Known deviations

An entry may carry `knownDeviation`: the plugin does not match the unit yet, an issue says why, and the measurement is held in the range it has now so it cannot drift further. The test fails if the plugin starts to match, which is the signal to remove the entry.

None at present. The most recent, the Optical Leveller's side chain ([#409](https://github.com/tonygward/audio-plugins/issues/409)): new sessions run the LA-2A's own side chain, whose tap sits inside the attenuator ([circuits/la2a](circuits/la2a/README.md)). Before it, the Passive EQ's 11 circuit figures, were fixed in [#408](https://github.com/tonygward/audio-plugins/issues/408): new sessions run the Tone Shaper as the EQP-1A circuit ([circuits/eqp1a](circuits/eqp1a/README.md)). Before them, the Analog Compressor's 8, 12 and 20 to 1 (measured 7.2, 9.5 and 13.3), was fixed in [#398](https://github.com/tonygward/audio-plugins/issues/398): they now measure 8, 12 and 20.

## The file format

```json
{
  "title": "Teletronix LA-2A (Silver, Grey) and UREI LA-3A (Solid State)",
  "format": 1,
  "measurements": [
    {
      "unit": "Teletronix LA-2A",
      "id": "attack",
      "kind": "published",
      "quantity": "attack_to_63_percent_ms",
      "conditions": { "model": "silver", "peakReduction": 50, "levelDb": -6 },
      "units": "ms",
      "source": "Universal Audio, Teletronix LA-2A specification",
      "url": "https://help.uaudio.com/...",
      "statement": "Attack time: 10 milliseconds average",
      "value": 10,
      "tolerance": 4,
      "note": "Average, programme dependent; the tolerance covers that."
    }
  ]
}
```

- `value` and `tolerance`, or `min` and `max`, give the range the measurement must fall in.
- `statement` is the figure as the source states it (word for word where the source could be read in full).
- `quantity` names a measuring function in the plugin's `ReferenceTests.cpp`; `conditions` are its settings and test signal.
- A `capture` also needs `serial` and `date`.
- A `circuit` also needs `model`: the script under `docs/hardware-reference/circuits/` that computes it.
- `knownDeviation` (optional): `{ "issue": "<GitHub issue URL>", "min": ..., "max": ... }`.

## What changed because of the audit (audio-plugins#397)

- **Passive EQ:** Bandwidth turns as on the EQP-1A (0 sharp, 10 broad); the Mid Shaper has the MEQ-5's positions (dip 200 Hz to 7 kHz in eleven steps, high-mid 1.5 to 5 kHz up to 8 dB); the Frequency Filter has the HLF-3C's (low cut 50 Hz to 2 kHz, high cut 1.5 to 15 kHz); since PEQ-08 (#416) a new session's filters have the HLF-3C's own third-order shape, 18 dB per octave, derived from its hand-drawn schematic (`circuits/hlf3c`), and older sessions keep 12 dB per octave. The Mid Shaper's curves are still Songsmith choices: no trustworthy MEQ-5 drawing exists.
- **Bus Compressor:** a feedback design, as the SSL G is; Threshold -15 to +15; the knee is wider at lower ratios. Since BUS-02 (#410) a new session's Auto release follows the console's two-stage timing network from drawing 82E27 (`circuits/ssl-g-bus`): quick after a short push, seconds after a long one. Older sessions keep the earlier Auto law. The network's slow tail is far slower than the usually quoted 0.1 s and 1.2 s, and **has not been compared with a real unit**; the knee widths stay Songsmith choices.
- **Analog Desk:** the SSL E's ranges: EQ gain to ±16.5 dB (shelves) and ±18 dB (bells), mid Q 0.1 to 3.5 with the gain following Q, the compressor's ratio up to a limiter, an automatic attack with a 1 ms Fast Attack switch, thresholds in the console's range, ±18 dB trims, no gate Hold.
- **Optical Leveller:** Limit is infinity to 1, as published for the LA-2A; Solid State acts in 0.25 to 0.5 ms, as in the LA-3A's original catalogue.
- Saved sessions and presets move to the nearest equivalent setting; each plugin's README lists what moves.
