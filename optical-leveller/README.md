# Songsmith Optical Leveller

A smooth, simple optical leveller inspired by the Teletronix LA-2A, by Songsmith Studio, built with JUCE and CMake. It is an original design, not a clone, and isn't affiliated with or endorsed by Universal Audio. Every Songsmith plugin shares one version number: see the [changelog](../CHANGELOG.md).

![Songsmith Optical Leveller with the Lead Vocal Levelling starting point, in Compress](docs/images/editor-compress.png)

*A real screenshot at 200 %, rendered by the test executable (`OpticalLevellerTests --screenshot <file> --scale 2`). The needle shows how much the level is being turned down.*

![Songsmith Optical Leveller with the Drum Room Control starting point, in Limit](docs/images/editor-limit.png)

*The Drum Room Control starting point, which uses Limit.*

![Songsmith Optical Leveller with the Model row: Silver, Grey and Solid State at the left, Oversampling at the right](docs/images/opt-22-after.png)

*Since songsmithstudio#22: the Model row under the title bar. A real screenshot at 200 %, rendered by the test executable. The two screenshots above are from before it.*

## What it does

It turns the loud parts of a sound down gently and evenly, so a vocal, a bass or a guitar stays at a steadier level. There are two knobs and a switch:

- **Peak Reduction** sets how much levelling you get. Turn it up and more of the louder sound is turned down.
- **Gain** sets the level after levelling. Turn it up to bring the sound back to the level it had before.
- **Output Trim** (the small knob in the Output box; hover over it to see its name) is a last level change from -24 to +24 dB, applied after everything else; it is separate from Gain. **Auto Gain** keeps the loudness the same as the sound going in, correcting by up to 12 dB either way after listening for about two seconds, so levelling harder is not judged better just because it is louder. Both start neutral (0 dB, off), so projects saved before they existed sound exactly as they did.

  ![The Output box](../docs/screenshots/sui-16-optical-leveller-output-panel-after.png)

  *A real screenshot, rendered by the test executable (`OpticalLevellerTests --screenshot <file>`).*
- **Compress or Limit** chooses gentle, smooth levelling (Compress, about 3 to 1) or firm control of the loudest peaks (Limit, about infinity to 1, as published for the original; it was 12 to 1 before audio-plugins#397).
- **Model** (songsmithstudio#22), in the row under the title bar, as in the Analog Compressor: three buttons, one lit.
  - **Silver**, the default, is the leveller as it has always sounded: it takes about 10 ms to act. Projects saved before models existed open as Silver and sound exactly the same.
  - **Grey** acts a little more slowly (about 15 ms) with a softer start, for the gentlest levelling.
  - **Solid State** acts much faster (in under half a millisecond, as the original solid-state unit's catalogue gives) and a little more firmly, for punchier control of guitars, drums and bass.

  All three let go in the same two stages. Silver and Grey are inspired by the two LA-2A faceplates, and Solid State by the LA-3A. Only the timing and the knee change between them, not valve or transformer colour, so they are not emulations. What is published and what is a Songsmith choice is in [docs/engine.md](docs/engine.md#models). The model is saved with your project and can be automated, and Undo covers it.

Click the number under **Gain** or **Peak Reduction** to type an exact value, then press Enter. Escape keeps the old value. The knob and the number always show the same setting.

![The Songsmith Optical Leveller](../docs/screenshots/opt-19-leveller-after.png)

**Set Levels** (under Gain) finds a Peak Reduction setting for you. Press it, play a typical part of your song for 3 to 12 seconds, and press **Finish Listening**. The plugin replays what it heard through its own levelling and suggests the Peak Reduction that gives your **Target Gain Reduction**, shown in dB: **-3.0 dB** means 3 dB of reduction. Type another target and the suggestion updates from the same listening. The target is an average over the sound you played, so loud parts are turned down more and quiet parts less. It is not a change of volume: Gain is separate. A small ear lights up while the plugin is listening to your sound (it listens to the audio passing through, not a microphone). **Apply** sets Peak Reduction and closes the panel at once, and **Undo** puts the old setting back. **Cancel** and Escape change nothing.

![Set Levels with a suggestion](../docs/screenshots/opt-19-set-levels-proposal-after.png)

**Oversampling** (at the right of the Model row under the title bar since songsmithstudio#22) can be **Off**, **2×** or **4×**. It runs the leveller at a higher sample rate inside the plugin so fast level changes are followed more precisely, at the cost of more processing power and a little delay, which the plugin reports to your recording program. **Off** is how every earlier session sounded, and it is the default.

At the far right, as in every Songsmith plugin, one box headed **Output** holds the **Gain Reduction** bar, the **Output** meter (left and right channels, clip warning, held peak), a small **Output Trim** knob and an **Auto Gain** button (songsmithstudio#16). Output is the sample peak after the leveller, Auto Gain, Output Trim and Bypass, not true peak. The needle meter shows **Gain Reduction** (how much the level is being turned down) or **Output** (the level coming out, with 0 on the scale at -18 dBFS). Everything else is the same as the other Songsmith plugins: **Bypass** at the top right, **Undo** and **Redo**, a **Preset** menu, and **Processing Load** at the bottom left.


## Set Levels under Gain (audio-plugins#405)

![Songsmith Optical Leveller, Set Levels under Gain](docs/images/opt-405-after.png)

*Real screenshot at 100 %, rendered by the test executable. Earlier screenshots in this folder show Set Levels under Peak Reduction.*

**Set Levels** is now a compact button with a small ear, centred under **Gain** and its value (it was under Peak Reduction). It opens and works exactly as before: it still suggests a Peak Reduction setting. Test: "Set Levels sits under Gain, compact, with the ear". Not yet verified in a DAW.

## The LA-2A's own side chain, in new sessions (audio-plugins#409)

The original's schematic (Teletronix drawing S-1014-1J, 1966) shows that the part that listens to the sound is fed from the input, but from a point inside the circuit that turns the level down, so the turning-down itself lowers what it hears (a gentle feedback). New sessions run **Silver and Grey** that way. Each is derived from the drawing, not measured on a unit.

- How much it levels is unchanged: Compress is still about 3 to 1 and Limit about infinity to 1, with the same thresholds, and every starting point is still level-matched. The attack is still about 10 ms and half of the release about 60 ms at the test conditions.
- What changes is the feel at different depths: the attack at a light setting is about 13 ms and at a hard one about 10 ms (the earlier engine: 11 and 9.5 ms).
- A session saved before this opens with the earlier listening and sounds exactly as it did (the saved version is now 6). **Solid State** is a different circuit and is unchanged. There is no control for it and nothing on screen changes.
- Not included: the brightness of the original's light panel against pitch (no figures are published), and the light-sensitive cell itself (no datasheet exists), so its timing remains a Songsmith model matched to the published attack and release.
- The values read from the drawing, with where each is, are in [docs/hardware-reference/circuits/la2a](../docs/hardware-reference/circuits/la2a/README.md); the details are in [docs/engine.md](docs/engine.md). Tests: "The LA-2A's side chain" in `OpticalLevellerTests`. Not yet verified in a DAW.

## Limit Response, the original's rear control (audio-plugins#421)

![The Optical Leveller with Limit Response under Peak Reduction](docs/images/opt-421-after.png)

The original LA-2A has a control on its back, "Limit response", that makes the part that listens pay more attention to the highs. **Limit Response** sits under **Peak Reduction**, the knob it shapes. It reads **Flat** until you move it, and flat is exactly how the plugin sounded before (a session saved before opens flat). Raise it and brighter sound, such as cymbals, hiss and "s" sounds, is turned down more than bass, and bass is turned down less; the highest setting is about 20 dB between 100 Hz and 15 kHz in what the unit listens to. The original is usually left flat, and so is this: you do not need it. If you use it you will probably want a little more Peak Reduction, because the bass now needs more level before the unit reacts. Double-click the bar to go back to flat.

- From the original's published drawing (the values were read by Claude from the scan and are listed in [docs/hardware-reference/circuits/la2a](../docs/hardware-reference/circuits/la2a/README.md); nobody has checked them against a real unit). The 0 to 100 % scale is a straight share of the original's 1 megohm control (its taper is not published).
- **Solid State** ignores it, as it is a different circuit. Only what the unit listens to is changed; the sound itself is never filtered.
- Details and tests: [docs/engine.md](docs/engine.md), "The Limit response control".

## What makes it "optical"

The original unit turns the level down with a light-sensitive part that lights up with the sound. Its timing is not fixed:

- It reacts in about 10 ms.
- When the sound drops, about half of the turning-down lets go in about 60 ms.
- The rest lets go more slowly, from about half a second up to about five seconds. The longer and harder the sound has pushed, the slower it lets go.

That "memory" is why it sounds smooth on a sung phrase and relaxed after a loud passage. Songsmith Optical Leveller models these behaviours and checks them with automated tests. The details, and what is published and what is a Songsmith design choice, are in [docs/engine.md](docs/engine.md).

It does not model the original's valves, transformers or noise, so it levels the sound without adding that colour.

## Presets

Six starting points, each named for what it is used for and level-matched at -18 dBFS so you compare the evenness and not the loudness: **Lead Vocal Levelling**, **Bass Guitar Levelling**, **Acoustic Guitar Smoothing**, **Drum Room Control**, and (since audio-plugins#402) **Second-Stage Vocal Levelling** and **Backing Vocal Smoothing**. The **Preset** menu is laid out as in Songsmith EQ: **Save**, **Save As...**, **Delete** and **Reveal preset folder** first, then the **Starting Points** in one submenu per use (Drums, Bass, Guitars, Vocals and so on), then **User Presets**. The name of the preset in use is shown in the box; choosing it again reloads it, and Up and Down step through the starting points. Hover over the preset menu for a listening cue. **Save As...** keeps your own as `.sspreset` files in `%APPDATA%\Songsmith Studio\Songsmith Optical Leveller\Presets` (Windows) or `~/Library/Songsmith Studio/Songsmith Optical Leveller/Presets` (macOS), and **Reveal preset folder** takes you there. Where each starting point comes from: [docs/presets.md](docs/presets.md) and [starting-points-402.md](../shared/docs/starting-points-402.md).

![Songsmith Optical Leveller with the Second-Stage Vocal Levelling starting point](docs/images/editor-second-stage-vocal.png)

*A real screenshot, rendered by the test executable (`OpticalLevellerTests --screenshot <file> --preset 4`). The name of the starting point in use is shown in the preset box.*

## Good to know

- **Sessions and presets stay safe.** The parameter names, the plugin identity and the saved format never change for existing sessions.
- **No delay with Oversampling off.** Switching Oversampling on adds a small delay, which the plugin tells your recording program about.
- **Stereo stays steady.** Both channels are turned down by the same amount, so the stereo image does not move.
- **Resizable.** Drag the bottom-right corner, from 75 % to 300 %. The size is saved with the session.
- **Status:** not yet verified in a real host, and no level-matched listening notes have been recorded. See [docs/presets.md](docs/presets.md#before-this-is-release-ready).

## Build and test

```powershell
cmake -S optical-leveller -B optical-leveller/build -G "Visual Studio 18 2026" -A x64 -DJUCE_DIR=C:/dev/JUCE
cmake --build optical-leveller/build --config Release
.\optical-leveller\build\OpticalLevellerTests_artefacts\Release\OpticalLevellerTests.exe
```

`OpticalLevellerTests` checks the engine ([docs/engine.md](docs/engine.md)), the plugin (identity, parameters, saved state, Bypass, presets, Undo and Redo) and the editor (layout at every size, plain wording, the shared Songsmith look), together with the shared Songsmith checks.


**SUI-23, before and after the far-right meters** (real screenshots at 200 %, rendered by the test executable):

| Before | After |
|---|---|
| ![before](docs/images/sui-23-before-compress.png) | ![after](docs/images/editor-compress.png) |

## The Model row (songsmithstudio#22)

| Before (0.5.86) | After |
|---|---|
| ![before](docs/images/opt-22-before.png) | ![after](docs/images/opt-22-after.png) |

Oversampling moved from above Peak Reduction to the right of the new row, so the faceplate holds only the levelling controls. Tests: "Models (songsmithstudio#22)" in `OpticalLevellerTests` (engine timing, older sessions, saving, each model sounding different) and the two editor tests for the row and the lit button. Not yet verified in a DAW.

## Dither, and the Output panel on the faceplate (audio-plugins#386)

| Before (0.5.87) | After (Silver) |
|---|---|
| ![before](docs/images/opt-386/before.png) | ![after](docs/images/opt-386/after-silver.png) |

| Grey | Solid State, in Limit |
|---|---|
| ![Grey](docs/images/opt-386/after-grey.png) | ![Solid State](docs/images/opt-386/after-solid-state.png) |

*Real screenshots rendered by the test executable (`OpticalLevellerTests --screenshot <file> --model 0|1|2`); a 200 % one is in [docs/images/opt-386/after-silver-200.png](docs/images/opt-386/after-silver-200.png).*

- **Dither** sits immediately left of Oversampling on the Model row, as in the Maximiser, with the same choices (Off, 16-bit, 24-bit) and the same TPDF dither, now shared by both plugins. It is the last thing before Bypass, so the untouched sound when bypassed is never dithered. Use it only when this plugin is the last thing before your final export at that bit depth; otherwise leave it off. It is off by default, presets never change it, and projects saved before it existed open with it off and sound exactly the same.
- **Output panel:** the dark box has gone; the panel is printed on the same faceplate as the rest of the plugin (since audio-plugins#391 the meters sit in a shallow recess in the same texture rather than a dark window). The "Output Trim" words under the trim knob have gone (hover over the knob to see its name), as in every Songsmith plugin.
- **Knobs:** Gain, Peak Reduction and Output Trim have spun-metal caps in the faceplate's grey with a dark pointer, instead of plain black caps. The three models share one faceplate, so their knobs look the same.

## A faceplate for each model (audio-plugins#391)

| | Before (0.5.90) | After |
|---|---|---|
| Silver | (unchanged) | ![Silver](docs/images/opt-391/after-silver.png) |
| Grey | ![before](docs/images/opt-391/before-grey.png) | ![after](docs/images/opt-391/after-grey.png) |
| Solid State | ![before](docs/images/opt-391/before-solid-state.png) | ![after](docs/images/opt-391/after-solid-state.png) |

*Real screenshots rendered by the test executable (`OpticalLevellerTests --screenshot <file> --model 0|1|2`); 200 %: [docs/images/opt-391/after-grey-200.png](docs/images/opt-391/after-grey-200.png).*

Each model has its own faceplate again, and the knobs and the Output section follow it. These are original designs, not copies of any hardware faceplate.

- **Silver:** light brushed silver with dark printing, as before.
- **Grey:** a darker grey with a hammered finish (a fine mottled texture instead of the brushed grain), with light printing.
- **Solid State:** black anodised and brushed, with light printing.

The shaded spun-metal knob caps from 0.5.90 stay, in each model's own colour (silver, grey or black), with the pointer in the plate's ink. The Output section no longer has a black window behind its meters: they sit in a shallow recess in the same texture, with the meter's scale, numbers and the Gain Reduction label in the plate's ink (4.5:1 contrast or more). Switching model updates everything at once, without reopening the window. Layout, controls, meters, sound and parameters are unchanged. Tests: the audio-plugins#386 and #391 editor tests in `OpticalLevellerTests` (every model at three sizes, and switching while open). Not yet verified in a DAW.

Tests: "audio-plugins#386: Dither ..." (default, older sessions, 16- and 24-bit rounding, presets, Bypass) and "audio-plugins#386: Dither just left of Oversampling ..." (placement, the panel on the plate, the knob caps, at every size and model) in `OpticalLevellerTests`. Not yet verified in a DAW.

## Set Levels asks what you are levelling first (audio-plugins#435)

Set Levels now opens a short setup before it listens, as the Analog Compressor's does. Choose an **Instrument or use** from the drop-down (it uses Songsmith EQ's instrument pictures: General, Lead Vocals, Backing Vocals, Acoustic Guitar, Clean Electric Guitar, Distorted Electric Guitar, Bass Guitar, Piano, Keyboards, Strings, Kick Drum, Snare Drum and Drum Overheads) and it fills in a **Target average gain reduction**, with a one-sentence reason. Type your own number and the use becomes **Custom**; choosing a named use again replaces the number, and choosing Custom keeps it. Then press **Start Listening**, play a typical part of the song, and finish listening as before. It starts on General at -3.0 dB (or the target you last used), as it always did, so nothing changes unless you choose it.

| Use | Average gain reduction |
|---|---:|
| General | -3.0 dB |
| Lead Vocals | -3.0 dB |
| Backing Vocals | -4.0 dB |
| Acoustic Guitar | -2.0 dB |
| Clean Electric Guitar | -3.0 dB |
| Distorted Electric Guitar | -1.0 dB |
| Bass Guitar | -3.0 dB |
| Piano | -2.0 dB |
| Keyboards | -2.0 dB |
| Strings | -1.5 dB |
| Kick Drum | -1.0 dB |
| Snare Drum | -1.0 dB |
| Drum Overheads | -1.5 dB |

These are Songsmith starting points chosen for gentle levelling, not manufacturer figures and not rules. Transient sources such as drums are kept low on purpose, because an optical leveller reacts slowly and a faster compressor may suit them better. The target is an **average** over the sound you played (as everywhere in this plugin, -3.0 dB means 3 dB of reduction). **Peak Reduction is not a fixed number of decibels:** the plugin replays what it heard through its own levelling and finds the Peak Reduction that gives your target on that recording. Only Peak Reduction is written, and only when you press Apply (one Undo step); Gain, the mode and Limit Response are untouched. A typed target outside 0 to 24 dB, or text that is not a number, is refused with a message and the old target stays. Not yet verified in a DAW.

![The Set Levels setup](docs/images/opt-435-setup.png)

## Sensitivity is now a knob (audio-plugins#434)

Limit Response, under Peak Reduction, was a black box that read "Flat" and did not look adjustable. It is now a small knob named **Sensitivity**, with its value beside it and a printed scale: Flat at the left end, 100 at the right. Double-click the knob to return it to Flat, or double-click the number to type a value (a number from 0 to 100, or the word Flat). It is greyed out when **Solid State** is selected, because that model ignores it, and it keeps its value for the other models.

The scale shows the control's own amount, not a frequency. The control moves a zero and a pole in the side chain together (see [docs/engine.md](docs/engine.md)), so no single frequency describes it, and a frequency scale would be wrong. Nothing about the sound changed: the parameter, its range, automation, presets and saved sessions are exactly as before. (The parameter is still called Limit Response in your recording program's automation list; only the name on the plugin's own face changed.) The faceplate is 26 units taller to make room.

| Before | After | Solid State |
|---|---|---|
| ![Before](docs/images/opt-434-before.png) | ![After](docs/images/opt-434-after.png) | ![Solid State](docs/images/opt-434-solid-state.png) |

Not yet verified in a DAW.
