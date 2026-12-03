# Set Levels (audio-plugins#435)

Set Levels suggests a Threshold from your own recording. It is the Analog Compressor's guided setup on the Songsmith Compressor's engine.

## What the target means

The sound you play is cut into **100 ms windows**. Each window's value is its **deepest gain reduction**. The target is the **90th percentile** of those values: the most gain reduction on the loudest peaks, so a few loud hits in a quiet passage count and one stray spike does not. This is exactly the Analog Compressor's statistic. It is **not** the average gain reduction, **not** the output level and **not** constant compression. (The Optical Leveller and the Bus Compressor aim for the average instead, and say so.)

A result within 1 dB either side of the target counts as reached. The target can be 0.5 to 20 dB.

## How it measures

1. **Capture.** While it listens, the audio thread only copies the incoming (dry) sound into a buffer allocated when playback was prepared: no allocation, locks or logging, and no parameter changes. It listens for up to 12 seconds and then stops on its own. Bypass does not stop it: the dry input is what it hears.
2. **Analysis.** On the message thread, the capture is replayed through a private copy of the plugin's own engine, with your Ratio, Attack, Release, Knee, Mix and Analog Warmth model, at the host's sample rate (Oversampling is not modelled). A lower Threshold always means more reduction, so it bisects between -60 dB and 0 dB and rounds to the knob's 0.1 dB step.
3. **Apply.** Only Threshold is written, as one Undo step, and only if nothing it measured with has changed since (Threshold, Ratio, Attack, Release, Knee, Analog Warmth, its model or Auto Makeup). Cancel and Escape change nothing.

## What is left alone

Ratio, Attack, Release, Knee, Mix, Analog Warmth, Bypass, Output Trim and Auto Gain are never changed. **Makeup Gain is never changed either.** With Auto Makeup on, the plugin recomputes its make-up from the new Threshold, so nothing is added twice; with it off, Makeup Gain stays where it was and the message says to listen to the level.

## Honest limits

- Silence, a capture shorter than 3 seconds, a sound too quiet to reach the target even at -60 dB, and a sound already reducing more than the target at 0 dB are each reported in plain words; the last two can still be applied.
- A recording that already reaches full scale is flagged.
- The table below is a set of Songsmith starting points chosen for the issue, informed by common compressor practice and the Analog Compressor's setup. They are not manufacturer figures and no source mandates them. You can type any target from 0.5 to 20 dB; the use then says Custom.

| Instrument or use | Peak gain reduction |
|---|---:|
| General | 3 dB |
| Lead Vocals | 5 dB |
| Backing Vocals | 6 dB |
| Acoustic Guitar | 3 dB |
| Clean Electric Guitar | 4 dB |
| Distorted Electric Guitar | 2 dB |
| Bass Guitar | 5 dB |
| Piano | 3 dB |
| Keyboards | 3 dB |
| Strings | 2 dB |
| Kick Drum | 4 dB |
| Snare Drum | 5 dB |
| Drum Overheads | 3 dB |

Tests: "Songsmith Compressor Set Levels (audio-plugins#435)" in `CompressorTests`, and the shared "Set Levels setup" checks that every plugin with Set Levels runs.
