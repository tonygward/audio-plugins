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
- **Side chain.** Sessions saved before version 6 (and Solid State) use a **feed-forward** detector that listens to the input, a simplification. New sessions use the LA-2A's own side chain, below.
- **The cell's memory.** A slow average of the reduction (it fills over about 3 seconds and fades over about 8) sets how the reduction is shared between the two parts and how slowly the slow part lets go: after a short signal 90 % of the reduction is in the quick part, with a full memory 25 %. This is what makes a long, hard signal let go slowly. Tests: `The memory builds while the reduction is held and fades afterwards`, `Release depends on the programme`.
- **Level-matched starting points** at -18 dBFS. Test: `Every factory starting point is level-matched at -18 dBFS`.

## The LA-2A's side chain (audio-plugins#409)

The 1966 Teletronix schematic (S-1014-1J) and manual settle where the side chain listens. It is fed **from the input**, but from the junction of R6 (68 kΩ) and R7 (2.7 kΩ) **inside the optical attenuator** (input transformer, R6, tap, R7, then the cell in parallel with the 100 kΩ Gain control). So the cell's own attenuation pulls the tap down: a partial feedback loop, which is why the manual can call it both input-fed and "feed-back style". The values were read from the scan and are listed in [docs/hardware-reference/circuits/la2a](../../docs/hardware-reference/circuits/la2a/README.md) for a person to check.

| What the circuit gives | Figure |
|---|---|
| The tap's drive falls, with the cell holding back 10, 20, 30, 40 dB | 8.9, 16.1, 20.6, 22.8 dB; the floor, which R7 and R6 set on their own, is 24.0 dB |

How the engine uses it, for new sessions (version 6, the Silver and Grey models; Solid State is the LA-3A, a different circuit, and ignores it): the detector's level is lowered by that drop at the reduction the cell is holding now (`sideChainDropDb`), and the gain computer is steeper by exactly the amount that makes the unit as a whole follow the **published static curve** again (3 to 1 in Compress, infinity to 1 in Limit, the same thresholds and knees). The loop changes **timing**, not the static levels: the loop speeds the cell up, so the intrinsic attack and the quick release are stretched (`circuitAttackScale` 2.19, `circuitQuickReleaseScale` 1.02) so the published attack (9.7 ms) and half release (60.2 ms) are measured at the same reference conditions as before. At other depths the attack differs a little (12.8 ms at -20 dBFS and 10.3 ms at 0 dBFS with Peak Reduction at 50, against 11.3 and 9.5 ms in the feed-forward engine): timing depends on how hard the unit is pushed, as on the unit. The factory starting points stay level-matched.

| Behaviour | Published | Derived from the circuit | Songsmith choice | Test |
|---|---|---|---|---|
| Where the side chain listens | the manual and drawing | the tap between R6 and R7 | | the reference figures `side-chain-drop-*` |
| How far the tap's drive falls with reduction | | yes (the table above) | | `The side chain's drive falls as the cell darkens`, `test/la2a-circuit.test.mjs` |
| The static curve (3 to 1, infinity to 1) | UA | | kept as before by construction | `The unit as a whole still follows the published static curve` |
| Attack 10 ms, half release 60 ms | UA | | the two intrinsic times | `The published attack and release hold with the loop closed` |
| The size of the loop's effect on timing | | follows from the divider and the static curve | the cell's intrinsic times and memory | measured, logged in `OpticalSideChainTests` |

Saved sessions: stateVersion 6 stores the voicing as the property `sideChainVoicing` ("circuit" or "classic"). A session saved before version 6 loads "classic" and sounds exactly as it did; a new instance uses "circuit". There is no control on screen and no new parameter. Tests: `audio-plugins#409: new sessions use the LA-2A's side chain...` in `OpticalLevellerTests.cpp`.

**Not modelled.** The brightness of the electroluminescent panel against frequency (no figures published). The cell itself: the T4A has no datasheet, so the two-part cell with a memory stays a Songsmith model matched to the published attack and release. The control amplifier's gain.

## The Limit response control (audio-plugins#421)

The rear "LIM. RESP. ADJ." control of the LA-2A is R37 (0 to 1 MOhm) with C12 (.001 uF) across it, in series with the Peak Reduction control R2 (100 kOhm) on the way to the control amplifier. The network's response is R2 / (R2 + Z) with Z = R37 / (1 + s R37 C12), which is (1 + s tau) / ((1 + k) + s tau), tau = R37 C12 and k = R37 / R2: one zero and one pole. At R37 = 0 it is flat. At 1 MOhm the zero is at 159 Hz and the pole at 1.75 kHz, so the side chain hears 19.4 dB less at 100 Hz, 6.0 dB less at 1 kHz and 0.06 dB less at 15 kHz: the highs are turned down more than the lows, and the low frequencies need more level before the unit reacts.

| | |
|---|---|
| **Published** | The circuit values (read from the 1966 schematic, not yet checked by a person) and the manual's words: flat gives "equal gain reduction on all frequencies"; the largest setting gives "approximately 10 dB more reduction at 15 KC than at frequencies below 1 KC". The Inova manual says it is "usually set to a flat frequency response". |
| **Derived** | The filter: one first-order section on the detector's input, from the formula above (`limitResponseDb`), implemented as a bilinear section matched at its pole. The engine's response is within 0.05 dB of the circuit's at 100 Hz, 1 kHz and 15 kHz at 1 MOhm, and the test also checks 5 kHz and four other settings at 44.1, 48 and 96 kHz. |
| **Songsmith choice** | The parameter's name, **Limit Response**, its 0 to 100 % range as the share of 1 MOhm (the taper is not published, so a straight share of the resistance), flat by default, and where it sits (under Peak Reduction, which it shapes). The brightness of the original's light panel against frequency is not modelled (no figures). |
| **Tests** | "The filter follows the circuit's response at several settings, at every sample rate"; three `circuit` figures in `shared/reference-measurements/optical-leveller.json` (`limit-response-*`, measured by `limit_response_db`); "Flat is bit-identical"; "At its largest the unit turns the highs down more than the lows"; Solid State ignores it; block size, stereo link, silence and damaged input. |

It sits only on the detector's input, so the audio is never filtered. Flat skips the filter entirely, so a session that never touches it is bit-identical to before. **Solid State** (the LA-3A, a different circuit) ignores it. Because the control lowers the low frequencies' drive, Peak Reduction needs to be turned up to get the same amount of levelling on bass-heavy sound; that is how the original behaves. Set Levels measures with the control as it is set.

## Models

Since songsmithstudio#22 there are three models, chosen with the buttons in the Model row (parameter `model`, version 4, Silver by default). Only the timing of the cell and the soft knee change between them. The ratios, the two-stage release, the memory and the threshold stay the same. Code: `voicingFor()` in `OpticalEngine.h`. Test: `Models (songsmithstudio#22)` in `EngineTests.cpp`, which measures each attack at 44.1, 48 and 96 kHz.

| Model | Inspired by | Attack to 63 % (measured) | Compress knee | Published or Songsmith |
|---|---|---|---|---|
| Silver (default) | the later silver-faced LA-2A | 9.7 ms | 10 dB | Published: the LA-2A's 10 ms attack and its release (above). Exactly the engine before models existed, so older sessions are bit-identical. |
| Grey | the earlier grey-faced LA-2A | 15.0 ms | 14 dB (Limit 6 dB) | Songsmith choice. The grey unit is described as a little slower than the silver, but no figures are published. |
| Solid State | the LA-3A, a solid-state optical leveller | 0.34 ms | 6 dB | Published: the original UREI catalogue's attack, "less than 250 microseconds to 0.5 milliseconds depending on program material", and its release of 0.5 to 5 s ([UREI LA-3A catalogue](https://www.steampoweredradio.com/pdf/urei/catalogs/UREI%20Model%20LA-3A%20Leveling%20Amplifier%20Catalog.pdf)). audio-plugins#397: it was 1.3 ms, from a later reissue manual's "1.5 ms or less". The firmer knee is a Songsmith choice. |

The side chain above applies to Silver and Grey. None of these models the valves, the transformers or the solid-state amplifier's sound, so they are not emulations of any unit.

## Reference tests (audio-plugins#397)

`Tests/ReferenceTests.cpp` measures the attack, the release to half and both ratios on this engine and compares them with `shared/reference-measurements/optical-leveller.json` (see [docs/hardware-reference](../../docs/hardware-reference/README.md)). Measured: attack 9.7 ms (LA-2A 10 ms), half release 60.5 ms (about 60 ms), Compress 3.0 to 1 (about 3), Limit over 1000 to 1 (about infinity), Solid State attack 0.34 ms (0.25 to 0.5 ms).

Older sessions need no migration: no setting moved. A session that used Limit, or Solid State, sounds firmer, or acts sooner, than before.

## What is not modelled

Valve and transformer colour, noise, the Emphasis control of other models, the Stereo Link switch, and the unit's component tolerances. The engine is deliberately clean so the levelling can be judged by itself.

## Robustness checks

Block-size independence (bit-identical from 1 to 1000 samples per block), sample rates of 44.1, 48 and 96 kHz agreeing, silence staying silent, infinity and NaN input not poisoning the detector, huge input staying finite, and out-of-range settings being clamped.
