# Songsmith Analog Desk

A mixing desk channel strip in one plugin, by Songsmith Studio, built with JUCE and CMake: filters, a four-band equaliser, a gate or expander and a compressor, with a little warm Drive at the front. It is inspired by the arrangement of the SSL 4000 E series channel strip. It is an original design, not a copy, and is not affiliated with or endorsed by Solid State Logic.

![Songsmith Analog Desk as a console channel strip: Input and Filters, Dynamics, the colour-coded Equaliser, and Output and Meter](docs/images/console-strip-after.png)

*A real screenshot at 100 %, rendered by the test executable (`AnalogDeskTests --screenshot <file> --scale 1 --preset 0`). The earlier flat layout is [docs/images/editor-lead-vocal.png](docs/images/editor-lead-vocal.png).*

![Songsmith Analog Desk with the Snare Crack and Control starting point](docs/images/editor-snare-crack.png)

## The layout (songsmithstudio#9)

A console channel strip: four modules side by side, in the order the sound goes through them, separated by steel dividers on muted navy-grey metal.

| Module | What is in it |
|---|---|
| **Input and Filters** | Input Trim, Drive, High-Pass Filter, Low-Pass Filter, in one column of large knobs |
| **Dynamics** | the **Gate** (Gate On, Expander, Fast Attack, Threshold, Range, Release) and the **Compressor** (Soft Knee, After Equaliser, Fast Attack, Threshold, Ratio, Release, Make-up Gain) side by side, with **Dynamics On** in the header (audio-plugins#397: the console's Fast Attack switches replace the Attack knobs, and the Gate has no Hold, as on the console) |
| **Equaliser** | four bands, a column each, colour coded: **Low** dark steel, **Low-Mid** cyan, **High-Mid** green, **High** red; Gain, Frequency and (for the two middle bands) Q down each, **Bell** on Low and High, **Equaliser On** in the header |
| **Output** | The suite's **Output** panel: the **Gain Reduction** bar and **Output** meter, a compact **Output Trim** knob under them, and **Auto Gain** beside it. Auto Gain keeps the loudness the same with the strip on as with it off, and Output Trim is applied after it, so your own setting has the last word. Auto Gain is off by default |

Nothing about the sound, the parameters, the starting points or the saved state changed. The shared title bar (preset menu, Undo, Redo, Bypass), the version and Processing Load strip and the Before and After readout are as in every plugin. The design is inspired by the arrangement of a classic console channel strip; it is not a copy of any product's panel, artwork, logo or lettering, and it makes no claim about circuit-level modelling.

## What it does

The sound goes through the strip from left to right and top to bottom:

- **Input and Filters.** **Input Trim**, **Drive** (a soft, warm rounding of the peaks; zero leaves the sound exactly as it is), a **High-Pass Filter** that removes rumble (18 dB per octave, all the way down is off) and a **Low-Pass Filter** that removes hiss (12 dB per octave, all the way up is off).
- **Equaliser.** Four bands: **Low**, **Low-Mid**, **High-Mid** and **High**, each with Frequency and Gain: up to 16.5 dB either way as a shelf and 18 dB as a bell on Low and High, and on the two middle bands from 15 dB at the widest Q to 18 dB at the narrowest, as on the console. The two middle bands also have **Q** (0.1 to 3.5), which sets how narrow they are. **Bell** makes the Low or High band a bell instead of a shelf. **Equaliser On** switches all four bands off together.
- **Dynamics.** A **Gate** (with **Expander**, which is gentler) and a **Compressor** (Threshold, Ratio up to **Limiter**, Release, Make-up Gain and **Soft Knee**). Each has **Fast Attack**: on, it acts in 1 ms; off, it chooses its own attack from the music, quicker for sudden hits, as the console does. **Dynamics On** switches both off together. **After Equaliser** puts the dynamics after the equaliser instead of before it.
- **Output Trim**, and at the far right, as in every Songsmith plugin, a tall **Gain Reduction** bar (the compressor) and the **Output** meter. **Bypass** is at the top right.

The preset menu has starting points named for what they are used for (for example Lead Vocal Presence and Control, Kick Drum Punch, Mix Bus Gentle Glue, and since audio-plugins#402 Backing Vocals Smooth and Airy, Electric Guitar Clarity and Bass Guitar Grit and Presence), and you can save your own. The **Preset** menu is laid out as in Songsmith EQ: **Save**, **Save As...**, **Delete** and **Reveal preset folder** first, then the **Starting Points** in one submenu per use (Drums, Bass, Guitars, Vocals and so on), then **User Presets**. The name of the preset in use is shown in the box; choosing it again reloads it, and Up and Down step through the starting points. Where the new starting points come from: [starting-points-402.md](../shared/docs/starting-points-402.md). Loading one is a single Undo step. The strip has no delay, so there is nothing to compensate for.

![Songsmith Analog Desk with the Backing Vocals Smooth and Airy starting point](docs/images/editor-backing-vocals-smooth-airy.png)

*A real screenshot, rendered by the test executable (`AnalogDeskTests --screenshot <file> --preset 8`). The name of the starting point in use is shown in the preset box.*

## The console's ranges (audio-plugins#397)

| Before (0.5.92) | After |
|---|---|
| ![before](docs/images/desk-397/before.png) | ![after](docs/images/desk-397/after.png) |

*Real screenshots rendered by the test executable (`--screenshot <file> --preset N`).*

- **Fast Attack** switches for the gate and the compressor, under Gate On and Soft Knee, replace the Attack knobs; the Gate's Hold knob has gone. The console has an automatic attack and a 1 ms Fast Attack, and no Hold.
- **Equaliser:** up to 16.5 dB on the shelves and 18 dB on the bells; the middle bands' Q goes from 0.1 to 3.5, with 15 dB available at the widest and 18 dB at the narrowest.
- **Compressor Ratio** goes up to **Limiter**; the thresholds and trims cover the console's ranges (at -18 dBFS = 0 dBu).
- **Your projects** open with Fast Attack on wherever the attack was 2 ms or less. [docs/engine.md](docs/engine.md) lists every figure, the manual's own words and the test for each.

## Dither and Oversampling (audio-plugins#401)

| Before | After |
|---|---|
| ![Songsmith Analog Desk, before](docs/images/desk-401/before.png) | ![Songsmith Analog Desk, after](docs/images/desk-401/after.png) |

*Real screenshots at 100 %, rendered by the test executable (`AnalogDeskTests --screenshot <file>`); the "before" is 0.5.94.*

A new row under the title bar holds **Dither** and **Oversampling**, as in the other Songsmith plugins; the four modules moved down to make room. Dither and Oversampling sit together at the right of the row under the title bar, outside the panel: Oversampling directly under Bypass, Dither directly to its left. Both are **Off** by default, so your projects sound exactly as before. **Dither** (Off, 16-bit, 24-bit) adds a very quiet noise before the output is rounded to 16 or 24 bits; turn it on only when this plugin is the last thing before an export at that bit depth. **Oversampling** (Off, 2×, 4×) runs the processing at two or four times the sample rate; it uses more processing power and adds a little delay, which the plugin tells your recording program about. Starting points and presets never change either. Here Oversampling runs the whole strip, so the Drive, the compressor and the gate add less harshness to bright sounds.

## Where the numbers come from

Since audio-plugins#397 the ranges are the SSL 4000 E's, as published in Waves' SSL E-Channel manual, and a test compares the engine with each of them (`Tests/ReferenceTests.cpp`, `shared/reference-measurements/analog-desk.json`). [docs/engine.md](docs/engine.md) lists each figure, the manual's words, what is a Songsmith choice (the automatic attack's timing, the Drive, the knees) and the test that checks each. The engine has not been compared with a measurement of a real console. The starting points are Songsmith starting points, not copies of anyone's settings.

It does not model the console's circuits beyond the Drive.

## Not yet verified

- **Not yet verified in a DAW.** It has been tested with a simulated host only (3,000-plus automated checks on Windows and macOS: the engine, the parameters, saved sessions, presets and the editor).
- The engine has not been compared with a measurement of real hardware, and it has not been listened to.
- The macOS installer and the Audio Unit are built and tested on CI only.

## Saving

Everything you set is saved with your project, along with the window size. Your own presets are `.sspreset` files in `%APPDATA%\Songsmith Studio\Songsmith Analog Desk\Presets` (Windows) or `~/Library/Songsmith Studio/Songsmith Analog Desk/Presets` (macOS), a folder of its own.

## Building and testing

```powershell
cmake -S analog-desk -B analog-desk/build -G "Visual Studio 18 2026" -A x64 -DJUCE_DIR=C:/dev/JUCE
cmake --build analog-desk/build --config Release
.\analog-desk\build\AnalogDeskTests_artefacts\Release\AnalogDeskTests.exe
```

## Pictures, tactile knobs and band colours (audio-plugins#431)

Layout, parameters, presets and sound are unchanged. Each switch has a small line picture before its label, in the suite's single-weight style (`shared/Source/SongsmithButtonIcons.h`): Gate On (a gated signal), Expander (an expander curve), Fast Attack (a bolt), Soft Knee (a gradual bend), After Equaliser (a bell, then a block), Dynamics On and Equaliser On (a power ring), Bell (a bell when on, a shelf when off), Bypass and Auto Gain. A label that would not fit beside its picture is set at 12 px, the suite's smallest size. The Compressor column's switches are 14 units wider (it had 18 spare inside its module) so After Equaliser fits. Every knob cap has fine radial machining and a knurled rim, not the panel's horizontal grain, and each equaliser band's Gain, Frequency and Q knobs carry the band's colour (low silver-grey, low-mid cyan, high-mid green, high red) on a ring inside the rim and a faint tint of the face, so it shows at zero gain too. Tests: "Button pictures, tactile knobs and band colours (audio-plugins#431)".

| Before | After |
|---|---|
| ![Before](docs/images/desk-431-before.png) | ![After](docs/images/desk-431-after.png) |

Not yet verified in a DAW.

## Starting points checked against the tutorials (audio-plugins#440)

Every index, name and group is unchanged, so saved sessions, host program numbers and your own presets are unaffected: only what loading a starting point does has changed, and Bypass is still left alone. Make-up Gain was re-matched on a steady 1 kHz tone at -18 dBFS RMS (each is within 2 dB of the input).

| Starting point | What changed |
|---|---|
| Lead Vocal Presence and Control | The High-Mid boost (+2.5 dB at 4 kHz, where a voice is often cut) is gone, because even moving it up to 6.5 kHz still lifted 2.5 to 4.5 kHz by about 1 dB; the 12 kHz air stays. The compressor is 4:1 with a 0.1 s release (was 3:1 and 0.2 s), and the tooltip says "several decibels". Neither vocal starting point now lifts the 2.5 to 4.5 kHz region (tested). |
| Acoustic Guitar Clarity | High-pass 50 Hz (was 80), Low-Mid at 200 Hz (was 250), and gentle always-on compression: 1.3:1 at 0.1 s with a low threshold (was 2:1 at 0.4 s). |
| Mix Bus Gentle Glue | Release 0.1 s (was 0.3 s). |
| Bass Guitar Solid Low End | The 8 kHz low-pass is gone, so the upper harmonics that help a bass be heard on small speakers stay; release 0.1 s (was 0.3 s). |

Kick Drum Punch and Snare Crack and Control already agreed with the tutorials and are untouched. Not yet verified by ear: listen to each on real material, level-matched, in a DAW.
