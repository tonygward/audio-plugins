# Songsmith Bus Compressor: engine reference

What the engine does, which parts follow published hardware behaviour, which are Songsmith design choices, and the test that checks each. The engine is `Source/BusEngine.h`; the tests are in `Tests/EngineTests.cpp`.

## Hardware reference

The reference is the stereo bus compressor on the SSL 4000 G series console, as described in the manufacturers' published material and reviews (for example [Universal Audio's SSL 4000 G Bus Compressor manual](https://help.uaudio.com/hc/en-us/articles/30847649785748-SSL-4000-G-Bus-Compressor-Manual) and [Solid State Logic's 500 series G Comp user guide](https://www.solidstatelogic.com/assets/uploads/downloads/SSL_500_Series_G_Comp_Module_User_Guide.pdf)). Songsmith Bus Compressor is an original design, not a copy, and is not affiliated with or endorsed by Solid State Logic.

**Source status.** The Universal Audio page refused automated access when this was written and again on 29 November 2026, so the figures come from summaries of it, Waves' guide, reviews and the 500 series manual ([docs/hardware-reference/sources.md](../../docs/hardware-reference/sources.md)). Published figures differ a little from one SSL product to another (the 500 series module's Threshold is ±20 dB). The reference tests compare this engine with them: `Tests/ReferenceTests.cpp` and `shared/reference-measurements/bus-compressor.json`.

**audio-plugins#397.** Since 0.5.93 the engine is a feedback design (it was feed-forward), the Threshold goes to +15, and the knee widens at lower ratios. No setting moved, so older sessions need no migration, but they sound different: the gain reacts faster above the threshold, and 2:1 starts compressing a little lower.

## Published behaviour used as targets

| Behaviour | Value | Test |
|---|---|---|
| Ratio steps | 2:1, 4:1, 10:1 | `The published steps` |
| Attack steps | 0.1, 0.3, 1, 3, 10, 30 ms | `The published steps` |
| Release steps | 0.1, 0.3, 0.6, 1.2 s, and Auto | `The published steps` |
| Stereo linked, one gain for both channels | yes | `Stereo linking` |
| A feedback design: the side chain listens after the gain cell (audio-plugins#397; it was feed-forward) | yes | `Attack (audio-plugins#397, feedback)`, `The static curve` |
| Threshold -15 to +15 (audio-plugins#397; it stopped at +10) | yes | `The published steps`, reference `threshold-top` |
| Make-up Gain 0 to +15 dB | yes | `Make-up Gain adds exactly its amount`, reference `make-up-top` |
| As Ratio is decreased, the effective threshold is lowered | yes | `The static curve`, reference `lower-ratio-lower-threshold` |
| A gain reduction meter | yes | `The meter reading` |

## Songsmith design choices

These are not measurements of any unit. Each is chosen to behave sensibly and is checked by a test.

| Choice | Value | Test |
|---|---|---|
| The Threshold dial's scale: 0 at -18 dBFS (the suite's reference level), so -15 to +15 is -33 to -3 dBFS | -33 to -3 dBFS | `The static curve` |
| Make-up Gain range | 0 to 15 dB | `Make-up Gain adds exactly its amount` |
| Detector | the louder channel's input peak, rising at once and letting go over 10 ms; the loop works on that peak times the gain, the output's own peak | `A steady signal settles on the static curve` |
| The loop | the side chain's slope is (Ratio - 1) on the output level, which settles at the published ratio; each sample's reduction is solved exactly (closed form), so there is no one-sample delay and no ringing | `The static curve` (the loop settles where the side chain asks) |
| Knee | a smooth knee on the side chain, 8 dB at 2:1, 4 dB at 4:1 and 2 dB at 10:1, so compression starts lower at lower ratios | `The static curve` |
| Attack and release | the published times are the side chain's own. Above the threshold the loop moves the gain faster, by about the Ratio (3 ms at 4:1 covers 63 % in 0.75 ms), as in any feedback compressor; below it the release is the published time | `Attack`, `Release` |
| Auto release | quick (0.1 s) after a short hit; slows towards 1.2 s as the compressor has been working harder for longer (a held reduction of 6 dB or more is the slowest) | `Auto release` |
| Latency | none with Oversampling Off (the default), and no look-ahead, so a very fast peak can pass before the attack acts, as on the hardware. At 2× or 4× the half-band filters add a few samples, reported to the host | `Identity` (host latency), `audio-plugins#393: Oversampling` |
| Oversampling (audio-plugins#393) | Off, 2× or 4×: JUCE half-band polyphase IIR stages; the detector and gain run at the higher rate; Bypass is delayed to line up | `audio-plugins#393: Oversampling` |
| Dither (audio-plugins#393) | Off, 16-bit or 24-bit TPDF, shared with the Maximiser and Optical Leveller, last before Bypass | `audio-plugins#393: Dither and Oversampling` |
| Set Levels (audio-plugins#393) | replays the captured input through this engine with the Ratio, Attack and Release in use, and bisects the Threshold (0.5 steps) for the target average gain reduction over the blocks above -60 dBFS, after the first 0.25 s | `audio-plugins#393: Set Levels finds the Threshold` |
| Sidechain filter | not modelled | none |
| Colour from the console's circuits | not modelled | none |

## Detector, stereo linking and release in one place

- **Detector:** one detector for both channels. It follows the louder channel's peak, so the stereo image holds. A damaged sample (not a number or infinite) is ignored by the detector.
- **Stereo linking:** fully linked. Both channels always get the same gain. A test feeds a loud left and a quiet right channel and checks the balance between them does not change.
- **Release:** a fixed release lets the reduction go in the stated time. Auto chooses the time from how hard and how long the compressor has been working, using a slow memory of the reduction (1.5 s).

## Other checks

- Block-size independence, so the host's buffer size never changes the sound.
- Every setting combination with damaged input stays finite and goes silent in silence.
- Make-up Gain changes are smoothed over 20 ms.
- Every factory starting point is level-matched at a peak level of -12 dBFS (within 1 dB).
