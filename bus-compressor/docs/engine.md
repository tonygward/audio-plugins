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
| Auto release | **new sessions (audio-plugins#410): the console's two-stage timing network**, see below. **Sessions saved before version 4: the earlier law:** quick (0.1 s) after a short hit; slows towards 1.2 s as the compressor has been working harder for longer (a held reduction of 6 dB or more is the slowest) | `Auto release`, `Auto release as the console's network` |
| Latency | none with Oversampling Off (the default), and no look-ahead, so a very fast peak can pass before the attack acts, as on the hardware. At 2× or 4× the half-band filters add a few samples, reported to the host | `Identity` (host latency), `audio-plugins#393: Oversampling` |
| Oversampling (audio-plugins#393) | Off, 2× or 4×: JUCE half-band polyphase IIR stages; the detector and gain run at the higher rate; Bypass is delayed to line up | `audio-plugins#393: Oversampling` |
| Dither (audio-plugins#393) | Off, 16-bit or 24-bit TPDF, shared with the Maximiser and Optical Leveller, last before Bypass | `audio-plugins#393: Dither and Oversampling` |
| Set Levels (audio-plugins#393) | replays the captured input through this engine with the Ratio, Attack and Release in use, and bisects the Threshold (0.5 steps) for the target average gain reduction over the blocks above -60 dBFS, after the first 0.25 s | `audio-plugins#393: Set Levels finds the Threshold` |
| Sidechain filter | not modelled | none |
| Colour from the console's circuits | not modelled | none |

## Detector, stereo linking and release in one place

- **Detector:** one detector for both channels. It follows the louder channel's peak, so the stereo image holds. A damaged sample (not a number or infinite) is ignored by the detector.
- **Stereo linking:** fully linked. Both channels always get the same gain. A test feeds a loud left and a quiet right channel and checks the balance between them does not change.
- **Release:** a fixed release lets the reduction go in the stated time. Auto, in a session saved before version 4, chooses the time from how hard and how long the compressor has been working, using a slow memory of the reduction (1.5 s); in a new session it follows the console's own network (below).

## Auto release as the console's network (BUS-02, audio-plugins#410)

| | |
|---|---|
| **Published** | The Auto position exists and releases "following the programme" (Universal Audio, Waves). The fixed steps 0.1, 0.3, 0.6 and 1.2 s are the panel's |
| **Derived** | From SSL drawing 82E27 (values read by Claude, not yet checked by a person: `docs/hardware-reference/circuits/ssl-g-bus`): Auto is C1 0.47 µF with R7 91 kΩ across it, in series with C2 6.8 µF with R8 750 kΩ across it, from the control voltage's node to ground, with R13 3.3 MΩ also on the node. The gain cell is decibel-linear, so the node's voltage is the gain reduction and the behaviour is the same at any depth. A short push charges mostly the small capacitor, which lets go with a 42 ms time constant; a long push charges the large one, whose charge lasts seconds (the slow time constant is 4.2 s). The engine keeps the voltage on C1 as a second state (`autoV1`), updated about 3000 times a second from the reduction, and sets the release rate from it (`autoNetworkRate`) |
| **Songsmith choice** | The node follows the engine's own reduction and attack (the attack resistors are not loaded into the model); the fixed steps still use each label as a time constant (the drawing's own time constants for them are 0.08, 0.12, 0.23 and 0.41 s, so the labels are closer to the time to let go about 95 %); the knee widths; the dbx 202's colour |
| **Not derived** | Whether the real unit's Auto is as slow as the passive network. Its tail (nine tenths gone only after about 9 s) is far slower than the dual 0.1 s and 1.2 s often quoted for Auto, and parts of the circuit are not modelled. **No comparison with a real unit has been made.** The earlier law is kept for sessions saved before |
| **Tests** | eight `circuit` figures in `shared/reference-measurements/bus-compressor.json` (`auto-release-*`, measured by `auto_release_seconds`: half and nine tenths gone after holds of 0.1, 0.5, 2 and 10 s, within 6 % of the network); `BusAutoNetworkTests` (the two time constants, quick after a short push and slow after a long one, the same at any depth, three sample rates, the fixed steps bit-identical with the setting on or off, block size, both channels, silence, damaged input); "audio-plugins#410: new sessions use the console's Auto release network" (old sessions bit-identical) |

The voicing is saved as the property `autoReleaseVoicing` (not a parameter, no control on screen; `stateVersion` 4). A session saved before keeps the earlier Auto law, bit for bit; a new instance has the network.

## Other checks

- Block-size independence, so the host's buffer size never changes the sound.
- Every setting combination with damaged input stays finite and goes silent in silence.
- Make-up Gain changes are smoothed over 20 ms.
- Every factory starting point is level-matched at a peak level of -12 dBFS (within 1 dB).
