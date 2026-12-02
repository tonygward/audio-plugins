# Songsmith Passive EQ

A gentle tone equaliser inspired by the Pultec EQP-1A, by Songsmith Studio, built with JUCE and CMake. It is an original design, not a clone, and isn't affiliated with or endorsed by Pultec or Universal Audio. Every Songsmith plugin shares one version number: see the [changelog](../CHANGELOG.md).

![Songsmith Passive EQ with the Lead Vocal Air starting point](docs/images/editor-lead-vocal-air.png)

*A real screenshot at 200 %, rendered by the test executable (`PassiveEQTests --screenshot <file> --scale 2 --preset 2`). The curve is the response of the filters the sound actually goes through.*

![Songsmith Passive EQ with the Bass Weight starting point](docs/images/editor-bass-weight.png)

*The Bass Weight starting point: a low boost and a low cut at 30 Hz together.*

## Three modes

The **EQ Mode** buttons (one per mode since audio-plugins#401), in a row of their own under the title bar (outside the blue panel, as in the Songsmith Analog Compressor), chooses what the equaliser does. The graph, the output meters, the preset menu, Undo and Redo, Bypass and Processing Load stay the same; only the controls in the blue panel change.

| Mode | What it does | Controls |
|---|---|---|
| **Tone Shaper** (the default, and what every earlier session is) | Broad, gentle low and high shaping, inspired by the Pultec EQP-1A | Low frequency, Boost and Cut; High Boost frequency, Boost and Bandwidth; High Cut frequency and Cut |
| **Mid Shaper** | Broad midrange shaping, inspired by the Pultec MEQ-5 | Low-Mid Boost (200 Hz to 1 kHz, up to 10 dB), Mid Dip (200 Hz to 7 kHz in eleven steps, up to 10 dB) and High-Mid Boost (1.5 to 5 kHz, up to 8 dB), the MEQ-5's own positions |
| **Frequency Filter** | A high-pass and a low-pass filter, inspired by the Pultec HLF-3C | High-Pass: Off, 50, 80, 100, 150, 250, 500, 750 Hz, 1, 1.5 or 2 kHz. Low-Pass: Off, 1.5, 2, 3, 4, 5, 6, 8, 10, 12 or 15 kHz. The HLF-3C's own positions; in a new session each is a steep 18 dB per octave filter (12 dB per octave in a session saved before) |

Each mode keeps its own settings, so you can switch back and forth without losing anything. Changing the mode while sound plays is blended over 20 milliseconds, so it does not click. These are Songsmith designs inspired by the classic units, not measured copies, and the Mid Shaper and Frequency Filter steps are Songsmith choices (see [docs/reference.md](docs/reference.md)). **Sessions and presets saved before the modes existed open as Tone Shaper and sound exactly as they did.**

![Songsmith Passive EQ in Tone Shaper mode, with the EQ Mode buttons in their own row above the blue panel](docs/images/peq-04-tone-shaper.png)

![Songsmith Passive EQ in Mid Shaper mode](docs/images/peq-04-mid-shaper.png)

![Songsmith Passive EQ in Frequency Filter mode](docs/images/peq-04-frequency-filter.png)

*Real screenshots at 200 %, rendered by the test executable (`PassiveEQTests --screenshot <file> --scale 2 --preset 2`, `6` and `8`). The curve is the response of the filters the sound actually goes through.*

![The More Attack on a Soft-Sounding Part starting point in Mid Shaper mode](docs/images/peq-05-more-attack.png)

![The Telephone Voice or Guitar starting point in Frequency Filter mode](docs/images/peq-05-telephone-voice.png)

*Two of the nine PEQ-05 starting points, real screenshots at 100 % (`PassiveEQTests --screenshot <file> --preset 15` and `18`).*

## What Tone Shaper does

It lifts or lowers the low end and the high end in broad, gentle strokes. The controls are in three groups, each with its own frequency switch above its knobs:

- **Low** chooses a frequency (20, 30, 60 or 100 Hz). **Boost** adds weight below it. **Cut** turns the low end down a little higher up. Using both at the same frequency adds weight while keeping the low end tidy.
- **High Boost** chooses a frequency (3, 4, 5, 8, 10, 12 or 16 kHz). **Boost** lifts the top end around it, and **Bandwidth** sets how wide the lift is: 0 is sharp and 10 is broad, as on the original unit (audio-plugins#397; it used to turn the other way).
- **High Cut** chooses a frequency (5, 10 or 20 kHz). **Cut** turns everything above it down.

The curve at the top shows the combined effect, from 20 Hz to 20 kHz. The **Output** panel on the right holds the two tall meters, which show the output level of the left and right channels in dBFS, a compact **Output Trim** knob under them with its dB value (hover over it to see its name), and the **Auto Gain** button directly under that, all in one column (audio-plugins#376). Like the hardware it is modelled on, a boost makes the sound louder. If you want to judge the sound rather than the volume, switch on **Auto Gain**: it compares the loudness going in with the loudness coming out and corrects the difference by up to 12 dB either way. **Output Trim** is applied after it, so your own setting always has the last word. Both start at 0 dB and off, so a session saved before they existed sounds exactly as it did. If the CLIP warning lights, lower the boosts or the Output Trim. It measures sample peak, not true peak. Everything else is the same as the other Songsmith plugins: **Bypass** at the top right, **Undo** and **Redo**, a **Preset** menu, and **Processing Load** at the bottom left.

![Songsmith Passive EQ with the output meters showing a tone](docs/images/editor-lead-vocal-air.png)

*Real screenshot at 200 %, with a steady tone playing through it.*

A new instance does nothing: every amount starts at zero, and the sound passes through exactly as it came in.

## Matching the original units (audio-plugins#397)

| | Before (0.5.92) | After |
|---|---|---|
| Frequency Filter | ![before](docs/images/peq-397/before-filter.png) | ![after](docs/images/peq-397/after-filter.png) |
| Mid Shaper | ![before](docs/images/peq-397/before-mid.png) | ![after](docs/images/peq-397/after-mid.png) |

*Real screenshots rendered by the test executable (`--screenshot <file> --preset N`).*

- **Bandwidth** turns as on the EQP-1A: 0 is sharp and 10 is broad (it was the other way round).
- **Mid Shaper:** the MEQ-5's positions. Mid Dip has eleven, 200 Hz to 7 kHz (4 and 5 kHz in place of 4.5 kHz), and High-Mid Boost is 1.5, 2, 3, 4 and 5 kHz, up to 8 dB.
- **Frequency Filter:** the HLF-3C's eleven positions on each filter (a stepped knob each since audio-plugins#401): High-Pass Off, 50, 80, 100, 150, 250, 500, 750 Hz, 1, 1.5, 2 kHz; Low-Pass Off, 1.5, 2, 3, 4, 5, 6, 8, 10, 12, 15 kHz.
- **Your projects and presets** open on the nearest new position, and Bandwidth is turned round so the boost keeps its width. [docs/reference.md](docs/reference.md) lists every move.
- A test compares the engine with every published position, gain and slope of the three units (`Tests/ReferenceTests.cpp`; [docs/hardware-reference](../docs/hardware-reference/README.md)).

## EQ Mode buttons, stepped filter knobs and Dither (audio-plugins#401)

| Before | After |
|---|---|
| ![Songsmith Passive EQ in Frequency Filter mode, before](docs/images/peq-401/before.png) | ![Songsmith Passive EQ in Frequency Filter mode, after](docs/images/peq-401/after.png) |

*Real screenshots at 100 %, rendered by the test executable (`PassiveEQTests --screenshot <file> --preset 17`); the "before" is 0.5.94.*

- **EQ Mode** is three buttons side by side, **Tone Shaper**, **Mid Shaper** and **Frequency Filter**, with the one in use lit, as the other plugins choose a model. Each mode keeps its own settings.
- **Frequency Filter:** the High-Pass and Low-Pass frequencies are **stepped knobs**, like the original unit's, with every position printed around them (Off, then the eleven frequencies; the unit, Hz or kHz, is printed under the knob). Turn the knob, or click a printed frequency; it never rests between positions. Every saved setting is kept.
- **Dither** sits directly to the left of Oversampling. Dither and Oversampling sit together at the right of the row under the title bar, outside the panel: Oversampling directly under Bypass, Dither directly to its left. Both are **Off** by default, so your projects sound exactly as before. **Dither** (Off, 16-bit, 24-bit) adds a very quiet noise before the output is rounded to 16 or 24 bits; turn it on only when this plugin is the last thing before an export at that bit depth. **Oversampling** (Off, 2×, 4×) runs the processing at two or four times the sample rate; it uses more processing power and adds a little delay, which the plugin tells your recording program about. Starting points and presets never change either.

## The Tone Shaper is now the EQP-1A's circuit (audio-plugins#408)

In a **new** session, the Tone Shaper is the original EQP-1A's passive circuit itself: its coils, capacitors and pots, simulated from the published drawings of the unit. **Sessions saved before keep the curves they were mixed with**, so nothing you have already mixed changes. There is no new control: a session remembers which it uses.

What you will hear differently in a new session:

- **Boost and Cut together at the same frequency** (the famous low-end trick) now behave as on the unit: the bass lifts, and the dip lands much higher, about 6 to 9 times above the frequency you chose (around 260 Hz at 30 Hz, 550 Hz at 60 Hz). Before, the dip sat just above the boost.
- **A small Low Cut is a gentle tilt** that reaches well into the middle, as the circuit's is, rather than a shelf at the chosen frequency.
- **Bandwidth** widens the high boost and also lowers it, as on the unit: at 10 (broad) the most it lifts is about 10 dB. **High Boost's number is what it lifts at Bandwidth 0** (sharp).
- The **16 kHz** high boost sits at 16.9 kHz, where the drawing's coil and capacitor resonate.
- Three starting points load different amounts in a new session so they still do what their names say: **Punchy Kick** and **Deep, Tight Bass** (Low Boost 7 dB, Low Cut 6 dB) and **Mix Bus Air** (High Boost 3.5 dB). In older sessions they load exactly as before.

At 44.1 and 48 kHz the circuit is followed within half a decibel up to 5 kHz. Above about 10 kHz every digital equaliser squeezes the top octave; with **Oversampling 4×** the Tone Shaper follows the circuit within half a decibel all the way to 20 kHz. You do not need to do anything: Oversampling Off is fine for most work.

![Songsmith Passive EQ, Bass Weight, in a session saved before (the classic curves)](docs/images/editor-tone-shaper-classic-bass-weight.png)

![Songsmith Passive EQ, Bass Weight, in a new session (the EQP-1A circuit)](docs/images/editor-tone-shaper-circuit-bass-weight.png)

*Real screenshots, rendered by the test executable (`PassiveEQTests --screenshot <file> --scale 2 --preset 0`, with `--classic` for the first). The same Bass Weight settings: before, the boost and the cut nearly cancel; in the circuit, the bass lifts by about 3.5 dB with a gentle dip around 1 kHz.*

Not yet verified in a DAW, and not compared with a real unit: the circuit's values were read from scanned drawings and are listed, with where each comes from, in [docs/hardware-reference/circuits/eqp1a](../docs/hardware-reference/circuits/eqp1a/README.md).

## The Frequency Filter now has the HLF-3C's own shape (audio-plugins#416)

In a **new** session the High-Pass and Low-Pass are as steep as the original Pultec HLF-3C's: **18 dB per octave** (a third-order Butterworth, which is what the unit's filter circuit works out to), where they were 12 dB per octave. Each position is still 3 dB down at the frequency printed on the knob, so nothing about where you set it changes; the sound just falls away faster beyond it, so rumble, hum and hiss are cut more firmly. **Sessions saved before keep the 12 dB per octave filters they were mixed with**, so nothing you have already mixed changes. There is no new control and nothing on screen changes.

- The shape comes from the manufacturer's own hand-drawn schematic (listed, with where each value is, in [docs/hardware-reference/circuits/hlf3c](../docs/hardware-reference/circuits/hlf3c/README.md); the values were read by Claude from the scan and nobody has checked them yet). Every position's corner works out within 9 % of the printed frequency; the plugin keeps it at the printed frequency.
- You do not need to do anything. If a new session's filter sounds too firm, raise the High-Pass or lower the Low-Pass by one position, or open an older session, which still has the gentler slope.
- **The Mid Shaper is unchanged.** The only drawing of its filters is a reverse-engineered one that its author never built, and builders report the real unit differs, so its curves are still Songsmith designs.
- Not yet verified in a DAW, and not compared with a real unit.

| Before (a session saved earlier: 12 dB per octave) | After (a new session: the HLF-3C's 18 dB per octave) |
|---|---|
| ![Frequency Filter, a session saved before](docs/images/peq-416-before.png) | ![Frequency Filter, a new session](docs/images/peq-416-after.png) |

*Real screenshots, rendered by the test executable (`PassiveEQTests --screenshot <file> --scale 2 --preset 18`, with `--classic` for the first): the same Telephone Voice or Guitar settings, a High-Pass at 500 Hz and a Low-Pass at 3 kHz.*

## Where the numbers come from

The frequencies and the largest amounts (13.5 dB low boost, 17.5 dB low cut, 18 dB high boost and 16 dB high cut) are the values printed on the hardware's panel. In a new session the Tone Shaper's shapes come from the EQP-1A circuit (above); in a session saved before audio-plugins#408, the filter shapes, the width of the high boost and the relationship between the low boost and low cut are Songsmith design choices. Both are checked by automated tests. [docs/reference.md](docs/reference.md) lists which is which, with the source and the test for each.

It does not model the original's valves or transformers (only the passive circuit between them), so it shapes the tone without adding that colour. It also does not add the original's small level change, so with everything at zero the level is untouched.

## Presets

Twenty starting points, each named for what it is used for. Nine are Tone Shaper: **Bass Weight**, **Kick Drum Weight**, **Lead Vocal Air**, **Acoustic Guitar Brightness**, **Mix Bus Polish**, **Soften Harsh Highs**, **Punchy Kick**, **Deep, Tight Bass** and **Mix Bus Air**. Six are Mid Shaper: **Lead Vocal Presence**, **Reduce Boxy Mids**, **Bass Definition**, **Clear Lead Vocal**, **More Attack on a Soft-Sounding Part** and (since audio-plugins#402) **Electric Guitar Bus Warmth**. Five are Frequency Filter: **Clear Low Rumble**, **Soften Top Hiss**, **Rumble Cleanup**, **Tighter Rhythm Guitar** and **Telephone Voice or Guitar**. Choosing one also selects its mode. The **Preset** menu is laid out as in Songsmith EQ (audio-plugins#402): **Save**, **Save As...**, **Delete** and **Reveal preset folder** first, then the starting points in one submenu per group, **Drums**, **Bass**, **Guitars**, **Vocals**, **Mix Bus and Mastering** and **Utility** (see below), then **User Presets**. The arrow keys step from one starting point to the next in menu order. There is no output level control, so every boost also makes the sound louder: compare with the plugin switched in and out at the same listening level. Hover over the preset menu for a listening cue. **Save As...** keeps your own as `.sspreset` files in `%APPDATA%\Songsmith Studio\Songsmith Passive EQ\Presets` (Windows) or `~/Library/Songsmith Studio/Songsmith Passive EQ/Presets` (macOS), and **Reveal preset folder** takes you there. Where the newest starting point comes from: [starting-points-402.md](../shared/docs/starting-points-402.md). Where each starting point comes from: [docs/presets.md](docs/presets.md).

The **Preset** menu, as it is laid out (each group is a submenu under Starting Points):

```
Save  ·  Save As...  ·  Delete  ·  Reveal preset folder
--- Starting Points ---
Drums                    Guitars                      Mix Bus and Mastering
  Punchy Kick              Acoustic Guitar Brightness   Mix Bus Air
  Kick Drum Weight         Tighter Rhythm Guitar        Mix Bus Polish
Bass                     Vocals                       Utility
  Deep, Tight Bass         Clear Lead Vocal             Rumble Cleanup
  Bass Weight              Lead Vocal Presence          Clear Low Rumble
  Bass Definition          Lead Vocal Air               Reduce Boxy Mids
                           Telephone Voice or Guitar    Soften Harsh Highs
                                                        Soften Top Hiss
                                                        More Attack on a Soft-Sounding Part
--- User Presets ---
your presets, or "(none yet: use Save As)"
```

Guitars also holds **Electric Guitar Bus Warmth** (audio-plugins#402).

![Songsmith Passive EQ with the Electric Guitar Bus Warmth starting point](docs/images/editor-electric-guitar-bus-warmth.png)

*A real screenshot, rendered by the test executable (`PassiveEQTests --screenshot <file> --scale 2 --preset 19`). The name of the starting point in use is shown in the preset box.*

*That is a text outline, not a screenshot: the open menu is a separate pop-up window that the test program's screenshots do not capture.* A starting point sits in one group only, even when it could suit two: **Telephone Voice or Guitar** is under Vocals, and **More Attack on a Soft-Sounding Part** under Utility because it is not tied to one instrument. **Punchy Kick** is the classic low-end trick (a Low Boost and a Low Cut together at 60 Hz); there is no second copy under another name.

## Good to know

- **Sessions and presets stay safe.** The parameter names, the plugin identity and the saved format never change for existing sessions. The modes added new parameters (every amount at zero, every filter Off, the mode on Tone Shaper), so an older session or preset file loads as Tone Shaper with the sound it always had. A preset saved now stores the mode and every mode's settings.
- **No delay unless you choose Oversampling.** With Oversampling off (the default) it adds no latency. At 2× or 4× it adds a few samples of delay, which it reports to your recording program, so everything stays in time.
- **Switching a frequency does not click.** The old and new filters are blended over 20 milliseconds.
- **Resizable.** Drag the bottom-right corner, from 75 % to 300 %. The size is saved with the session.
- **Status:** not yet verified in a real host, no level-matched listening notes have been recorded, and Joe Gilder's tone-shaping tutorials have not been reviewed. See [docs/presets.md](docs/presets.md#before-this-is-release-ready).

## Build and test

```powershell
cmake -S pultec-eq -B pultec-eq/build -G "Visual Studio 18 2026" -A x64 -DJUCE_DIR=C:/dev/JUCE
cmake --build pultec-eq/build --config Release
.\pultec-eq\build\PassiveEQTests_artefacts\Release\PassiveEQTests.exe
```

`PassiveEQTests` checks the engine ([docs/reference.md](docs/reference.md)), the plugin (identity, parameters, saved state, Bypass, presets, Undo and Redo) and the editor (layout at every size, plain wording, the response curve, the shared Songsmith look), together with the shared Songsmith checks.

## One-column Output panel (audio-plugins#376)

| Before (0.5.88 with the caption removed) | After |
|---|---|
| ![before](docs/images/peq-376/before.png) | ![after](docs/images/peq-376/after.png) |

*Real screenshots rendered by the test executable (`PassiveEQTests --screenshot <file>`); 200 %: [docs/images/peq-376/after-200.png](docs/images/peq-376/after-200.png).*

The Output panel is one column, as in the Songsmith EQ: the meters, then the Output Trim knob and its value, then **Auto Gain** directly under it, in the space the "Output Trim" caption used to take. The panel is narrower, so the window is 72 design units narrower too (1072 instead of 1144 at 100 %; the interface size still goes from 75 % to 300 %). Bypass stays at the top right. Nothing about the sound, the controls or your saved settings changed. Test: the Output panel checks in `PassiveEQTests`. Not yet verified in a DAW.

## Oversampling (audio-plugins#376)

| Before | After |
|---|---|
| ![before](docs/images/peq-376-oversampling/before.png) | ![after](docs/images/peq-376-oversampling/after.png) |

*Real screenshots rendered by the test executable (`PassiveEQTests --screenshot <file>`); 200 %: [docs/images/peq-376-oversampling/after-200.png](docs/images/peq-376-oversampling/after-200.png).*

**Oversampling** (Off, 2× or 4×) sits at the right of the EQ Mode row, directly under Bypass, as in the Optical Leveller and the Analog Compressor. It runs the equaliser at two or four times the host's sample rate, through half-band filters, so a high boost or cut near the top of the hearing range keeps its shape instead of being squeezed by the sample rate. It is off by default, and a session saved before it existed loads with it off and sounds exactly as it did. When on, it adds a few samples of delay, reported to the host; Bypass delays the dry sound by the same amount so it lines up, and changing the setting while playing fades around the switch so it does not click. Starting points leave it alone. Tests: the Oversampling checks in `PassiveEQTests` (latency, sound below the boost within 0.5 dB, aligned Bypass, no click on a switch, older sessions, and its place under Bypass at every size). Not yet verified in a DAW.
