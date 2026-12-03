# Songsmith Compressor

A simple, clear compressor: it turns the louder parts of a sound down so the level stays more even. It is separate from [Songsmith Analog Compressor](../analog-compressor/README.md), which is modelled on a fast, analogue-style design. Songsmith Compressor has ordinary Threshold, Ratio, Attack and Release controls and, unless you switch on Analog Warmth, no analogue character, so it is a good choice when you want to smooth a sound without changing its tone.

![Songsmith Compressor](docs/images/comp-02/compressor.png)

## What you see

A graph of the last 8 seconds fills the window: **grey is the sound going in, red is the sound coming out**. When the red line falls below the grey one, the compressor is turning the level down. The dashed line is your Threshold. **Pause** holds the picture so you can look at it; the sound carries on.

The controls float in a panel on the graph. Drag it by its background to move it out of the way; it remembers where you put it. On the right, one box headed **Output** holds **Gain Reduction** (how much the level is being turned down), the output meter (the same one as in Songsmith EQ: each channel, and the held peak with a CLIP warning), a small **Output Trim** knob and an **Auto Gain** button (songsmithstudio#16).

## Controls

- **Threshold:** the level above which the sound is turned down. Lower it to compress more of the sound.
- **Ratio:** how firmly the sound above Threshold is turned down. Near 1 to 1 is very gentle; higher is firmer.
- **Attack:** how quickly the turning down starts. A slower attack lets the start of each note through.
- **Release:** how quickly the sound returns to full level.
- **Knee:** how gradually the turning down begins around Threshold. 0 is abrupt; larger is smoother.
- **Makeup Gain** and **Auto Makeup:** raise the level after compression. Auto Makeup matches the level for a typical signal of -18 dBFS, so you do not have to; switch it off to set Makeup Gain yourself.
- **Output Trim** and **Auto Gain** (in the Output box): **Output Trim** is a last level change, from -24 to +24 dB, applied after everything else; it is separate from Makeup Gain. **Auto Gain** keeps the loudness the same as the sound going in, correcting by up to 12 dB either way after listening for about two seconds; with Auto Makeup on the level is already matched, so you rarely need both. Both start neutral (0 dB, off), so projects saved before they existed sound exactly as they did. While **Auto Gain** is on, the Output Trim knob is greyed out and cannot be turned, because Auto Gain is setting the level (audio-plugins#372); hover over it to see why. A trim you set earlier still applies on top of Auto Gain, so switching Auto Gain on or off never makes the level jump; switch Auto Gain off to change it. The knob has no caption under it: hover over it to see its name.

  ![Output panel](../docs/screenshots/sui-16-compressor-output-panel-after.png)

  *A real screenshot, rendered by the test executable (`CompressorTests --screenshot <file>`).*
- **Mix:** blends the compressed sound with the original, for parallel compression.
- **Model** (songsmithstudio#23): one dropdown at the bottom left of the floating panel with five choices, **Clean**, **Black**, **Blue**, **Anniversary** and **Lindell**. **Clean** is the Compressor's own transparent sound, with no analogue colour. The other four are the same four models, with the same code, as the [Songsmith Analog Compressor](../analog-compressor/README.md); they add a little smooth, rounded colour to the compressed sound (quiet and normal levels keep the same loudness, and only the loudest peaks are rounded off slightly). Choosing a model changes only the model: Threshold, Ratio, Attack, Release, Knee, Makeup Gain and Mix stay as you set them, and Undo puts the old choice back in one step. Hover the dropdown for what the model shown is for. Clean is the default, so leave it there if you want the sound to stay clean; there is no right or wrong setting, so choose by ear.
- **The panel's colours follow the model.** The floating panel's surface, outline, knob rings and lit buttons take the colours of the same model in the Songsmith Analog Compressor: amber for Black, blue with a stripe for Blue, deep navy with pinstripes for Anniversary, grey with fine lines for Lindell. Clean keeps the Compressor's teal. Any analogue model also gives the panel the fine brushed-metal texture. The graph, the meters and the title do not change colour.
- **Older projects:** a project saved with Analog Warmth off opens on **Clean**; one saved with Analog Warmth on and a model opens on that model; one saved with Analog Warmth on from before the models existed keeps its original sound, and the dropdown reads **Classic** until you choose a model. Nothing sounds different.

  ![Clean](../docs/screenshots/comp-23-look-0-after.png) ![Blue](../docs/screenshots/comp-23-look-2-after.png) ![Anniversary](../docs/screenshots/comp-23-look-3-after.png)

  *Real screenshots, rendered by the test executable (`CompressorTests --screenshot <file> --look 0` to `--look 4`).*
- **Preset:** starting points for a kind of sound: Acoustic Guitar, Lead Vocal Control, Drum Bus Glue, Gentle Level Smoothing, and (since audio-plugins#402) Bass Guitar, Firm Vocal Control, Vocal Finishing, Backing Vocal Smoothing and Electric Guitar Bus Smoothing. Adjust Threshold by ear afterwards. The **Preset** menu is laid out as in Songsmith EQ: **Save**, **Save As...**, **Delete** and **Reveal preset folder** first, then the **Starting Points** in one submenu per use (Drums, Bass, Guitars, Vocals and so on), then **User Presets**. The name of the preset in use is shown in the box; choosing it again reloads it, and Up and Down step through the starting points. You can now save your own presets too (**Save As...**); they are kept as `.sspreset` files in `Songsmith Studio/Songsmith Compressor/Presets` and never store Bypass, Dither, Oversampling or the window size. Where the new starting points come from: [starting-points-402.md](../shared/docs/starting-points-402.md).
  ![Songsmith Compressor with the Firm Vocal Control starting point](../docs/screenshots/comp-402-firm-vocal-control.png)

  *A real screenshot, rendered by the test executable (`CompressorTests --screenshot <file> --preset 5`). The name of the starting point in use is shown in the preset box.*
- **Undo, Redo and Bypass** work as in every Songsmith plugin.

The meters show the input and output peak and how much the compressor is turning the level down (Gain Reduction). The input and output meters show sample peak, not true peak. A red mark means a sample reached 0 dBFS; click a meter to clear it.

Do you need to do anything? Not much. Pick a preset, then move Threshold until Gain Reduction moves a little on the loud parts. If it never moves, the compressor is not changing the sound.

## Good to know

There is no latency, no look-ahead and no oversampling, including with Analog Warmth on.

This version has not yet been checked in a DAW.

More detail: [engine notes](docs/engine.md), [graph, panel and meters](docs/display.md), [preset notes](docs/presets.md).

## Dither and Oversampling (audio-plugins#401)

| Before | After |
|---|---|
| ![Songsmith Compressor, before](docs/images/comp-401/before.png) | ![Songsmith Compressor, after](docs/images/comp-401/after.png) |

*Real screenshots at 100 %, rendered by the test executable (`CompressorTests --screenshot <file>`); the "before" is 0.5.94.*

A new row under the title bar holds **Dither** and **Oversampling**, as in the other Songsmith plugins; the graph and the Output panel moved down to make room. Dither and Oversampling sit together at the right of the row under the title bar, outside the panel: Oversampling directly under Bypass, Dither directly to its left. Both are **Off** by default, so your projects sound exactly as before. **Dither** (Off, 16-bit, 24-bit) adds a very quiet noise before the output is rounded to 16 or 24 bits; turn it on only when this plugin is the last thing before an export at that bit depth. **Oversampling** (Off, 2×, 4×) runs the processing at two or four times the sample rate; it uses more processing power and adds a little delay, which the plugin tells your recording program about. Starting points and presets never change either. Here Oversampling runs the compressor, so its fast gain changes and Analog Warmth add less harshness to bright sounds.

## Building

```powershell
cmake -S compressor -B compressor/build -G "Visual Studio 18 2026" -A x64 -DJUCE_DIR=C:/dev/JUCE
cmake --build compressor/build --config Release
.\compressor\build\CompressorTests_artefacts\Release\CompressorTests.exe
```

## Output Trim while Auto Gain is on (audio-plugins#372)

| Auto Gain off | Auto Gain on: Output Trim greyed out |
|---|---|
| ![Auto Gain off](docs/images/comp-372/after.png) | ![Auto Gain on](docs/images/comp-372/after-auto-gain-on.png) |

*Real screenshots, rendered by the test executable (`CompressorTests --screenshot <file> [--auto-gain]`).*

The signal path is unchanged on purpose: in every Songsmith plugin, Output Trim is applied after Auto Gain and is not measured by it, so a trim set before switching Auto Gain on keeps its effect. Only the editor changed: the knob is disabled and dimmed while Auto Gain is on, and its tooltip says what the earlier setting is still doing. Host automation of Output Trim still works. Test: "audio-plugins#372" in `CompressorTests`. Not yet verified in a DAW.

## Set Levels (audio-plugins#435)

A new **Set Levels** button, on the left of the controls panel's bottom row beside the Model drop-down, finds a Threshold for you. It opens a short setup first: choose an **Instrument or use** (Songsmith EQ's pictures; General, Lead Vocals, Backing Vocals, Acoustic Guitar, Clean Electric Guitar, Distorted Electric Guitar, Bass Guitar, Piano, Keyboards, Strings, Kick Drum, Snare Drum, Drum Overheads or Custom) and it fills in a **Target peak gain reduction**; type your own and the use becomes Custom. Press **Start Listening**, play the loudest section, and finish listening. The plugin replays what it heard through its own engine with your Ratio, Attack, Release, Knee, Mix and Model, and suggests the Threshold. **Apply** writes only Threshold, as one Undo step; Cancel and Escape change nothing. It starts on General at 3 dB. How it measures, and the table, are in [docs/set-levels.md](docs/set-levels.md). Not yet verified in a DAW.

![The Set Levels setup (Snare Drum chosen)](docs/images/comp-435-setup.png)
