
## Dither (audio-plugins#401)

| Before | After |
|---|---|
| ![Songsmith EQ, before](docs/images/eq-401/before.png) | ![Songsmith EQ, after](docs/images/eq-401/after.png) |

*Real screenshots at 100 %, rendered by the test executable (`EQTests --screenshots <folder>`); the "before" is 0.5.94.*

**Dither** now sits directly to the left of **Oversampling**, at the right of the row under the title bar. Dither and Oversampling sit together at the right of the row under the title bar, outside the panel: Oversampling directly under Bypass, Dither directly to its left. Both are **Off** by default, so your projects sound exactly as before. **Dither** (Off, 16-bit, 24-bit) adds a very quiet noise before the output is rounded to 16 or 24 bits; turn it on only when this plugin is the last thing before an export at that bit depth. **Oversampling** (Off, 2×, 4×) runs the processing at two or four times the sample rate; it uses more processing power and adds a little delay, which the plugin tells your recording program about. Starting points and presets never change either.

## Mouse wheel on the graph (songsmithstudio#11)

What the wheel changes depends on the filter type of the band under the pointer (or the selected band), not on one fixed parameter:

| Band | The wheel changes | Step |
|---|---|---|
| High Pass, Low Pass (Low Cut, High Cut) | the slope | one supported value a notch: 6, 12, 18, 24, 36, 48 dB/oct (stops at both ends) |
| Bell, Low Shelf, High Shelf | the gain | 0.5 dB a notch, 0.1 dB with Shift, in the gain you see (it follows a Gain Scale saved in an older session); stops at the limits |
| Notch | the Q (its only adjustable shape) | as before |

Wheel up makes the slope steeper or the gain higher; wheel down the opposite. Frequency, on/off, the Q of a Bell or shelf and every other band are never touched. A touchpad's many small movements add up to one step; turning back starts again. One burst of wheel is one Undo step, and the change is a normal parameter change, so host automation, presets and the graph follow it. Tests: `MouseWheelTests` in `Tests/EQTests.cpp`. The on-screen hint reads "Mouse wheel: slope of a High Pass or Low Pass, gain of a Bell or shelf."

## The preset menu's type (audio-plugins#430)

The preset menu, and the EQ's other pop-up menus, were drawn in JUCE's default fonts (larger, with bold bright headings) because a pop-up menu started from a button takes no look and feel unless it is given one; the Analog Compressor's came from a combo box, which gives its menu the editor's. Each EQ menu now takes the editor's look and feel, and the preset menu uses the same row height as the Analog Compressor's. Nothing else about the menu changed. `EQTests --menu-screenshot <file> [--scale 2]` (and the same in `AnalogCompressorTests`) saves a picture of the menu as it is really drawn.

| Before | After | Analog Compressor (the reference) |
|---|---|---|
| ![Before](docs/images/eq-430-before.png) | ![After](docs/images/eq-430-after.png) | ![Analog Compressor](docs/images/eq-430-reference-compressor.png) |

Not yet verified in a DAW.
