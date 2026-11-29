# Songsmith Bus Compressor

A bus compressor that glues a mix or a group of sounds together, inspired by the SSL 4000 G series bus compressor, by Songsmith Studio, built with JUCE and CMake. It is an original design, not a clone, and isn't affiliated with or endorsed by Solid State Logic. Every Songsmith plugin shares one version number: see the [changelog](../CHANGELOG.md).

![Songsmith Bus Compressor with the Drum Bus Punch starting point: a control panel at the left, the metering zone at the right](docs/images/console-ui-after.png)

*A real screenshot at 200 %, rendered by the test executable (`BusCompressorTests --screenshot <file> --scale 2 --preset 2`).*

![Songsmith Bus Compressor with the Mix Bus Glue starting point](docs/images/editor-mix-bus-glue.png)

## The layout (songsmithstudio#10)

Two zones, like a console. The **control panel** at the left holds the five controls in a grid: **Threshold** and **Make-up Gain** on top, **Attack**, **Release** and **Ratio** below, with blue-capped knobs on a graphite panel. The **metering zone** at the right is recessed: the analogue **Gain Reduction** needle meter, then the suite's **Input** level meter, then the **Gain Reduction** bar and the **Output** meter at the far edge. Nothing about the sound, the controls' values, the presets or the saved state changed.

- **Input meter (new):** the level arriving, per channel, before the compressor, with the same clip warning and held peak as the Output meter, so you can see level in, gain reduction and level out together.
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

## Where the numbers come from

The steps of Ratio, Attack and Release follow the published values for the hardware. Everything else (the Threshold dial's scale, the knee, the detector, how Auto release works, the Make-up Gain range) is a Songsmith design choice. [docs/engine.md](docs/engine.md) lists which is which, with the test for each, and says which published figures could not be confirmed. [docs/presets.md](docs/presets.md) records where the starting points come from.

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
