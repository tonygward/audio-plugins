# Songsmith Bus Compressor

A bus compressor that glues a mix or a group of sounds together, inspired by the SSL 4000 G series bus compressor, by Songsmith Studio, built with JUCE and CMake. It is an original design, not a clone, and isn't affiliated with or endorsed by Solid State Logic. Every Songsmith plugin shares one version number: see the [changelog](../CHANGELOG.md).

![Songsmith Bus Compressor with the Drum Bus Punch starting point: a control panel at the left, the metering zone at the right](docs/images/console-ui-after.png)

*A real screenshot at 200 %, rendered by the test executable (`BusCompressorTests --screenshot <file> --scale 2 --preset 2`).*

![Songsmith Bus Compressor with the Mix Bus Glue starting point](docs/images/editor-mix-bus-glue.png)

## The layout (songsmithstudio#10)

Two zones, like a console. The **control panel** at the left holds the five controls in a grid: **Threshold** and **Make-up Gain** on top, **Attack**, **Release** and **Ratio** below, with blue-capped knobs on a graphite panel. The **metering zone** at the right is set slightly into the same graphite (since audio-plugins#393; it was near-black): the analogue **Gain Reduction** needle meter, centred, then the **Gain Reduction** bar and the **Output** meter in the Output section at the far edge. Nothing about the sound, the controls' values, the presets or the saved state changed.

- **Input meter (removed in audio-plugins#395):** a separate level meter for what arrives showed beside the Output section until 0.5.91. It looked like a second Output meter, so it was taken out; the only level meter is now the Output one at the far right.
- **Not added:** this plugin has no sidechain high-pass filter or Mix control, so there are none on the panel; the redesign did not change what the compressor does.
- It is inspired by the layout and feel of a console bus compressor, not a copy of any product's panel, artwork, logo or wording. The earlier layout is in [docs/images/editor-drum-bus-punch.png](docs/images/editor-drum-bus-punch.png).

## What it does

It turns the loud parts of a stereo sound down a little, so the whole thing sits together. Both channels always get the same gain, so the stereo picture does not move. There are five controls:

- **Threshold** is the level where the compressor starts working. Turn it down and more of the sound is compressed.
- **Ratio** is how firmly the sound above the threshold is turned down: 2:1 is gentle, 4:1 is firm, 10:1 is very firm.
- **Attack** is how quickly it reacts: 0.1 to 30 ms. A slower attack lets the first part of each hit through.
- **Release** is how quickly it lets go: 0.1 to 1.2 s, or **Auto**, which lets go quickly after a short hit and slowly after a long loud passage.
- **Make-up Gain** adds back the level that compressing took away.
- **Output Trim** (in the Output box) is a last level change from -24 to +24 dB, applied after everything else; it is separate from Make-up Gain. **Auto Gain** keeps the loudness the same as the sound going in, correcting by up to 12 dB either way after listening for about two seconds, so compressing harder is not judged better just because it is louder. Both start neutral (0 dB, off), so projects saved before they existed sound exactly as they did.

  ![The Output box](../docs/screenshots/sui-16-bus-compressor-output-panel-after.png)

  *A real screenshot, rendered by the test executable (`BusCompressorTests --screenshot <file>`).*

The needle meter in the middle of the metering zone is the **Gain Reduction** meter (audio-plugins#371): the needle rests at **0** on the right, meaning no reduction, and swings left as the compressor turns the level down, to 20 dB at the left end; past 10 dB the scale turns red. The first few decibels, where a bus compressor usually works, have the most room on the scale. The exact figure is printed under the meter. At the far right, as in every Songsmith plugin, one box headed **Output** holds a tall **Gain Reduction** bar, the **Output** meter (left and right channels, clip warning, held peak; sample peak after the compressor, Make-up Gain, Auto Gain, Output Trim and Bypass, not true peak), a small **Output Trim** knob with its dB value (hover over it to see its name; there is no caption under it, as in every Songsmith plugin) and an **Auto Gain** button (songsmithstudio#16). Also: **Bypass** at the top right, **Undo** and **Redo**, a **Preset** menu with five starting points and your own saved presets, and **Processing Load** at the bottom left.

## One level meter, at the far right (audio-plugins#395)

| Before (0.5.91) | After |
|---|---|
| ![before](docs/images/bus-395/before.png) | ![after](docs/images/bus-395/after.png) |

*Real screenshots rendered by the test executable (`BusCompressorTests --screenshot <file>`); 200 %: [docs/images/bus-395/after-200.png](docs/images/bus-395/after-200.png).*

- The separate stereo meter between the needle meter and the Output section has gone. It showed the level coming in, but it looked like a second Output meter. The **Output** meter in the Output section at the far right, beside the **Gain Reduction** bar, Output Trim and Auto Gain, is the only level meter now.
- The needle meter, its readout, **Set Levels** and **Target** are centred in the space it left. Nothing about the sound, the controls, the presets or the saved state changed.
- The Optical Leveller was checked too: it already has only the Output meter in its Output section, so it is unchanged, and a test now keeps both plugins to one level meter.

## Set Levels, Dither and Oversampling, and one console finish (audio-plugins#393)

| Before (0.5.90) | After |
|---|---|
| ![before](docs/images/bus-393/before.png) | ![after](docs/images/bus-393/after.png) |

*Real screenshots rendered by the test executable (`BusCompressorTests --screenshot <file>`); 200 %: [docs/images/bus-393/after-200.png](docs/images/bus-393/after-200.png).*

- **Set Levels** sits under the needle meter, with its **Target** beside it (-2.0 dB, meaning 2 dB of gain reduction, by default; click it to type another value, and it is saved with the session). Press Set Levels, play a typical part of the song, then Finish Listening: the plugin replays what it heard through its own compressor, with your Ratio, Attack and Release, and suggests the **Threshold** that gives the Target on average. Nothing changes until you press **Apply**, which is one Undo step; Cancel or Escape changes nothing. It is the same panel and wording as the Optical Leveller's Set Levels. If Threshold, Ratio, Attack or Release change while it listens, it asks you to try again rather than suggest something that no longer fits.
- **Dither** (Off, 16-bit, 24-bit) and **Oversampling** (Off, 2×, 4×) are on a new plain row directly under the title bar, outside the textured panels, with Oversampling right under **Bypass** (which stays at the top right), as in the other plugins. Dither is the suite's final-stage dither, last before Bypass, so the untouched sound when bypassed is never dithered; use it only when this plugin is the last thing before your final export at that bit depth. Oversampling runs the compressor at two or four times the sample rate, so its fast gain changes add less harshness to bright sounds; it adds a little delay, which is reported to your recording program, and Bypass is delayed by the same amount so it lines up. Both are Off by default, starting points never change them, and projects saved before they existed open with them off and sound exactly the same.
- **One finish:** the metering zone and the Output section now have the control panel's brushed graphite instead of a near-black box, still set slightly into the surface. The meters' scales and numbers are printed in a light ink that reads on it (5:1 contrast or more). The window is one row taller for the new row; its width and the 75 % to 300 % range are unchanged.

Tests: the audio-plugins#393 checks in `BusCompressorTests` (Dither and Oversampling processing, older sessions, latency, aligned Bypass, a click-free switch; Set Levels accuracy within 0.6 dB on a moving programme, the saved target and the full Apply and Undo flow; and the row, the Set Levels controls and the finish at every size). Not yet verified in a DAW.

## A feedback compressor, as the original (audio-plugins#397)

| Before (0.5.92) | After |
|---|---|
| ![before](docs/images/bus-397/before.png) | ![after](docs/images/bus-397/after.png) |

*Real screenshots rendered by the test executable (`BusCompressorTests --screenshot <file>`). The only visible change is +15 on the Threshold knob.*

- The compressor now listens to its own output, as the SSL G series bus compressor does, so above the threshold it pulls the gain down faster than the Attack setting alone, more so at higher ratios (at 4:1, 3 ms reaches 63 % in about 0.75 ms).
- The knee is wider at lower ratios, so 2:1 starts compressing a little earlier, as published for the original.
- **Threshold** goes from -15 to +15 (it stopped at +10).
- Settings are unchanged, but projects sound a little different. [docs/engine.md](docs/engine.md) has the details, and a test compares the engine with every published figure.

## The preset menu (audio-plugins#402)

The **Preset** menu is laid out as in Songsmith EQ: **Save**, **Save As...**, **Delete** and **Reveal preset folder** first, then the five starting points in submenus by use (**Drums**: Drum Bus Punch and Drum Bus Heavy Control; **Vocals**: Vocal Group Glue; **Mix Bus and Mastering**: Mix Bus Glue and Finished Mix Gentle Glue), then **User Presets**. The name of the preset in use is shown in the box; choosing it again reloads it, and Up and Down step through the starting points. No starting point was added or changed: see [starting-points-402.md](../shared/docs/starting-points-402.md).

## Auto release now follows the console's own timing network, in new sessions (audio-plugins#410)

**Auto** release in a **new** session works as the SSL console's does, from its timing network (a small and a large capacitor with resistors across them, on the console's own drawing). After a short push (a drum hit, a transient) it lets go in a few hundredths of a second; the longer the compressor has been holding the level down, the slower it lets go, because the large capacitor has charged up too. **Sessions saved before keep the Auto release they were mixed with**, so nothing you have already mixed changes. There is no new control and nothing on screen changes. The four fixed release steps are unchanged.

- **What you will hear in a new session:** a short push lets go in about 40 milliseconds to half (the earlier Auto: about 70 ms); after a push of 2 seconds or more, half of the reduction takes over 2 seconds to let go and the last tenth takes seconds more (the earlier Auto never took more than about 1.2 seconds). So on sustained, loud material Auto now lets the level back up much more slowly than before, and on drums it recovers faster.
- **What to do:** nothing. If a new session's Auto sounds too slow on a sustained part, choose the 1.2 s step; if it sounds too quick on drums, choose 0.3 s. An older session still has the earlier Auto.
- **Unverified:** the figures come from the drawing's part values, which were read by Claude from a scan and not yet checked by a person ([docs/hardware-reference/circuits/ssl-g-bus](../docs/hardware-reference/circuits/ssl-g-bus/README.md)). The real unit's Auto may not be as slow as the passive network alone suggests, and it has not been compared with a real unit or tried in a DAW.
- The knee is unchanged: the drawing's diode threshold moves where the detector starts, not how wide the knee is.

## Where the numbers come from

The steps of Ratio, Attack and Release, the Threshold's -15 to +15, the Make-up Gain's 0 to 15 dB and the feedback design follow the published hardware (audio-plugins#397), and a test compares the engine with each (`Tests/ReferenceTests.cpp`). The Threshold dial's scale, the knee widths, the detector and how Auto release works are Songsmith design choices. [docs/engine.md](docs/engine.md) lists which is which, with the test for each, and says which published figures could not be confirmed. [docs/presets.md](docs/presets.md) records where the starting points come from.

It does not model the console's circuits or a sidechain filter, so it compresses without adding that colour.

## Not yet verified

Not tried in a real DAW, no level-matched listening notes yet, and Joe Gilder's tutorials have not been watched. See the checklist in [docs/presets.md](docs/presets.md).

## Build and test

```powershell
cmake -S bus-compressor -B bus-compressor/build -G "Visual Studio 18 2026" -A x64 -DJUCE_DIR=C:/dev/JUCE
cmake --build bus-compressor/build --config Release
.\bus-compressor\build\BusCompressorTests_artefacts\Release\BusCompressorTests.exe
```


**SUI-23, before and after the far-right meters** (real screenshots at 200 %, rendered by the test executable):

| Before | After |
|---|---|
| ![before](docs/images/sui-23-before-mix-bus-glue.png) | ![after](docs/images/editor-mix-bus-glue.png) |

## Set Levels asks which bus you are compressing first (audio-plugins#435)

Set Levels now opens a short setup before it listens. Choose a **Bus or use** from the drop-down (Songsmith EQ's pictures: General, Master Bus, Mix Bus, Drum Bus, Vocal Bus, Guitar Bus, Keyboard Bus and Parallel Drum Compression) and it fills in a **Target average gain reduction**. Type your own number and the bus becomes **Custom**; choosing a named bus replaces the number, and choosing Custom keeps it. Then press **Start Listening**. It starts on the Target you already have (General, -2.0 dB, the first time), and the Target beside the button and the one in the setup are the same number, saved with the session.

| Use | Average gain reduction |
|---|---:|
| General | -2.0 dB |
| Master Bus | -1.0 dB |
| Mix Bus | -1.5 dB |
| Drum Bus | -2.0 dB |
| Vocal Bus | -2.0 dB |
| Guitar Bus | -1.5 dB |
| Keyboard Bus | -1.0 dB |
| Parallel Drum Compression | -6.0 dB |

These are Songsmith starting points, informed by Universal Audio's SSL G Bus manual, which suggests 1 to 2 dB of average reduction for typical mix use. Parallel Drum Compression is a heavy, creative amount: use it only when the compressed drums are blended with the uncompressed drums, outside this plugin. The target is an **average** over the sound you played. The **Threshold** is solved from the recording with the Ratio, Attack and Release you have now; only Threshold is written, and only on Apply. A typed target outside 0 to 20 dB, or text that is not a number, is refused with a message and the old target stays. Not yet verified in a DAW.

![The Set Levels setup](docs/images/bus-435-setup.png)
