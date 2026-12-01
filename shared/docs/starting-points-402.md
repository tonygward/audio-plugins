# Starting points and preset menus across the suite (audio-plugins#402)

This audit checks every plugin's starting points against the mixing literature in `tonygward/music-recording`, adds only the ones that were genuinely missing, and gives every plugin Songsmith EQ's preset menu. It replaces the evidence gaps listed in [preset-library-audit.md](preset-library-audit.md) and [joe-gilder-preset-research.md](../../analog-compressor/docs/joe-gilder-preset-research.md): this time the sources were read.

## Sources and how they were read

- **Read in full or at the cited passages:** `techniques/joe-gilder.md`, the `mixing/` notes, and the archived transcripts in `transcripts/` (Joe Gilder · Home Studio Corner, Green Light Sound and others). They were read from the `music-recording` repository at `origin/main` on 30 November 2026.
- **Citations:** each one gives the transcript (by date and title), its timestamp, and the YouTube link at that moment, so it can be checked. The transcripts are auto-generated captions; every number used below was checked in the caption text.
- **Columns:** "Source" is what the source says. "Songsmith" is what we chose where the source gives no number, or where the plugin cannot do exactly what the source does. A starting point never uses a person's or a product's name. The credit stays here, in provenance only.
- **Not done:** no starting point has been auditioned on real material or tried in a DAW. Listening checks are still to do. The automated tests measure each new one on the suite's steady tone (−18 dBFS RMS).

## Per-plugin inventory

"Kept" means unchanged: same index, name and settings. New entries are appended, so every saved session, host program number and user preset still recalls exactly what it did.

| Plugin | Before | Added | Not added (and why) |
|---|---|---|---|
| Songsmith EQ | 27 (24 listed) | **Vocals - De-essing** (index 27) | Spring reverb clean-up: already the *Reverb Return* starting point (200 Hz high-pass, 4.8 kHz cut loaded off) |
| Songsmith Compressor | 4 | **Bass Guitar**, **Firm Vocal Control**, **Vocal Finishing**, **Backing Vocal Smoothing**, **Electric Guitar Bus Smoothing** (4–8) | Electric Guitar Sustain: no source |
| Analog Compressor | 4 | **Vocal Peaks Before Levelling**, **Kick Drum Ring Control** (4–5) | Slow, low-ratio "smoothing": the FET has no ratio under 4:1 (2:1 only on the 1176AE) and no attack slower than 0.8 ms, so it would misrepresent the source. Electric guitar and backing vocals: no FET-specific source |
| Optical Leveller | 4 | **Second-Stage Vocal Levelling**, **Backing Vocal Smoothing** (4–5) | |
| Analog Desk | 8 | **Backing Vocals Smooth and Airy**, **Electric Guitar Clarity**, **Bass Guitar Grit and Presence** (8–10) | A vocal with "EQ after compression": the strip already compresses before its EQ by default, so *Lead Vocal Presence and Control* already does this. Keys and toms: no source for a channel-strip setting (the EQ's tom starting points come from Tony's own mixes) |
| Passive EQ | 19 | **Electric Guitar Bus Warmth** (19) | Backing vocal air and vocal presence: already *Lead Vocal Air* and *Lead Vocal Presence*. Bass definition: already *Bass Definition* |
| Bus Compressor | 5 | none | The suite's "butter" bus glue needs 1.2–1.5:1; this compressor's lowest ratio is 2:1. Backing vocal bus: already *Vocal Group Glue*. Keys and acoustic bus: no source |
| Maximiser | 3 | **Dynamic Song Mastering** (3) | Delivery presets for particular services: a loudness level is a reference, not a requirement, so none is presented as a target |
| Plugin Analyzer, Audio Analyzer | none | none | They measure and never change the sound |

## Source for each addition

### Songsmith Compressor

| Starting point | Settings | Source | Songsmith choice | Listening cue (in the plugin) |
|---|---|---|---|---|
| Bass Guitar | 4:1, attack 30 ms, release 60 ms, threshold −26 dB, knee 6 dB, Auto Makeup | *2020-10-23 How to Mix #Bass*, [9:07](https://www.youtube.com/watch?v=CwyOBwOAsoQ&t=547s): "pretty slow on the attacks we let some of that thump come through … like four to one". `techniques/joe-gilder.md`: "slow attack … fast release, about 4:1" | The milliseconds and threshold (no numbers in the source) | Notes even, pick still heard; lengthen Release if low notes wobble |
| Firm Vocal Control | 3.5:1, attack 15 ms, release 15 ms, threshold −26 dB | *2023-05-17 Vocal Compression Mistakes*, [2:04](https://www.youtube.com/watch?v=soC_h30NsNI&t=124s): "attack and release about like 10 20 milliseconds … ratio … somewhere three or four … a decent amount of bouncy bounce on the gain reduction meter" | Mid-points of the ranges | Meter moving on every phrase; EQ after it ([4:37](https://www.youtube.com/watch?v=soC_h30NsNI&t=277s)) |
| Vocal Finishing | 1.2:1, attack 30 ms, release 30 ms, threshold −48 dB, knee 12 dB | *2025-07-16 The 5-Plugin Vocal Chain*, [9:54–10:25](https://www.youtube.com/watch?v=3Z_7G3vsN8E&t=594s): "Attack 30 milliseconds, release 30 milliseconds. This is at the end of your chain … threshold all [the way] down … about 5 dB of gain reduction … about 1.2 to one" | The threshold is set so the test tone shows the source's 5 dB (it measures **5.0 dB**) | Barely heard; last in the chain |
| Backing Vocal Smoothing | 1.3:1, attack 30 ms, release 50 ms, threshold −32 dB, knee 12 dB | *2018-02-19 How to Mix Acoustic Guitar - Butter Compression*, [3:42](https://www.youtube.com/watch?v=d7vHaydnTuQ&t=222s) ("30 and 50 milliseconds"), [4:13](https://www.youtube.com/watch?v=d7vHaydnTuQ&t=253s) ("1.2 to 1 … no more than like 1.5 to 1") and [6:22](https://www.youtube.com/watch?v=d7vHaydnTuQ&t=382s) ("you can use it on vocals background vocals … your electric guitar buss") | 1.3:1 (as the existing Acoustic Guitar starting point); the threshold | A little reduction all the time |
| Electric Guitar Bus Smoothing | 1.2:1, attack 30 ms, release 30 ms, threshold −34 dB, knee 12 dB | *2018-07-24 How to Mix Bass and Guitars (Mix Together S3 Ep 8)*, [49:11–49:42](https://www.youtube.com/watch?v=OFCmvfHNmVo&t=2951s): on clean electric guitars, "ratio all the way down … threshold all the way down … 30 30 or something like that … one point one or one point two to one". Also Butter Compression 6:22 above | The threshold | Fuller, steadier; raise Threshold if the strumming loses its bite |

Measured on the test tone, Gain Reduction and output against input: Bass Guitar 7.9 dB (−1.8 dB), Firm Vocal Control 6.6 dB (−0.8 dB), Vocal Finishing 5.0 dB (0.0 dB), Backing Vocal Smoothing 3.6 dB (−0.4 dB), Electric Guitar Bus Smoothing 2.8 dB (−0.1 dB). The test holds each new one within 2 dB of the input.

### Analog Compressor

| Starting point | Settings | Source | Songsmith choice |
|---|---|---|---|
| Vocal Peaks Before Levelling | 12:1, Attack 6, Release 6, Input 0 dB, Output +2 dB, Black | Green Light Sound, *2022-03-07 Classic Vocal Compressors: The 1176 & LA-2A*, [1:00](https://www.youtube.com/watch?v=vH21AS1NRBY&t=60s) ("a fairly fast attack and release … shaving off the top 2 or 3 db in the loudest"), [4:39](https://www.youtube.com/watch?v=vH21AS1NRBY&t=279s) ("the 12 to 1 ratio just like the 1176 had") and [8:48](https://www.youtube.com/watch?v=vH21AS1NRBY&t=528s) ("shaving the peaks first controlling levels second") | Input and Output |
| Kick Drum Ring Control | 4:1, Attack 1 (the slowest, 0.8 ms), Release 2 (slow), Input +4 dB, Output +3.1 dB, Black | Joe Gilder, *2013-05-15 Compressing Drums - Attack*, [2:47](https://www.youtube.com/watch?v=Etl0mmX7nxk&t=167s) (a slower attack lets the hit through), and *2013-05-22 Compressing Kick Drum - The Release/Tone Knob*, [2:05](https://www.youtube.com/watch?v=lZBJIvIX_6Y&t=125s) (a longer release turns down the ring after the hit) | The FET's slowest attack stands in for the source's slower one; this compressor cannot go slower |

### Optical Leveller

| Starting point | Settings | Source | Songsmith choice |
|---|---|---|---|
| Second-Stage Vocal Levelling | Compress, Peak Reduction 66, Gain +6.5 dB | Green Light Sound (above), [1:32](https://www.youtube.com/watch?v=vH21AS1NRBY&t=92s): the optical stage "can be pushed pretty hard … past 7 db of gain reduction … without sounding bad" | Peak Reduction and Gain, set for about 5–7 dB on loud lines |
| Backing Vocal Smoothing | Compress, Peak Reduction 42, Gain +1.5 dB | Butter Compression 6:22 above (gentle, constant compression for backing vocals) | Gentle smoothing done with an optical leveller instead of a low ratio, which this unit has no knob for: an interpretation |

### Analog Desk

| Starting point | Settings | Source | Songsmith choice |
|---|---|---|---|
| Backing Vocals Smooth and Airy | High-pass 90 Hz; Low shelf 200 Hz −4 dB; Low-Mid 500 Hz −3 dB, Q 0.8; High shelf 8 kHz +2.5 dB; compressor 1.3:1, threshold −34 dBFS, release 0.1 s, make-up +2 dB | EQ: the EQ's *Backing Vocals* starting point (*2018-08-30*, 2:11 "boost the top end", 3:19 high-pass at 200 Hz; see `eq/docs/starting-points.md`). Compression: Butter Compression 6:22 | The console's automatic attack stands in for 30 ms; its release is 0.1 s at the shortest |
| Electric Guitar Clarity | High-pass 80 Hz; Low-Mid 200 Hz −2.5 dB, Q 1.2; High-Mid 2.5 kHz −2 dB, Q 0.9 | *2026-09-09 How to EQ Electric Guitar*, [2:05](https://www.youtube.com/watch?v=QpqSaqemsSI&t=125s) ("down here in the lows, like below 80 hertz") and [3:40](https://www.youtube.com/watch?v=QpqSaqemsSI&t=220s) ("a little too bright … I pulled down this range"); the EQ's *Electric Guitar* starting point | 200 Hz is the Low-Mid band's lowest (the EQ uses 175 Hz) |
| Bass Guitar Grit and Presence | Drive 35 %; high-pass 30 Hz; Low-Mid 250 Hz −2 dB; High-Mid 1.5 kHz +2.5 dB; compressor 4:1, release 0.1 s, make-up +3 dB | *2021-05-20 How to Make Bass Cut Through*, [2:41–3:43](https://www.youtube.com/watch?v=E26i8NNYQ8Y&t=161s) (a little buzz "helps the bass cut through … add distortion … to give it some grit"); *2020-10-23 How to Mix #Bass* (boxy mids around 200–250 Hz; 4:1); EQ *Bass Guitar* (1–3 kHz "clickiness", 2026-09-08) | Drive amount; the 1.5 kHz lift |

### Passive EQ

| Starting point | Settings | Source | Songsmith choice |
|---|---|---|---|
| Electric Guitar Bus Warmth | Mid Shaper: Low-Mid Boost 300 Hz +2 dB | *2026-09-09 How to EQ Electric Guitar*, [3:40](https://www.youtube.com/watch?v=QpqSaqemsSI&t=220s): "on the overall guitar bus, there's something magical that happens around 360 hertz … high enough to where it's not necessarily muddy … low enough … to add some warmth" | 300 Hz is the MEQ-5's nearest position to 360 Hz |

### Songsmith EQ

| Starting point | Settings | Source | Songsmith choice |
|---|---|---|---|
| Vocals - De-essing (index 27) | One dynamic bell at 7 kHz, Q 3, range −6 dB, threshold −30 dB (high enough that pink noise moves the level by only 0.04 dB; the hint says to lower it), static gain 0 | *2023-05-17 Vocal Compression Mistakes*, [8:59](https://www.youtube.com/watch?v=soC_h30NsNI&t=539s) ("where the sibilance happens … probably six to eight K") and [9:30–10:00](https://www.youtube.com/watch?v=soC_h30NsNI&t=570s) (pull it down until the singer almost lisps, then back up by ear) | Q, range and threshold |

### Maximiser

| Starting point | Settings | Source | Songsmith choice |
|---|---|---|---|
| Dynamic Song Mastering | Threshold −4 dB, Output Ceiling −1 dB, true peak, release 100 ms, Auto Release off, Dither off | *2015-08-31 S1-088 Quick Mastering Setup Overview*, [1:37](https://www.youtube.com/watch?v=Cbef-SoW68U&t=97s) ("ceiling of negative one … release of 100 milliseconds"); *2015-08-26 S1-066 My Favorite S1 Plugins - Limiter*, [2:36](https://www.youtube.com/watch?v=f8RafzwLuYo&t=156s) ("only getting four or so dB of limiting … on big kick drum and snare hits") and [3:07](https://www.youtube.com/watch?v=f8RafzwLuYo&t=187s) ("getting up to 8 dB … a little too much") | +4 dB; true peak |

## Duplicates and unverified claims rejected

- **"He also uses butter compression on backing vocals"** (`techniques/joe-gilder.md`) is now confirmed by Butter Compression 6:22. It was unverified before.
- **Spring reverb clean-up** (200 Hz high-pass and 4.8 kHz cut, *5 Rules of Reverb* 8:16) is the EQ's existing *Reverb Return* starting point, so nothing was added.
- **Upright bass "butter" experiment** (*2017-05-01*, 10:45): the source calls it an experiment, so it is not a starting point.
- **Analog Compressor, Acoustic Guitar Smoothing (Lindell):** still pending, as `docs/models.md` records. Its tutorial settings were not among these sources.

## The preset menu (every plugin)

Songsmith EQ's menu is the reference (`eq/Source/PresetBar.cpp`), and the other eight plugins now follow it through `shared/Source/SongsmithPresetMenu.h`:

```
Save                    (replaces the user preset in use; greyed out otherwise)
Save As...              (asks before replacing; refuses a starting point's name)
Delete                  (the user preset in use, after asking)
Reveal preset folder
--- Starting Points ---
Drums  >  Bass  >  Guitars  >  Vocals  >  Mix Bus and Mastering  >  Effects  >  Utility  >   (only groups with entries)
--- User Presets ---
your presets, or "(none yet: use Save As)"
```

- **Item numbers:** a starting point's item is its factory index plus one, as before. The groups are a view, so no index changed.
- **Group words:** the EQ's own groups are unchanged (Drums, Guitars, Vocals, Effects, General). Elsewhere, groups use the issue's words in the EQ's Title Case. The Passive EQ's "Guitar" became "Guitars" to match.
- **Your own presets in the Compressor and Maximiser:** these two had none, and now save, load and delete them as the others do (`shared/Source/SongsmithUserPresets.h`), in `Songsmith Studio/<plugin>/Presets`. A preset holds the sound settings only, never Bypass, Dither, Oversampling or the window size.
- **The preset in use:** its name is shown at full strength, and choosing the same entry again loads it again.
- **Arrow keys:** with the preset box focused, Up and Down step through the starting points in menu order (as the Passive EQ's grouped menu always did) and stop at the ends; they never land on Save or Delete.

| Plugin | Groups (starting points) |
|---|---|
| EQ | Drums (7) · Guitars (7) · Vocals (5) · Effects (3) · General (3) |
| Compressor | Drums (Drum Bus Glue) · Bass (Bass Guitar) · Guitars (Acoustic Guitar, Electric Guitar Bus Smoothing) · Vocals (Lead Vocal Control, Firm Vocal Control, Vocal Finishing, Backing Vocal Smoothing) · Utility (Gentle Level Smoothing) |
| Analog Compressor | Drums (Drum Room, Kick Drum Ring Control) · Bass (Bass Guitar) · Guitars (Acoustic Guitar) · Vocals (Lead Vocal Control, Vocal Peaks Before Levelling) |
| Optical Leveller | Drums (Drum Room Control) · Bass (Bass Guitar Levelling) · Guitars (Acoustic Guitar Smoothing) · Vocals (Lead Vocal Levelling, Second-Stage Vocal Levelling, Backing Vocal Smoothing) |
| Analog Desk | Drums (Kick Drum Punch, Snare Crack and Control, Drum Room Cleanup) · Bass (Bass Guitar Solid Low End, Bass Guitar Grit and Presence) · Guitars (Acoustic Guitar Clarity, Electric Guitar Clarity) · Vocals (Lead Vocal Presence and Control, Backing Vocals Smooth and Airy) · Mix Bus and Mastering (Mix Bus Gentle Glue) · Effects (Warm Saturation) |
| Passive EQ | Drums · Bass · Guitars · Vocals · Mix Bus and Mastering · Utility (as before, plus Electric Guitar Bus Warmth in Guitars) |
| Bus Compressor | Drums (Drum Bus Punch, Drum Bus Heavy Control) · Vocals (Vocal Group Glue) · Mix Bus and Mastering (Mix Bus Glue, Finished Mix Gentle Glue) |
| Maximiser | Mix Bus and Mastering (Mix Bus, Demo Loudness, Final Export, Dynamic Song Mastering) |

## Tests

- **Menu layout** (`shared/Tests/SongsmithPresetMenuTests.h`), run in every plugin with the shared menu:
  - the four actions come first, then Starting Points as submenus only, then User Presets;
  - group names are from the suite's list, each used once;
  - every starting point appears exactly once, under its index plus one, with its exact name;
  - no person's or hardware name appears in a starting point's name.
- **Your presets:**
  - Save As writes a preset, refuses a starting point's name in any capitals, and lists it under User Presets;
  - choosing it loads it back, and Save replaces it;
  - a damaged file is refused with a message.
  - This runs in all eight plugins with the shared menu, including the Compressor and the Maximiser, which are new to user presets.
- **Arrow keys:** Up and Down step through every starting point in menu order and stop at the ends (all eight plugins).
- **Each new starting point:**
  - it has its sourced settings and loads in one Undo step;
  - it leaves Bypass, Dither and Oversampling alone;
  - it is remembered with the session;
  - its output level on the −18 dBFS RMS tone is held within 2 dB of the input, wherever the plugin's own tests already level-match starting points.
- **Still to do:** listening on real material, level-matched, in a DAW.
