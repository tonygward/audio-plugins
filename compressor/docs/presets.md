# Songsmith Compressor presets

The four factory presets are in `Source/CompPresets.h`. They are starting points for a first listen, named for what they are used for, not copies of anyone's settings.

| Preset | Threshold | Ratio | Attack | Release | Knee | Where the numbers come from |
|---|---|---|---|---|---|---|
| Acoustic Guitar | -42 dB | 1.3:1 | 30 ms | 50 ms | 12 dB | Follows the idea in Joe Gilder's 2018 video on gentle, steady compression: a low threshold, a ratio around 1.2 to 1.5, about 30 ms attack and 50 ms release ([video](https://www.youtube.com/watch?v=d7vHaydnTuQ&t=190s), [notes](https://github.com/tonygward/music-recording/blob/main/techniques/joe-gilder.md)). The threshold is well down so the ratio does the work, as in the source: about 6 dB of reduction on the test tone (audio-plugins#437; it was -30 dB, about 3 dB). The knee is a Songsmith choice. |
| Lead Vocal Control | -24 dB | 3:1 | 8 ms | 120 ms | 9 dB | Songsmith starting point, the lighter option; the tooltip points to Firm Vocal Control for firmer control (audio-plugins#437). |
| Drum Bus Glue | -14 dB | 3:1 | 30 ms | 100 ms | 6 dB | A drum bus ratio of 3:1 to 4:1 with the mix bus timing (audio-plugins#437; it was 2:1 at -18 dB). The threshold is raised with the ratio so the level on the test tone stays within 2 dB. |
| Gentle Level Smoothing | -20 dB | 1.5:1 | 20 ms | 150 ms | 12 dB | Songsmith starting point. |

All four use Auto Makeup and Mix at 100%, and loading any preset switches Analog Warmth off, so a preset is always the clean compressor until you choose otherwise.

- **Names:** the Acoustic Guitar preset keeps that plain name. The tutorial's own wording and the presenter's name stay in this note and are not shown in the plugin.
- **Not endorsed:** nothing here says Joe Gilder or any other educator endorses the plugin.
- **Not verified by ear:** no listening check on real guitar, vocal or drum recordings has been done, so the settings other than the published ratio and timing are unverified. They are meant to be adjusted by ear, and each preset's tooltip says so.
- **Preset research** for further presets continues under ACOMP-13 (#233).

Tests: `Factory presets` in `Tests/CompressorTests.cpp` check the names are unique and plain, the values are in range, Acoustic Guitar has the published ratio and timing, and loading a preset is one Undo step and leaves Bypass alone.

## Starting points and the preset menu (audio-plugins#402)

Added: **Bass Guitar**, **Firm Vocal Control**, **Vocal Finishing**, **Backing Vocal Smoothing** and **Electric Guitar Bus Smoothing**, each level-checked within 2 dB by `CompressorStartingPointTests`. The Compressor also gained your own presets (Save, Save As, Delete). Every earlier starting point keeps its name, settings and place, so saved sessions, host program numbers and your own preset files are unaffected. The sources (video, timestamp, settings and how they were interpreted) are in [starting-points-402.md](../../shared/docs/starting-points-402.md).

- [ ] Not yet verified by ear: listen to each new starting point on real material, level-matched, in a DAW.

## Checked against the tutorials (December 2026)

The four original starting points were compared with the transcripts in [preset-review-against-transcripts.md](../../shared/docs/preset-review-against-transcripts.md).

- **Acoustic Guitar:** the ratio and times match the source. The method does not: the source sets the threshold all the way down and then raises the ratio, and reaches about 6.5 dB of reduction ([4:50](https://www.youtube.com/watch?v=d7vHaydnTuQ&t=290s)). Here the threshold is −30 dB with a 12 dB knee (about 3 dB on the test tone, static estimate), and the tooltip says to lower the threshold until the meter moves a little.
- **Lead Vocal Control:** the tooltip's "a few decibels … is usually plenty" goes against every vocal source, which asks for 5–10 dB or more. Firm Vocal Control (#402) follows the sources.
- **Drum Bus Glue:** 2:1, 30 ms and 100 ms is his mix bus setting. His drum bus settings are 3:1 to 4:1.
- **Changed (audio-plugins#437), keeping every index and name, so saved sessions, host program numbers and your own presets are unaffected (only what loading a starting point does changes):** Acoustic Guitar now works the way the source does (threshold -42 dB, ratio and times unchanged, about 6 dB of reduction on the test tone, output within 2 dB of the input) and its tooltip says "always working a little"; Lead Vocal Control's tooltip no longer promises "a few decibels" and points to Firm Vocal Control (settings kept: the owner can move them closer later); Drum Bus Glue is 3:1 (threshold -14 dB, level-matched within 2 dB on the test tone). Not yet verified by ear.
- Follow-up: [COMP-05](https://github.com/tonygward/audio-plugins/issues/437).
