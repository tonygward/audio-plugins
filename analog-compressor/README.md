# Songsmith Analog Compressor

A feedback FET compressor inspired by the Rev D blackface 1176LN, by Songsmith Studio, built with JUCE and CMake. It is an original design, not a clone, and isn't affiliated with or endorsed by Universal Audio. First released on 2026-11-04 as [version 0.1.0](https://github.com/tonygward/audio-plugins/releases/tag/compressor-v0.1.0). Every Songsmith plugin now shares one version number: see the [changelog](../CHANGELOG.md).

![Songsmith Analog Compressor editor before the layout change, with Oversampling under the Input knob and the Ignore Below slider beside Gain Reduction Off](docs/images/editor-ignore-below-slider.png)

*Before: a real screenshot at 100 %, rendered by the test executable (`AnalogCompressorTests --screenshots`), **from before the layout change below** and kept as the "before" picture. Since then, Ignore Below sits directly under the Input knob, Oversampling is in the lower right under the meter, and 2:1 and the "All ratio buttons on" note are gone. Hover over a ratio button for a short description of how it sounds.*

![Songsmith Analog Compressor editor after the layout change: Ignore Below under the Input knob, Oversampling in the lower right, four ratios and All](docs/images/editor-acomp-19-after.png)

*After: a real screenshot at 100 %, rendered by the test executable. Ignore Below sits under the Input knob, Oversampling is in the lower right beside Gain Reduction Off, and the ratios are 20:1, 12:1, 8:1, 4:1 and All.*

## Features

- **The 1176-style controls:** Input drives the compression into a fixed threshold, Output (the same-size knob beside it, as on the 1176) matches the level, Attack (20-800 µs) and Release (50 ms-1.1 s) get faster clockwise, and there are four ratio buttons (4, 8, 12, 20). How they work: [docs/presets.md](docs/presets.md).
- **No 2:1 button:** gentle compression now belongs to Songsmith Compressor, so this plugin offers the four 1176 ratios and All; the default is still 4:1. Older sessions, presets and host automation that used the gentle 2:1 ratio still sound exactly as saved, and the editor shows a small "Saved 2:1" note until you press a ratio. Details: [docs/two-to-one-ratio.md](docs/two-to-one-ratio.md).
- **All** (the All Buttons function): all four ratios pressed in, with its own curve, attack lag on transients and extra distortion. See [docs/all-buttons.md](docs/all-buttons.md).
- **Analogue colour:** FET gain-cell distortion while compressing, plus the Class A output amplifier and transformer. **Gain Reduction Off** keeps the colour without compressing. Calibrated to the published specs: [docs/colour.md](docs/colour.md).
- **Model buttons** (songsmithstudio#12; a configuration row directly under the title bar, outside the textured panel): four buttons, **Black**, **Blue**, **Anniversary** and **Lindell**, in that order. The one in use is lit, and exactly one is lit at a time. Each has its own short tooltip saying what that model is for (there is no tooltip describing all four, and no description text on the faceplate). The parameter, the preset files and the host's list still use the full names (Blackface, Blue Stripe, Anniversary Edition, Lindell), so nothing saved changes. Presets, automation and Undo light the right button.

  ![The four model buttons, with Blue lit](docs/images/model-buttons-blue.png)

  *A real screenshot at 200 %, rendered by the test executable (`AnalogCompressorTests --screenshots <folder> --scale 2`).*
- **Oversampling** (right of the same configuration row, outside the panel and right-aligned with the meter column): Off / 2x / 4x (default Off, so a new instance adds no delay and uses the least processing power; turn it up for a cleaner top end when compressing hard). Sessions saved earlier keep their setting. The latency is reported to the host, and the bypass stays aligned. If you switch Processing Load on (far left of the strip along the bottom of the editor), the readout beside it shows this instance's CPU use and that latency in milliseconds and samples.
- **Meters at the far right** (as in the Songsmith Compressor): a tall **Gain Reduction** bar and the **Output** meter (left and right channels, clip warning, held peak; sample peak after Output and Bypass, not true peak). The bar shows no reduction while Bypass is on. Since audio-plugins#370 there is no Output Trim or Auto Gain here: Output is the full-size knob beside Input again, and **Set Levels** is the one automatic level-setting button. A session saved with Auto Gain on opens with it off (its parameter is kept, does nothing and is not offered for automation), so its level may differ; press Set Levels or turn Output to match.
- **Needle meter** (about 45 % larger than before, with bigger scale numbers): Gain Reduction, Output +4 and Output +8 modes (0 on the scale at +4 or +8 dBu) with VU ballistics, plus a numeric gain reduction readout.
- **Scalable vector editor:** drag the bottom-right corner to resize it from 100 % to 200 % (a 75 % minimum is planned in [ACOMP-17](https://github.com/tonygward/audio-plugins/issues/255)), sharp on any display, on a fine brushed faceplate drawn as vectors. The ratio buttons read 20:1, 12:1, 8:1 and 4:1, then All, each with a plain tooltip. See [docs/editor.md](docs/editor.md).
- **Ignore peaks below (a Songsmith addition, formerly Ignore Below and before that Low Cut):** a horizontal slider in its own row directly under the Input and Output knobs, above Set Levels (audio-plugins#401), as wide as the Input and Output knobs, with the name on the left and the frequency on the right (for example 127 Hz). It stops deep bass from making the compressor turn the whole sound down. Only what the compressor *listens to* is filtered; the bass you hear is untouched. Choose any whole number of Hz from 20 to 500 (gentle 12 dB/oct slope) by dragging, with the arrow keys, or by clicking the number and typing; double-click for Off. Off by default, including in sessions saved earlier, and sessions that used the old 60, 80, 100, 150 or 200 Hz steps keep exactly that frequency. The original 1176 has no such control. Details and tests: [docs/detector-low-cut.md](docs/detector-low-cut.md).
- **Set Levels (optional):** a button in a row under Ignore peaks below, at the bottom of the Input and Output column (audio-plugins#401), that opens a temporary panel above it (the faceplate does not move; Escape or Cancel closes it, and a result closes itself after a few seconds). Since audio-plugins#432 it opens a short setup first: an **Instrument or use** drop-down (with Songsmith EQ's instrument pictures), the recommended peak gain reduction for it, an editable **Target peak gain reduction** in dB (decimals allowed, 0.5 to 20; typing never changes the instrument), a line telling you to play the loudest section, and **Start Listening** (nothing is heard until you press it). It starts on General at 3 dB each time. Then play a loud part of your song for 3 to 12 seconds and press Finish Listening in the panel. It suggests an Input for your target of gain reduction on the louder peaks and an Output that keeps the level close to the original, using your current ratio, Attack, Release and Ignore Below. Apply writes both as one Undo step and closes the panel at once (no second message to dismiss; the Input and Output knobs show the new values); Cancel and Escape change nothing; while the panel is open it is the only thing that can be clicked or tabbed to, and it is slightly see-through so the controls stay faintly visible behind it; the knobs stay adjustable and fixed during playback. It tells you when there was no sound, too little sound, or when a target cannot be reached. Details and tests: [docs/set-levels.md](docs/set-levels.md).
- **Title tooltip:** hover over the plugin name at the top left for a short explanation of what the compressor does and one thing to listen for. It is fixed wording, not a measurement. See [shared/docs/guidance.md](../shared/docs/guidance.md).
- **Model selector (lower right):** Blackface (the original Songsmith sound and the default), Blue Stripe, Anniversary Edition (adds 2:1 and Slow Attack buttons) and Lindell (adds a 2:1 button). Each changes the gain reduction, timing and harmonic colour. The faceplate colour shows the model at a glance: Blackface is dark as before, Blue Stripe is a clear blue, Anniversary Edition is navy blue with white pinstripes and Lindell is grey. The selector itself is deliberately quiet, with a short line beside it saying what the model suits. The model is saved in sessions and presets, and older ones open on Rev D. Descriptions are not yet checked by listening and the Lindell reference is unconfirmed. Details, evidence gaps and the pending Acoustic Guitar Smoothing preset: [docs/models.md](docs/models.md).
- **Presets:** six conservative starting points (lead vocal, acoustic guitar, bass, drum room, and since audio-plugins#402 Vocal Peaks Before Levelling and Kick Drum Ring Control), each with a listening cue, plus your own presets. The **Preset** menu is laid out as in Songsmith EQ: **Save**, **Save As...**, **Delete** and **Reveal preset folder** first, then the **Starting Points** in one submenu per use (Drums, Bass, Guitars, Vocals and so on), then **User Presets**. The name of the preset in use is shown in the box; choosing it again reloads it, and Up and Down step through the starting points. Where the new starting points come from: [starting-points-402.md](../shared/docs/starting-points-402.md).

## Dither, and Set Levels at the bottom (audio-plugins#401)

| Before | After |
|---|---|
| ![Songsmith Analog Compressor, before](docs/images/acomp-401/before.png) | ![Songsmith Analog Compressor, after](docs/images/acomp-401/after.png) |

*Real screenshots at 100 %, rendered by the test executable (`AnalogCompressorTests --screenshots <folder>`); the "before" is 0.5.94.*

- **Dither** sits directly to the left of Oversampling, at the right of the Model row. Dither and Oversampling sit together at the right of the row under the title bar, outside the panel: Oversampling directly under Bypass, Dither directly to its left. Both are **Off** by default, so your projects sound exactly as before. **Dither** (Off, 16-bit, 24-bit) adds a very quiet noise before the output is rounded to 16 or 24 bits; turn it on only when this plugin is the last thing before an export at that bit depth. **Oversampling** (Off, 2×, 4×) runs the processing at two or four times the sample rate; it uses more processing power and adds a little delay, which the plugin tells your recording program about. Starting points and presets never change either.
- **Set Levels** is now under **Ignore peaks below**, at the bottom of the two rows under Input and Output. Nothing else on the faceplate moves.

## Frequency guidance and a smaller Set Levels (audio-plugins#405)

| Before (0.5.99) | After |
|---|---|
| ![Songsmith Analog Compressor, before](docs/images/acomp-401/after.png) | ![Songsmith Analog Compressor, after](docs/images/acomp-405-after.png) |

*Real screenshots at 100 %, rendered by the test executable; the "before" is the faceplate from the previous change (it has the same layout as 0.5.99).*

- **Ignore peaks below** now has faint labels under the track: **Rumble** (20 to 40 Hz), **Bass** (40 to 100 Hz), **Kick** (50 to 120 Hz), **Snare body** (150 to 250 Hz) and **Low mids** (250 to 500 Hz). Each is placed with the slider's own scale, so it lines up with the frequencies it names. The ranges overlap and vary by recording (Kick sits on its own line because it overlaps Bass), so they are a guide, not boundaries. Choosing a frequency only reduces how much bass the compressor *listens to*; it never removes an instrument from what you hear. Off, the frequency shown, typing a number and every other behaviour are unchanged, and so are the parameter and saved sessions. Test: "Ignore peaks below shows frequency guidance that lines up with the slider".
- **Set Levels** is now a compact button (120 by 26) at the left, with the small ear from the Set Levels panel on it. It opens and works exactly as before; the panel still opens above it and is as wide as the Input and Output knobs. The same button is used in the Optical Leveller, Bus Compressor and Maximiser. Not yet verified in a DAW.

## Install

Install it with the **Songsmith Plugins** suite installer from the [releases page](https://github.com/tonygward/audio-plugins/releases/latest) (`Songsmith-Plugins-<version>-win64-setup.exe` or `Songsmith-Plugins-<version>-macOS.pkg`), with Songsmith Analog Compressor ticked. Each release has only those two files. They aren't code-signed; the SmartScreen and Gatekeeper steps are in the [technical guide](../TECHNICAL.md#install-every-plugin-at-once).

CI also builds this plugin's own installers as internal test files (the [Actions page](https://github.com/tonygward/audio-plugins/actions/workflows/build.yml)); they are never published:

| File (CI artifact) | What it is |
|---|---|
| `Songsmith-Analog-Compressor-Windows-setup` | `Songsmith-Analog-Compressor-<version>-win64-setup.exe`: VST3 into Common Files\VST3, plus a standalone app. Upgrades in place. Uninstall from **Settings → Apps**. Your presets are kept. |
| `Songsmith-Analog-Compressor-Windows-zip` | The VST3 bundle and the standalone `.exe`, for a manual install |
| `Songsmith-Analog-Compressor-macOS-pkg` | Universal installer: VST3, AU and the standalone app |
| `Songsmith-Analog-Compressor-macOS-zip` | Universal VST3, AU and `.app`, for a manual install |

It installs alongside Songsmith EQ and never touches it. To uninstall on macOS, run `installer/macos/uninstall.sh`.

## Build and test

From the `analog-compressor` folder:

```powershell
cmake -B build -G "Visual Studio 18 2026" -A x64 -DJUCE_DIR=C:/dev/JUCE   # macOS: -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release
.\build\AnalogCompressorTests_artefacts\Release\AnalogCompressorTests.exe          # unit tests
.\build\AnalogCompressorTests_artefacts\Release\AnalogCompressorTests.exe --bench  # CPU per oversampling setting
```

Other reports from the test app:

| Command | Prints |
|---|---|
| `AnalogCompressorTests --timing` | Measured attack and release times |
| `AnalogCompressorTests --colour` | Harmonics, aliasing, frequency response and latency |
| `AnalogCompressorTests --screenshots <folder> [--scale 2]` | Renders the editor |

During development, load the plugin from the build folder (see [docs/smoke-test.md](docs/smoke-test.md)) rather than installing it system-wide.

To build and test the installers:

- Windows: `.\installer\build-installer.ps1 -Zip`, then `.\installer\test-installer.ps1`. This test is isolated: it runs in a temp folder and needs no admin rights.
- macOS: `installer/macos/build-installer.sh`. Its test, `installer/macos/test-installer.sh`, installs system-wide, so it only runs on CI.

## Identity

**Never change these once released.**

- Manufacturer code `Tnyw`, plugin code `Sfc1`, so the AU is `aufx Sfc1 Tnyw`.
- Windows AppId `{FF3BD6A4-58D4-4AFA-BFA3-26B221E29340}`.
- macOS package ids `com.songsmithstudio.songsmithanalogcompressor.{vst3,au,app}`.
- Parameter IDs (stable): `input`, `output`, `attack`, `release`, `ratio`, `allButtons`, `grOff`, `bypass`, plus `oversampling` since state version 2, `detectorLowCut` since state version 3 (kept for old sessions and automation, shown to hosts as "Ignore Below Steps"), `ignoreBelowHz` since state version 5 (shown to hosts as "Ignore peaks below" since audio-plugins#370) and `auto_gain` since state version 7 (no longer used since state version 8, audio-plugins#370: kept so sessions load, always off). See `Source/FETParams.h`.

## Docs

| File | Contents |
|---|---|
| [references.md](docs/references.md) | Sources, and every design claim marked as published or as a modelling choice |
| [models.md](docs/models.md) | The four models, what is published, measured or chosen, and the pending preset |
| [engine.md](docs/engine.md) | The feedback loop and timing measurements |
| [colour.md](docs/colour.md) | Analogue colour and oversampling |
| [all-buttons.md](docs/all-buttons.md) | All Buttons |
| [editor.md](docs/editor.md) | The editor |
| [detector-low-cut.md](docs/detector-low-cut.md) | Ignore Below (the detector low cut): range, slope, compatibility, tests and listening notes |
| [set-levels.md](docs/set-levels.md) | Set Levels: how it measures, what it proposes, safeguards and tests |
| [presets.md](docs/presets.md) | How the controls work, and the starting points |
| [daw-checks.md](docs/daw-checks.md) | Studio One and Logic checks, executed vs pending |
| [smoke-test.md](docs/smoke-test.md) | Studio One smoke test |


**SUI-23, before and after the far-right meters** (real screenshots at 200 %, rendered by the test executable):

| Before | After |
|---|---|
| ![before](docs/images/sui-23-before.png) | ![after](docs/images/sui-23-after.png) |


**ACOMP-23, the Model dropdown and configuration row** (real screenshots at 200 %, rendered by the test executable). Before (0.5.50, four model buttons inside the panel) and after:

| Before | After (Blackface) | After (Anniversary Edition, with Slow Attack) |
|---|---|---|
| ![before](docs/images/sui-23-after.png) | ![after](docs/images/acomp-23-blackface.png) | ![after](docs/images/acomp-23-anniversary-edition.png) |

## Input and Output side by side, Auto Gain removed (audio-plugins#370)

As on the 1176, **Input** and **Output** are two full-size knobs side by side. Under them, as wide as both, are **Ignore peaks below** and then **Set Levels** (in that order since audio-plugins#401) (renamed from Ignore Below), each in a row of its own. The **Auto Gain** button and the small **Output Trim** knob are gone: Set Levels already proposes Input and Output together, and Output is the same parameter as Output Trim was (same ID, range and saved values). Auto Gain's processing was removed, so nothing adjusts the level behind your Output setting; a session saved with it on opens with it off. Tests: "Auto Gain removed (audio-plugins#370)", the Set Levels and Ignore peaks below layout tests, and the meter column checks in `AnalogCompressorTests`. Not yet verified in a DAW.

| Before (0.5.86) | After | Set Levels open |
|---|---|---|
| ![before](docs/images/acomp-370-before.png) | ![after](docs/images/acomp-370-after.png) | ![Set Levels](docs/images/acomp-370-set-levels.png) |

Real screenshots at 200 %, rendered by the test executable.

## Attack and Release say which end is slow (audio-plugins#446)

Attack and Release are numbered 1 to 7 and both get **faster clockwise**. The two ends of each scale now say so: **1 (Slow)** at the left stop and **7 (Fast)** at the right, with the numbers 2 to 6 left as they were. The nominal times are the same as before: Attack 1 is about 800 microseconds and 7 about 20 microseconds; Release 1 is about 1.1 seconds and 7 about 50 ms. The labels are nominal: the model you choose (and Anniversary Edition's Slow Attack) changes the real time a little, but 1 stays the slowest and 7 the fastest in every model and mode (a test checks it). The tooltips say the same. This is a visual change only: no parameter value, range, default, automation, preset or sound changed.

| Before | After |
|---|---|
| ![Before](docs/images/acomp-446-before.png) | ![After](docs/images/acomp-446-after.png) |

Not yet verified in a DAW.
