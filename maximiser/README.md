# Songsmith Maximiser

A look-ahead brickwall maximiser built from the Waves L1 manuals' published behaviour. It is a sibling of `eq/` (JUCE + CMake).

## Set Levels at the bottom (audio-plugins#401)

| Before | After |
|---|---|
| ![Songsmith Maximiser, before](docs/images/max-401/before.png) | ![Songsmith Maximiser, after](docs/images/max-401/after.png) |

*Real screenshots at 100 %, rendered by the test executable (`MaximiserTests --screenshot <file>`); the "before" is 0.5.94.*

Between the faders, top to bottom: **Link**, the **Integrated LUFS** reading and its **Reset**, then **Set Levels** at the bottom. Dither and Oversampling were already on the row under Bypass, in the suite's place.

## Build and test

```
cmake -S maximiser -B maximiser/build -A x64 -DJUCE_DIR=C:/dev/JUCE
cmake --build maximiser/build --config Release --parallel 8
maximiser/build/MaximiserTests_artefacts/Release/MaximiserTests.exe
```

## Identity and parameters (step 01)

- VST3, Standalone, plus AU on Apple. AU: `aufx Mxlm Tnyw`. Bundle ID: `com.songsmithstudio.songsmithmaximiser`.
- Stable IDs (version 1): `threshold` (-30..0 dB, default 0), `ceiling` (-30..0 dB, default 0), `release` (0.01..1000 ms, log control, default 100 ms since MAX-10; it was 1 ms), `bypass` (host bypass, 20 ms cross-fade).
- **Finite dB floor (design choice):** the manual shows silence and full attenuation as minus infinity. Here every level/gain conversion stops at -120 dB, so meters, readouts and state never hold -inf or NaN (`Max::gainToDb`, `Max::dbToGain`; tested in "Finite dB floor").
- State is versioned (`version` = 1). Missing parameters restore to their defaults; out-of-range values are clamped; unknown IDs are ignored.
- Step 01 processing is transparent. The limiter arrives in step 02.

## Limiter (step 02)

`Source/BrickwallLimiter.h` holds the look-ahead sample-peak limiter. It can be tested without the plug-in.

- **Gain law (from the manual):** below Threshold the gain is a constant Output Ceiling − Threshold (dB). Above it, the limiter adds attenuation (≤ 0 dB) so no sample exceeds the ceiling. Tested in "T = -6, C = -1" and "Threshold / ceiling interaction".
- **Stereo:** one shared gain, driven by the louder channel, so the stereo image never shifts. Tested in "Stereo image".
- **Latency and Processing Load readouts:** the Processing Load switch at the far left of the strip along the bottom of the editor shows, when on, this instance's CPU use and the reported latency, for example "CPU 0.35%, Latency 1.8ms (84 samples)" at 48 kHz. The switch is a machine setting, not part of the session. Tested in "Latency and Processing Load".
- **Look-ahead (design choice):** 1.5 ms, rounded up to whole samples. That is 67 samples at 44.1 kHz, 72 at 48 kHz and 144 at 96 kHz. It is also the reported latency. Bypass delays the dry signal by the same amount, so switching bypass never shifts the audio in time. Tested in "Look-ahead and reported latency" and "Bypass is time-aligned".
- **Gain scheduler (design choice):** the needed gain is `r = min(1, ceiling / peak)`. It goes through an instant-attack release envelope, then a sliding minimum over L + 1 samples, then two cascaded box-car means whose lengths L1 and L2 add up to L + 2 (MAX-10). The result is a weighted mean of minima over samples n − j for j = 0…L, and every one of those minima covers a window that contains sample n − L, so the gain at the moment the delayed sample n − L is output is ≤ r[n − L]. The ceiling therefore holds at the exact sample it protects, with no clipper. A final `min(g, r[n−L])` removes float rounding in the running sums. The attack is an S-curve over the look-ahead: it starts and finishes its move gently instead of with the corners of the single box-car's straight ramp, for less distortion on hard limiting, with the same latency. Tested in "MAX-10: the attack is an S-curve". Tested in "Impulses at every block offset", "Automation never breaks the ceiling" and "Variable block sizes".
- **Release law (design choice):** the gain recovers exponentially towards unity, with time constant = Release. After one Release time, 63 % of the gain reduction has recovered. The result then passes through the same 1.5 ms smoothing, so even 0.01 ms recovers over at least about 1.5 ms. Tested in "Release law".
- **Parameter smoothing:** Threshold and Output Ceiling glide over 20 ms. Each sample is protected by the ceiling that was current when it was detected.
- **Reset:** `AudioProcessor::reset()` clears the delay line and the envelope. Tested in "Reset clears…".

## True peak and auto release (step 03)

New parameters (ID version 2; state version 2): `peak_mode` (Sample peak / True peak, default True peak for new instances) and `auto_release` (default off). A version-1 session loads as Sample peak with manual release, so it sounds exactly as before. Version 2 and 3 sessions keep the peak mode they saved. Tested in "Version-1 sessions load…".

- **True-peak detector (design choice):** `Max::TruePeakDetector` uses 8x oversampling with a Kaiser-windowed sinc (24 taps per phase, β 8). For each sample it reports the largest reconstructed magnitude on both sides of that sample, across all channels, and the limiter uses this in place of the sample peak. I chose 8x over 4x because 4x under-read full-band noise by about 0.4 dB here, and the output then overshot by 0.94 dB.
- **Latency:** the detector needs 12 samples. The audio waits for it in **both** modes, so the latency is look-ahead + 12 in either mode: 79 samples at 44.1 kHz, 84 at 48 kHz and 156 at 96 kHz. Switching peak mode never changes the latency the DAW compensates, and never moves the audio. Sample-peak mode skips the filter, so it costs nothing extra.
- **Verification meter:** `Max::TruePeakMeter` is an independent 8x interpolator with 32 taps per phase (β 10). It is longer than the detector, so the tests don't grade the detector against itself. Its accuracy was checked on a full-scale fs/4 tone at 45°, whose samples sit at −3 dBFS while the waveform peaks at 0 dBTP.
- **Measured overshoot** above a −1 dBTP ceiling (T −6), read by the meter:

  | Signal | True-peak mode | Sample-peak mode |
  |---|---|---|
  | 5, 11.025, 15 and 19 kHz tones at 4 phases | ≤ 0.001 dB | up to +3.01 dB |
  | 17 kHz bursts | ≤ 0.001 dB | |
  | ±1 doublet clicks | 0.009 dB | |
  | Full-scale full-band white noise (worst case) | 0.28 dB | |

  The test tolerances are 0.1 dB, and 0.35 dB for white noise.
- **Auto release (Songsmith recovery law; Waves ARC was only a behavioural reference):** a sustained-gain estimate `s` follows the envelope. It falls with a 40 ms time constant and rises with 400 ms. While the gain is below `s`, the limiter is recovering from a transient and uses the manual Release. Once the gain is back at `s`, it recovers with max(Release, 150 ms).

  Measured at 48 kHz, T −8, C −1:

  | Mode | THD (50 Hz, ~7 dB GR) | Pumping (bass between kicks) | Recovery after a 5 ms spike | CPU, sample-peak mode |
  |---|---|---|---|---|
  | Manual 1 ms | 17.3 % | 0.00 dB | 4.3 ms | ~26 ns/sample |
  | Manual 150 ms | 2.0 % | 1.41 dB | 270 ms | ~25 ns/sample |
  | Auto (Release 1 ms) | 3.1 % | 0.26 dB | 4.3 ms | ~23 ns/sample |

  Timings are from a Windows dev machine and vary between runs. True-peak mode costs about 115 ns per stereo sample. Re-measured after MAX-10 (the S-shaped attack); the attack shape barely changes sustained-bass distortion, which the release sets. Tested in "Auto release vs manual".

## Editor and dither (step 04)

- **Editor:** a vector UI laid out at 888 × 448 (the Peak, Dither and Oversampling dropdowns are each only as wide as their longest item, songsmithstudio#15) and scaled as a whole. The window resizes from 75 % to 300 % at a fixed aspect ratio, and its size is saved with the session. It uses the shared Songsmith UI library (`shared/`) for its embedded Inter font (SIL OFL), type sizes, title, colours and the slightly bevelled controls shared by every Songsmith plugin; see `docs/style-guide.md`. Controls: Threshold and Output Ceiling faders (the L1 calls it "Out Ceiling"; every word is spelled out here), **Link**, Release with **Auto Release**, **Peak** (sample / true peak), **Dither**, Bypass, and the Input, Gain Reduction (0–24 dB, filling downwards like the L1's attenuation meter) and Output meters. `MaximiserTests --screenshot file.png [--scale 2]` renders it.
- **Link (design choice):** with Link on, moving Threshold or Output Ceiling moves the other by the same amount, so C − T (the gain below threshold) stays exactly the same. The movement stops where either control would leave its range (the common movement range); C − T is never squashed. Link only follows the user's own moves. Host automation of one parameter never drags the other, which is why the two faders are driven by hand rather than by parameter attachments. Link is saved with the session (UI state, not automatable). Tested in "Linked move…" and "Link follows the user, not host automation".
- **Meter ballistics:** these live in the editor only (`Max::MeterBallistics`: instant rise, 20 dB/s fall, 1.5 s peak hold). The audio thread only publishes raw block peaks and the deepest gain reduction. Tested in "Meter ballistics", plus a check that the audio is identical with and without an editor open.
- **Oversampling (songsmithstudio#15, design choice):** new parameter `oversampling` (Off / 2x / 4x, ID version 4, state version 4, default **Off**, so every earlier session sounds and reports exactly as before; a test checks Off is bit-identical to the limiter alone). The control reads "Oversampling: off / 2× / 4×", worded and sized like the Songsmith EQ's and Analog Compressor's. Since songsmithstudio#21 it is the rightmost control of its row, with Dither directly to its left (**Dither | Oversampling**); since audio-plugins#379 that row is a flat strip of its own directly under the title bar, right-aligned with Bypass, as in the Songsmith EQ. Peak stays under the Release knob. Moving it changed nothing about the sound, the latency, saved settings or automation.
  - **Where it runs:** up filter → look-ahead limiter at 2 or 4 times the host's rate → down filter → **ceiling guard** → dither (still the last stage, at the host's rate) → bypass mix. There is one limiter prepared for each setting, so choosing another while playing allocates nothing.
  - **Filters:** the linear-phase half-band FIR filters of `juce::dsp::Oversampling`. The low-latency IIR filters were tried first and rejected: their phase shift let up to 0.7 dB (tones and bursts) and 2.5 dB (full-band noise) of peak through at 44.1 kHz, because the waveform that comes out is no longer the waveform the limiter protected.
  - **Ceiling guard:** with the FIR filters, tones, bursts and clicks stay within 0.05 dB of the ceiling at 44.1, 48 and 96 kHz, but full-band white noise at full scale (a worst case, far beyond real material) still went about 1 dB over at 2×. A second limiter at the host's rate sits behind the down filter with its threshold at the ceiling: it does nothing at all unless a peak got through, and it keeps the ceiling as firm as it is with oversampling off. It adds its look-ahead (1.5 ms) to the delay. This is a deliberate extra stage, not an accident of double oversampling.
  - **Latency:** reported to the host for the setting chosen, a moment before the audio switches. Whatever the filters add plus the limiter's look-ahead (counted at the faster rate) plus the guard's. Bypass delays the dry sound by the same amount, bit for bit.
  - **Switching while playing:** the processed sound fades out over 10 ms, stays silent while the new path fills its delay, then fades in. No click, and the ceiling holds through every switch (tested).
  - **True-peak detection** is unchanged: the detector still reconstructs 8× at whatever rate the limiter runs, so at 4× it looks at 32× the host's rate. That is more than strictly needed, and it is the simple, safe choice; it costs a little extra processing power.
  - **Processing power:** about as much as the limiter at the oversampled rate, plus the filters; "Off is fine for most work" is in the tooltip.
- **Dither (design choice; the legacy IDR controls were only a workflow reference):** new parameter `dither` (Off / 16-bit / 24-bit, ID version 3, state version 3, default Off).
  - The last stage before the bypass mix applies TPDF dither (±1 LSB), rounds to the target bit depth and clamps to the largest code.
  - Each channel has its own xorshift generator, seeded differently, so the noise floor is uncorrelated between channels.
  - There is **no noise shaping**: none was added, because it couldn't be specified and tested independently in this step.
  - Bypass passes the undithered dry signal.
- **Dither headroom:** while dither is on, the limiter's ceiling is lowered by 1.5 LSB: 4.6e-5 at 16 bits (0.0004 dB at −1 dBFS) and 1.8e-7 at 24 bits. Since |dither| < 1 LSB and rounding adds at most ½ LSB, the quantised sample peak never exceeds Output Ceiling. In true-peak mode, the true peak after quantisation can additionally exceed the ceiling by at most 1.5 LSB, on top of the true-peak tolerance.
  - Tested in "Ceiling holds after quantisation": every sample lands on the 16/24-bit grid and stays ≤ the ceiling.
  - Tested in "TPDF noise": the noise power is q²/4, the spectrum stays within 0.1 dB across 8 bands, and the L/R and lag-1 correlations are < 0.02.
  - Tested in "Bypass skips dither…": state recall, and version-2 sessions load with dither off.

## Loudness meter (MAX-07)

A Songsmith addition: the Waves L1 had no loudness meter. Since MAX-09 the editor shows only **Integrated LUFS**. Since audio-plugins#379 it sits in the centre, between the Threshold and Output Ceiling faders, under **Link** and **Set Levels**, with its **Reset** below it (it had its own column to the right of the Release dial; that column is gone and the controls spread into the space). It measures the output of the plugin: after the limiter and dither, and, when bypassed, what passes through. Hover over it for a plain explanation, including that around −14 LUFS is a useful reference for some streaming masters, not a rule. The window is 860 × 448 at 100 % (it was 720 × 552, with a loudness band along the bottom); it still scales from 75 % to 300 %. Short Term and Momentary are no longer displayed; the measurement code and its tests are kept. Not yet verified in a DAW; before and after screenshots come from the test executable (`--screenshots`).

- **It only hears real-time playback.** It measures what plays through the plugin, as it plays, so it is not an offline analysis of a whole file like a DAW's export analysis. Play the song through from the start and the Integrated reading at the end is the song's loudness. A fast offline bounce is not a measurement. Readings are measurements of the audio that reached the plugin, not a pass or fail against any streaming service.
- **Readings:** Integrated is everything since the last reset (internally Momentary, 400 ms, and Short Term, 3 s, are still computed but not shown). A dash means there is not yet enough sound (or only silence); no invented number is shown. Loudness range is not shown ("LU" is not an allowed short form); it can come later. A short-term history strip was left out to keep the layout uncluttered.
- **Reset:** the **Reset** button and a click on the Integrated number start again. The meter also starts again by itself when the host starts playback from a stop (design choice; read from the host's play head, so the standalone app, which has none, only resets by hand). It is not a parameter, is not automatable and is not saved: the state version is unchanged (still 3).
- **Counting continues with the editor closed.** The readings are kept by the processor and a 10 Hz message-thread timer drains the audio thread's queue, so Integrated carries on while the editor is closed. If the host stalls the message thread for more than about 6.8 minutes the newest 100 ms steps are dropped rather than blocking the audio thread.
- **Layouts:** mono and stereo (the only layouts the plugin supports). Left, right and mono have weight 1.0 as in BS.1770-4, so the same signal reads 3 dB lower in mono than in both stereo channels.
- **Real-time safety:** the audio thread only K-weights and adds up the mean square of each 100 ms step and writes it to a lock-free single-producer, single-consumer queue (`juce::AbstractFifo`). The queue is allocated once when the plugin is created (not in `prepareToPlay`, so a sample-rate change can never race the editor reading it). Gating, windows and the histogram (0.01 LU bins, so Integrated costs the same after an hour as after a minute) run on the message thread.
- **Cost:** two biquad stages per channel per sample, about 10 multiply-adds, plus a few additions per 100 ms. Not yet measured on hardware: use the Processing Load readout to see it on your machine.

| Source | Where it is used | Checked by |
|---|---|---|
| ITU-R BS.1770-4: K-weighting. The standard publishes 48 kHz coefficients only; they are derived here for every rate from the analogue prototype (`kWeightingCoefficients`) | `Source/Loudness.h` | "K-weighting: BS.1770-4 coefficients at 48 kHz" (published coefficients; response at 1 kHz, 10 kHz and 38 Hz; 44.1, 96 and 192 kHz) and "Readings agree at 44.1, 48, 96 and 192 kHz" |
| BS.1770-4: channel weights, −0.691 offset, 400 ms gating blocks every 100 ms, −70 LUFS absolute gate and −10 LU relative gate | `StepMeter`, `LoudnessReadings` | "Mono reads 3 dB lower…", "Gating: …" |
| EBU R 128: Momentary 400 ms, Short Term 3 s, Integrated | `LoudnessReadings` | "Momentary (400 ms) and Short Term (3 s) rise and fall…" |
| EBU Tech 3341: 1 kHz tone at −23 and −33 dBFS (±0.1 LU); gated sequences | `Tests/MaximiserTests.cpp` | "Tech 3341: 1 kHz tone…" and "Gating…". The gated sequences are modelled on cases 3 to 5 from their descriptions, with expected values worked out by hand; they are not the standard's own files |
| Design choices: reset on play from a stop, the queue, nothing saved | `PluginProcessor` | "Integrated counts only audio after a reset", "The processor measures its output…", "The meter is not saved…", "No allocation in processBlock with the meter running" |

**Not yet verified in a DAW** against a reference meter; see `docs/host-checks.md`.

## Set Levels (songsmithstudio#18)

**Set Levels**, at the bottom of the centre group, below the Integrated LUFS reading and its Reset (audio-plugins#401; before that directly beneath Link, audio-plugins#379; it was called Set Level until then), brings the output to a loudness you choose. Press it, play your song (the whole song if you can, up to 30 seconds; it stops listening on its own when full), and press **Finish Listening**. Type a **Target LUFS** (it starts at −14.0 LUFS, and keeps the last value you typed, saved with the session) and the panel shows what it measured going in, what comes out now, the Threshold it suggests and the loudness that gives. **Apply** sets Threshold and closes the panel at once; **Cancel** or Escape changes nothing; Undo restores the old Threshold in one step. It uses the same panel and listening ear as the Analog Compressor and Optical Leveller.

- **What it measures (published method):** integrated loudness to ITU-R BS.1770-4 with the EBU R 128 gating, the same meter as the Integrated LUFS reading.
- **How it finds the Threshold (Songsmith design choice):** the sound you played (taken before the limiter) is replayed through the Maximiser's own limiter with your Output Ceiling, Release, Auto Release, Peak and dither headroom, at a series of Thresholds, until the output measures the target. With Oversampling on, the answer is measured again through the oversampled path and corrected once. Only Threshold changes: the Output Ceiling and everything else stay as you set them, so peaks stay under the ceiling. The measuring runs on its own thread, so the window never stalls, and nothing is processed just by opening or cancelling the panel.
- **Out of reach:** if even the lowest Threshold cannot reach the target under your ceiling (or even 0 dB is louder than it), the panel says so and Apply stays off; type another target and it measures again. If the suggestion needs more than 6 dB of gain reduction on average, it says to listen for distortion.
- **Typing:** negative and decimal values (−14, −9.5, "−16.2 LUFS"); −40.0 to −6.0 LUFS. Anything else is refused with the reason under the field, never quietly changed.
- **It is loudness matching, not a guarantee:** the target is the average over what you played. The level still moves with the music, and another part of the song can measure differently. −14 LUFS is a useful reference for some streaming, not a rule.
- **Tests:** "Set Level (songsmithstudio#18)" in `MaximiserTests`: the processor's own readout agrees with the target within 0.5 LU (sample and true peak, mono, 2× oversampling), the ceiling holds, unreachable targets, silence and short listens, the dialog flow (Cancel, Apply, Undo), typed values and their errors, saved state (version 5; older sessions start at −14 LUFS), and layout at 75 %, 100 % and 300 %.

| Before (0.5.83) | After (audio-plugins#379) | Set Levels |
|---|---|---|
| ![before](docs/images/max-379-before.png) | ![after](docs/images/max-379-after.png) | ![Set Levels](docs/images/max-18-set-level.png) |

Real screenshots at 200 %, rendered by the test executable. Not yet verified in a DAW.

## Title tooltip (SUI-17)

Hover over **Songsmith Maximiser** at the top left for a short explanation of what the plugin does and one listening suggestion. It is fixed wording, not a measurement, and never names a loudness number you must reach. The old Guidance button and card were removed; the meters and loudness readings are unchanged, and the **Preset** menu stays right after the name. See [../shared/docs/guidance.md](../shared/docs/guidance.md). Not yet verified in a DAW.

## Starting points, validation and packaging (step 05)

- **Starting points** (`Source/StartingPoints.h`, the editor's **Preset** menu in the title bar, which reads: name, Preset, Undo, Redo, Bypass; Peak sits under the Release knob, Dither and Oversampling on the row under the title bar): all conservative, all with a ceiling at or below −1 dB, and Dither always off. Loading one leaves Bypass and Link alone.

  | Starting point | Threshold | Output Ceiling | Gain | Release | Peak | Auto Release |
  |---|---|---|---|---|---|---|
  | Mix Bus | −1.5 dB | −1.0 dB | +0.5 dB | 10 ms | Sample | On |
  | Demo Loudness | −6.0 dB | −1.0 dB | +5 dB | 3 ms | True | On |
  | Final Export | −3.0 dB | −1.0 dB | +2 dB | 5 ms (the manual's 3–7 ms) | True | Off |
  | Dynamic Song Mastering (audio-plugins#402) | −4.0 dB | −1.0 dB | +3 dB | 100 ms | True | Off |

  The **Preset** menu is laid out as in Songsmith EQ: **Save**, **Save As...**, **Delete** and **Reveal preset folder** first, then the **Starting Points** in one submenu per use (Drums, Bass, Guitars, Vocals and so on), then **User Presets**. The name of the preset in use is shown in the box; choosing it again reloads it, and Up and Down step through the starting points. Since audio-plugins#402 you can also save your own presets (**Save As...**), kept as `.sspreset` files in `Songsmith Studio/Songsmith Maximiser/Presets`; a preset holds Threshold, Output Ceiling, Release, Peak and Auto Release, never Bypass, Link, Dither, Oversampling or the window size. Where the new starting points come from: [starting-points-402.md](../shared/docs/starting-points-402.md).

  Tested in "Starting points": each holds its ceiling on loud material, with true peak within 0.1 dB.

  ![Songsmith Maximiser with the Dynamic Song Mastering starting point](docs/images/editor-dynamic-song-mastering.png)

  *A real screenshot, rendered by the test executable (`MaximiserTests --screenshot <file> --preset 3`). The name of the starting point in use is shown in the preset box.*
- **Stress tests** ("Limiter stress"): 120 randomised cases covering:
  - every rate from 44.1 to 192 kHz, mono and stereo;
  - block sizes from 1 to 4096 samples, and all modes, including dither;
  - automation every few blocks;
  - noise up to +24 dBFS, square waves, DC, impulses, sweeps and denormals.

  The output was always finite and never above the ceiling. One extra case drives the input to +40 dBFS.
- **Installers:** `maximiser/installer` is adapted from Songsmith EQ's, with its own identities. Its Inno Setup AppId and its pkg receipt IDs (`com.songsmithstudio.songsmithmaximiser.*`) must never change. CI builds and tests:
  - **Windows:** an Inno Setup installer plus a zip. The test installs per-user into a temp folder, then checks:
    - an upgrade in place;
    - that Setup refuses to install while the plug-in is loaded;
    - uninstall;
    - that a Songsmith EQ install is never touched.
  - **macOS:** a `.pkg` plus a zip. The test installs system-wide on the throwaway runner, runs auval on the installed component, reinstalls, installs with the app deselected, and runs `uninstall.sh`.

  These per-plugin installers are internal CI test files. Releases are published automatically and contain only the two suite installers; see [release checkpoints](../docs/automatic-release-checkpoints.md).
- **CI artifacts** (all separate from the EQ's):
  - `Songsmith-Maximiser-Windows-setup`, `-Windows-zip`, `-macOS-pkg` and `-macOS-zip`;
  - the raw `Songsmith-Maximiser-<OS>` builds;
  - the editor screenshots.
- **Host checks:** see [`docs/host-checks.md`](docs/host-checks.md) for Studio One and Logic (scan, mono/stereo, automation, recall, offline render, latency compensation, multiple instances), listening checks, and the L1 comparison procedure. The L1 comparison hasn't been done: no L1 instance was available.


**Far-right meters (SUI-23): the Gain Reduction and Output meters sit at the far right, laid out like the Songsmith Compressor's** (real screenshots at 200 %, rendered by the test executable):

| Before | After |
|---|---|
| ![before](docs/images/sui-23-before.png) | ![after](docs/images/sui-23-after.png) |

## Set Levels asks what the song is for first (audio-plugins#435)

Set Levels now opens a short setup before it listens. Choose a **Purpose or genre** from the drop-down and it fills in a **Target loudness** in LUFS. Type your own number and the purpose becomes **Custom**; choosing a named purpose replaces the number, and choosing Custom keeps it. Then press **Start Listening**. It starts on the target you used last (Streaming Reference, -14.0 LUFS, the first time, as before).

| Purpose or genre | Target loudness |
|---|---:|
| Streaming Reference | -14.0 LUFS |
| Acoustic or Folk | -14.0 LUFS |
| Classical | -18.0 LUFS |
| Jazz | -16.0 LUFS |
| Pop or Rock | -10.0 LUFS |
| Heavy Rock | -9.0 LUFS |
| Electronic | -8.0 LUFS |
| Stereo Podcast | -16.0 LUFS |

These are adjustable creative starting points, not requirements of any streaming service. The plugin measures the integrated loudness of the part you played, which is **not the loudness of the whole song**, so play a typical, loud part and check the whole song after you apply. The Output Ceiling and every other setting are untouched; only Threshold is written, and only on Apply. If the target cannot be reached under the Output Ceiling it says so instead of forcing it, and heavy limiting is flagged. When true-peak limiting is on and the ceiling is above -1.0 dB, it mentions that some people choose -1 dB true peak for streaming; with true peak off it never uses the words. Not yet verified in a DAW.

![The Set Levels setup](docs/images/max-435-setup.png)
