# Optical Leveller engine

The reference unit is the **Teletronix LA-2A Leveling Amplifier**, a valve-and-transformer levelling amplifier whose gain is controlled by a light-sensitive cell lit by the sound. Songsmith Optical Leveller is an original design inspired by it. It models how the optical cell behaves in time, not the valves or the transformers. This page says which behaviours are published, which are Songsmith design choices, and which test checks each.

The code is `optical-leveller/Source/OpticalEngine.h`. The tests are in `optical-leveller/Tests/EngineTests.cpp`.

## Signal path

```
input -> detector (smoothed power of the loudest channel, in dB)
      -> gain computer (Peak Reduction sets the threshold; Compress or Limit sets ratio and knee)
      -> optical cell: a quick part and a slow part
      -> one gain for every channel, then Gain
```

No latency, no look-ahead, no oversampling. The engine does not allocate, lock or log while processing.

## Published behaviour, used as targets

Source: Universal Audio's Teletronix LA-2A specification ([help.uaudio.com](https://help.uaudio.com/hc/en-us/articles/206356233-Teletronix-LA-2A-Classic-Leveling-Amplifier)) and its article quoting the original manual ([uaudio.com webzine, June 2003](https://www.uaudio.com/webzine/2003/june/text/content4.html)).

| Behaviour | Published | Songsmith | Measured | Test |
|---|---|---|---|---|
| Attack | 10 ms, programme dependent | cell time constant 8.5 ms plus a 2 ms detector, so 63 % in about 10 ms | 9.7 ms at 44.1, 48 and 96 kHz | `Attack: about 10 ms, as published` (accepts 6 to 16 ms) |
| Release, first half | about 0.06 s to 50 % | quick part time constant 69 ms | 60.5 ms at 44.1, 48 and 96 kHz (after a 0.3 s signal) | `Release after a short signal` (accepts 40 to 90 ms) |
| Release, the rest | 0.5 to 5 s to complete release, depending on how much reduction came before | slow part, 0.5 s (fresh) to 5 s (memory full) | 80 % clear after 0.18 s for a 0.3 s signal and 6.0 s for a 20 s signal at -6 dBFS | `Release depends on the programme` |

The older manual quoted in the 2003 article gives a wider range for the slow tail (1 to 15 seconds). Songsmith uses the current specification's 0.5 to 5 seconds. Neither range is a measurement of a particular unit, so treat the long tail as a design target.

## Songsmith design choices

These are not published as exact numbers, so they are Songsmith's choices, written down here so each can be tested and changed on purpose.

- **Peak Reduction** sets the threshold from -4 dBFS (0) to -40 dBFS (100), measured as RMS. `thresholdDb()` in the engine. Test: `The static curve`.
- **Compress** is 3 to 1 with a 10 dB soft knee, and **Limit** is infinity to 1 with a 4 dB soft knee (audio-plugins#397; it was 12 to 1), as Universal Audio publishes for the LA-2A ("approximately 3:1" and "approximately infinity:1"; Sound On Sound gives Compress as 4 to 1). The original's ratio varies with the signal; the knees are Songsmith choices. Tests: `The static curve`, `Compress and Limit`, and the reference tests `compress-ratio` and `limit-ratio`.
- **One detector for both channels** (the louder of the two), and one gain for both, so the stereo image holds. Test: `Stereo: one gain for both channels`.
- **Feed-forward**: the detector listens to the input, not the output. The manual calls the original "a feed-back style compressor", which would change the feel at high settings; this is a simplification, and which point the real side chain is fed from is still to be read off the schematic (see "Side chain" below).
- **The cell's memory.** A slow average of the reduction (it fills over about 3 seconds and fades over about 8) sets how the reduction is shared between the two parts and how slowly the slow part lets go: after a short signal 90 % of the reduction is in the quick part, with a full memory 25 %. This is what makes a long, hard signal let go slowly. Tests: `The memory builds while the reduction is held and fades afterwards`, `Release depends on the programme`.
- **Level-matched starting points** at -18 dBFS. Test: `Every factory starting point is level-matched at -18 dBFS`.

## Side chain (audio-plugins#409, OPT-20, HW-01 step 3)

**Status: partly done. The schematic has not been read yet, so nothing here is "circuit-derived".**

| Question | Answer today | Status |
|---|---|---|
| Is the side chain fed from the input or the output? | The Teletronix manual calls the unit "a feed-back style compressor" (quoted in the task from the 1966 manual). The engine is still feed-forward: the detector listens to the input. | **Open.** A person has to read the feed point off the 1966 schematic scan first. Until then the engine does not claim either. No test checks it, and no `circuit` figure exists for it. |
| Does the side chain have a frequency response? | A new parameter **Side Chain** (`side_chain`, version 6) chooses **Flat** (the engine as it always was, the default, so older sessions are bit-identical) or **Frequency Weighted**: a first-order shelf in front of the detector, 0 dB at low frequencies and +6 dB from about 3 kHz (zero at 1.5 kHz, pole at 3 kHz). The audio itself is never filtered. | **Songsmith design choice.** UA says only that the cell's response is "programme and frequency dependent"; no corner frequencies are published, and these were not read off the schematic. Tests: `Side chain (audio-plugins#409)` in `EngineTests.cpp` (100 Hz, 1 kHz and 8 kHz at 44.1, 48 and 96 kHz: the weighting leaves 100 Hz alone, adds a little at 1 kHz and clearly more at 8 kHz; the attack stays near 10 ms at every frequency; block-size, silence and damaged-input checks) and `audio-plugins#409` in `OpticalLevellerTests.cpp` (older sessions). |
| Power-balanced vactrol cell (Najnudel et al., DAFx 2023) fitted to the VTL5C datasheets | **Not done.** The cell is still the two-part model above. | Open. Needs the paper's equations and the datasheet fit checked by a person. |
| Valve colour (12AX7 from Koren) and transformer saturation | **Not done.** The optional step was left out; the engine is still clean. | Open. |
| Grey model timing | Unchanged: a Songsmith choice, no source found. | Songsmith choice. |

Older sessions: no setting moved. A session saved before this opens with Side Chain on Flat and sounds the same, bit for bit (test `audio-plugins#409: Side Chain is Flat by default...`). Presets never change Side Chain.

Reference figures: no new entry was added to `shared/reference-measurements/optical-leveller.json`. The `circuit` kind already exists in the harness (`shared/Tests/SongsmithReference.h`), but a figure may only carry it after a person has checked the component values against the drawing, and that has not happened. The netlists and fitting scripts will go in `docs/hardware-reference/circuits/` when it does.

Nothing here is described as matching a real unit: none of it was measured on one, and none of it was compared with one.

## Models

Since songsmithstudio#22 there are three models, chosen with the buttons in the Model row (parameter `model`, version 4, Silver by default). Only the timing of the cell and the soft knee change between them. The ratios, the two-stage release, the memory and the threshold stay the same. Code: `voicingFor()` in `OpticalEngine.h`. Test: `Models (songsmithstudio#22)` in `EngineTests.cpp`, which measures each attack at 44.1, 48 and 96 kHz.

| Model | Inspired by | Attack to 63 % (measured) | Compress knee | Published or Songsmith |
|---|---|---|---|---|
| Silver (default) | the later silver-faced LA-2A | 9.7 ms | 10 dB | Published: the LA-2A's 10 ms attack and its release (above). Exactly the engine before models existed, so older sessions are bit-identical. |
| Grey | the earlier grey-faced LA-2A | 15.0 ms | 14 dB (Limit 6 dB) | Songsmith choice. The grey unit is described as a little slower than the silver, but no figures are published. |
| Solid State | the LA-3A, a solid-state optical leveller | 0.34 ms | 6 dB | Published: the original UREI catalogue's attack, "less than 250 microseconds to 0.5 milliseconds depending on program material", and its release of 0.5 to 5 s ([UREI LA-3A catalogue](https://www.steampoweredradio.com/pdf/urei/catalogs/UREI%20Model%20LA-3A%20Leveling%20Amplifier%20Catalog.pdf)). audio-plugins#397: it was 1.3 ms, from a later reissue manual's "1.5 ms or less". The firmer knee is a Songsmith choice. |

None of these models the valves, the transformers or the solid-state amplifier's sound, so they are not emulations of any unit.

## Reference tests (audio-plugins#397)

`Tests/ReferenceTests.cpp` measures the attack, the release to half and both ratios on this engine and compares them with `shared/reference-measurements/optical-leveller.json` (see [docs/hardware-reference](../../docs/hardware-reference/README.md)). Measured: attack 9.7 ms (LA-2A 10 ms), half release 60.5 ms (about 60 ms), Compress 3.0 to 1 (about 3), Limit over 1000 to 1 (about infinity), Solid State attack 0.34 ms (0.25 to 0.5 ms).

Older sessions need no migration: no setting moved. A session that used Limit, or Solid State, sounds firmer, or acts sooner, than before.

## What is not modelled

Valve and transformer colour (not yet; see "Side chain"), noise, the Emphasis control of other models, the Stereo Link switch, and the unit's component tolerances. The engine is deliberately clean so the levelling can be judged by itself.

## Robustness checks

Block-size independence (bit-identical from 1 to 1000 samples per block), sample rates of 44.1, 48 and 96 kHz agreeing, silence staying silent, infinity and NaN input not poisoning the detector, huge input staying finite, and out-of-range settings being clamped.
