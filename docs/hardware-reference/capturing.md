# Capturing a real unit

How to measure a real unit so the plugin's tests can compare against it (audio-plugins#397). No unit has been captured yet; this is the procedure for when one is on the bench. Add the result to the plugin's file in `shared/reference-measurements/` as `"kind": "capture"`.

## What you need

- The unit, warmed up for 30 minutes, with its serial number and, if known, its revision and the date of its last service.
- An audio interface with line inputs and outputs, at 96 kHz, calibrated so that **0 dBu = -18 dBFS** (play a 1 kHz sine at -18 dBFS out, adjust until the unit's input reads 0 dBu on a meter, or use the interface's published alignment).
- A loop-back cable, to measure the interface alone first and subtract it.
- Plain test signals, played from a file (generate them at 96 kHz, 24-bit):
  - **Steps:** 1 kHz sine, 2 s at -40 dBFS, then 2 s at the level stated in the entry, then 4 s at -40 dBFS again.
  - **Sweeps:** a sine sweep from 10 Hz to 40 kHz, 20 s, at -18 dBFS; or stepped sines at the frequencies you want.
  - **Static curve:** 1 kHz sine, 3 s at each level from -40 to +10 dBFS in 2 dB steps.

## What to measure

| Quantity | How | Write down |
|---|---|---|
| `attack_to_63_percent_ms` | From the step recording: the gain (output level minus input level, per cycle) against time; the time from the step until the reduction has covered 63 % of the way to its settled value | The control settings, the step level, the result |
| `release_to_50_percent_ms`, `release_to_63_percent_ms` | The same, after the step down: the time until the reduction has fallen by 50 % or 63 % | As above, plus how long the loud part lasted |
| `settled_ratio` | From the static curve: the slope of output against input between two levels well above the threshold; ratio = 1 / slope | The two levels used |
| `full_gain_db`, `band_full_gain_db` | From the sweep: the largest boost or cut with the control fully turned, at the frequency the entry names | The switch positions |
| `filter_slope_db_per_octave` | From the sweep: the drop between two and three octaves past the corner | The corner setting |

Measure each setting three times and use the middle result. Subtract the interface's own loop-back response from frequency responses.

## Adding it

```json
{
  "unit": "Teletronix LA-2A",
  "id": "attack-capture-1",
  "kind": "capture",
  "serial": "LA2A-12345",
  "date": "2027-01-15",
  "quantity": "attack_to_63_percent_ms",
  "conditions": { "model": "silver", "peakReduction": 50, "levelDb": -6 },
  "units": "ms",
  "source": "Songsmith bench capture",
  "url": "https://github.com/tonygward/audio-plugins/issues/<the issue with the raw recordings>",
  "statement": "Three captures: 9.1, 9.4 and 9.8 ms",
  "value": 9.4,
  "tolerance": 1.5
}
```

Put the raw recordings and your notes in a GitHub issue (not in the repository; they are large) and link it in `url`. Choose the tolerance from the spread of your three captures and the unit-to-unit spread you expect, and say why in `note`. Then run the plugin's tests: if the plugin can measure that quantity, the comparison runs straight away; if it cannot, the test fails and names the quantity to add to the plugin's `ReferenceTests.cpp`.
