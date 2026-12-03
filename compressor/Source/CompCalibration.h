#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "CompressorEngine.h"
#include "CompParams.h"
#include "../../shared/Source/SongsmithLevelCapture.h"
#include "../../shared/Source/SongsmithLevelProfiles.h"

// Set Levels for the Songsmith Compressor (audio-plugins#435), on the Analog Compressor's pattern (audio-plugins#432): the musician
// chooses what they are compressing and a target, plays the loudest section, and the plugin suggests the Threshold that gives that
// target on the loudest peaks. See docs/set-levels.md.
//
// Two halves, kept apart so the audio thread does almost nothing:
//   Capture  - copies the incoming (dry) sound into a buffer allocated in prepareToPlay (Songsmith::LevelCapture). It never
//              allocates, locks or logs.
//   analyse  - runs on the message thread afterwards. It replays the capture through a private copy of the plugin's own engine, with
//              the Ratio, Attack, Release, Knee, Mix and Analog Warmth settings in use, and searches for the Threshold.
//
// What the number means (the same statistic as the Analog Compressor): the sound is cut into 100 ms windows; each window's value is its
// deepest gain reduction; the target is the 90th percentile of those values. So a few loud hits in a quiet passage count, and one
// stray spike does not. It is the most gain reduction on the loudest peaks. It is not the average, not the output level and not constant
// compression.
//
// Only Threshold is solved. Ratio, Attack, Release, Knee, Mix, Analog Warmth, Bypass, Output Trim and Auto Gain are untouched. Makeup
// Gain is untouched too: with Auto Makeup on the plugin recomputes the make-up from the new Threshold by itself, so nothing is added
// twice; with Auto Makeup off the make-up stays where it was, and the message says so.
namespace Comp::Calibration
{
    inline constexpr double minSeconds = 3.0;                // shorter than this is too little to judge
    inline constexpr float silenceRmsDb = -80.0f;            // the whole capture quieter than this counts as silence
    inline constexpr float minTargetDb = 0.5f, maxTargetDb = 20.0f;   // what the analysis can aim for (the Analog Compressor's range)
    inline constexpr float defaultTargetDb = 3.0f;           // General
    inline constexpr float targetWindowDb = 1.0f;            // within a decibel either side of the target counts as reached
    inline constexpr float clipPeakDb = -0.1f;
    inline constexpr double windowSeconds = 0.1;
    inline constexpr double loudPercentile = 0.9;
    inline constexpr float thresholdStep = 0.1f;             // the Threshold knob's own step

    inline float acceptableLow (float targetDb) noexcept  { return juce::jmax (0.1f, targetDb - targetWindowDb); }
    inline float acceptableHigh (float targetDb) noexcept { return targetDb + targetWindowDb; }

    enum class Status { good, silent, tooShort, tooQuiet, tooLoud };

    // The controls the measurement used. Apply only goes ahead if none of them changed since.
    struct Settings
    {
        SongsmithComp::Params params;   // the engine's parameters when listening began (the Threshold in it is the one in use now)

        bool operator== (const Settings& o) const noexcept
        {
            const auto& a = params; const auto& b = o.params;
            return std::abs (a.thresholdDb - b.thresholdDb) < 0.005f && std::abs (a.ratio - b.ratio) < 0.005f
                   && std::abs (a.attackMs - b.attackMs) < 1.0e-3f * juce::jmax (1.0f, a.attackMs)
                   && std::abs (a.releaseMs - b.releaseMs) < 1.0e-3f * juce::jmax (1.0f, a.releaseMs)
                   && std::abs (a.kneeDb - b.kneeDb) < 0.005f && a.warmth == b.warmth && a.warmthModel == b.warmthModel
                   && a.autoMakeup == b.autoMakeup;
        }
        bool operator!= (const Settings& o) const noexcept { return ! (*this == o); }
    };

    struct Result
    {
        Status status = Status::silent;
        float targetDb = defaultTargetDb;
        float thresholdDb = 0.0f;           // suggested (or the nearest the range allows)
        float reductionDb = 0.0f;           // the statistic at the suggested Threshold
        float currentReductionDb = 0.0f;    // the statistic at the Threshold in use now
        float averageReductionDb = 0.0f;    // for information, at the suggested Threshold
        float dryPeakDb = -150.0f;
        bool alreadyClipping = false;       // the captured sound itself reached full scale
        bool autoMakeup = false;
        bool usable() const noexcept { return status == Status::good || status == Status::tooQuiet || status == Status::tooLoud; }
    };

    struct Replay { float loudReductionDb = 0.0f, averageReductionDb = 0.0f; };

    inline float toDb (double power) noexcept { return power > 1.0e-15 ? (float) (10.0 * std::log10 (power)) : -150.0f; }

    // Replays the capture through the engine at one Threshold. Message thread only.
    inline Replay replay (const float* const* in, int numCh, int n, double rate, const SongsmithComp::Params& base, float thresholdDb)
    {
        SongsmithComp::Engine engine;
        engine.prepare (rate);
        auto p = base;
        p.thresholdDb = thresholdDb;
        engine.setParams (p);
        engine.reset();

        constexpr int block = 64;
        const int window = juce::jmax (1, (int) (windowSeconds * rate));
        float buf[2][block] = {};
        std::vector<float> windows;
        float windowMax = 0.0f;
        int inWindow = 0;
        double sum = 0.0;
        int counted = 0;
        for (int pos = 0; pos < n; pos += block)
        {
            const int num = std::min (block, n - pos);
            for (int c = 0; c < numCh; ++c)
                std::copy (in[c] + pos, in[c] + pos + num, buf[c]);
            float* ptr[2] = { buf[0], buf[1] };
            engine.process (ptr, numCh, num);
            const float gr = engine.readMeters().gainReductionDb;   // the deepest in this block (a positive number of dB)
            sum += (double) gr * num;
            counted += num;
            windowMax = juce::jmax (windowMax, gr);
            inWindow += num;
            if (inWindow >= window)
            {
                windows.push_back (windowMax);
                windowMax = 0.0f;
                inWindow = 0;
            }
        }
        if (inWindow > window / 2)
            windows.push_back (windowMax);

        Replay r;
        r.averageReductionDb = counted > 0 ? (float) (sum / counted) : 0.0f;
        if (! windows.empty())
        {
            std::sort (windows.begin(), windows.end());
            r.loudReductionDb = windows[std::min (windows.size() - 1, (size_t) ((double) windows.size() * loudPercentile))];
        }
        return r;
    }

    // Finds the Threshold that gives targetDb on the loudest peaks. Message thread only.
    inline Result analyse (const float* const* in, int numCh, int n, double rate, const Settings& s, float targetDb)
    {
        Result r;
        r.targetDb = targetDb;
        r.autoMakeup = s.params.autoMakeup;
        r.thresholdDb = s.params.thresholdDb;
        numCh = juce::jlimit (1, 2, numCh);
        if (n <= 0 || rate <= 0.0 || ! std::isfinite (targetDb))
            return r;

        double power = 0.0, peak = 0.0;
        for (int i = 0; i < n; ++i)
        {
            double p = 0.0;
            for (int c = 0; c < numCh; ++c)
            {
                p = juce::jmax (p, (double) in[c][i] * in[c][i]);
                peak = juce::jmax (peak, (double) std::abs (in[c][i]));
            }
            power += p;
        }
        r.dryPeakDb = toDb (peak * peak);
        r.alreadyClipping = peak >= 0.999;
        if (toDb (power / n) < silenceRmsDb) { r.status = Status::silent; return r; }
        if ((double) n < minSeconds * rate) { r.status = Status::tooShort; return r; }

        const auto at = [&] (float threshold) { return replay (in, numCh, n, rate, s.params, threshold); };
        r.currentReductionDb = at (s.params.thresholdDb).loudReductionDb;

        // A lower Threshold always means more gain reduction, so bisect.
        float lo = SongsmithComp::minThresholdDb, hi = SongsmithComp::maxThresholdDb;
        const auto atLowest = at (lo);
        if (atLowest.loudReductionDb < acceptableLow (targetDb))
        {
            r.status = Status::tooQuiet;   // too quiet to reach it, even with the lowest Threshold
            r.thresholdDb = lo;
            r.reductionDb = atLowest.loudReductionDb;
            r.averageReductionDb = atLowest.averageReductionDb;
            return r;
        }
        const auto atHighest = at (hi);
        if (atHighest.loudReductionDb > acceptableHigh (targetDb))
        {
            r.status = Status::tooLoud;    // too loud: even the highest Threshold turns it down more than that
            r.thresholdDb = hi;
            r.reductionDb = atHighest.loudReductionDb;
            r.averageReductionDb = atHighest.averageReductionDb;
            return r;
        }
        for (int i = 0; i < 14; ++i)
        {
            const float mid = 0.5f * (lo + hi);
            (at (mid).loudReductionDb > targetDb ? lo : hi) = mid;   // more reduction than wanted: raise the lowest Threshold to try
        }
        r.thresholdDb = juce::jlimit (SongsmithComp::minThresholdDb, SongsmithComp::maxThresholdDb,
                                      std::round (0.5f * (lo + hi) / thresholdStep) * thresholdStep);
        const auto best = at (r.thresholdDb);
        r.reductionDb = best.loudReductionDb;
        r.averageReductionDb = best.averageReductionDb;
        r.status = Status::good;
        return r;
    }

    // ---- Wording ----------------------------------------------------------------------------------------------------------
    inline juce::String dbText (double v) { return juce::String (v, 1) + " dB"; }

    // "3 dB" or "4.5 dB": a positive number, as the Analog Compressor writes its target.
    inline juce::String targetText (double reductionDb) { return Songsmith::LevelTargets::format (reductionDb); }

    inline juce::String thresholdText (float db) { return juce::String (db, 1) + " dB"; }

    inline juce::String messageFor (const Result& r)
    {
        const auto goal = juce::String ("The target is the most gain reduction on the loudest peaks, not the average and not the output level.");
        juce::String makeup = r.autoMakeup ? "Auto Makeup keeps the level matched for you."
                                           : "Makeup Gain stays where it is, so listen to the level after you apply.";
        const auto clip = r.alreadyClipping ? juce::String (" The sound you played already reaches full scale, so check it for clipping before compressing.") : juce::String();
        switch (r.status)
        {
            case Status::silent:   return "No sound was heard. Check that audio is playing, then try again.";
            case Status::tooShort: return "That was too short to judge. Play at least 3 seconds, including the loudest section, then try again.";
            case Status::good:
                return "Now: " + dbText (r.currentReductionDb) + " on the loudest peaks. Threshold " + thresholdText (r.thresholdDb) + " gives about "
                       + dbText (r.reductionDb) + ". " + goal + " " + makeup + clip;
            case Status::tooQuiet:
                return "Very quiet: even the lowest Threshold only reaches about " + dbText (r.reductionDb) + " on the loudest peaks. Apply anyway, or Cancel." + clip;
            case Status::tooLoud:
                return "Very loud: even the highest Threshold already gives about " + dbText (r.reductionDb) + " on the loudest peaks. Apply anyway, or Cancel." + clip;
        }
        return {};
    }

    // audio-plugins#435: the setup before listening. The target is a PEAK gain reduction (the statistic above), a plain positive number of
    // decibels, as in the Analog Compressor. Threshold is solved from the recording; Ratio, Attack, Release and Knee are not changed.
    inline Songsmith::LevelTargets::Profile levelProfile()
    {
        namespace LT = Songsmith::LevelTargets;
        LT::GainReductionWording w;
        w.kind = "peak gain reduction";
        w.targetCaption = "Target peak gain reduction";
        w.targetTooltip = "Target peak gain reduction: the most gain reduction you want on the loudest peaks, in dB. Click the number to type a value from "
                          + LT::number ((double) minTargetDb) + " to " + LT::number ((double) maxTargetDb) + "; the use above then says Custom. "
                          "It is not the average and not the output level.";
        w.guidance = "Play the loudest section of the song while it listens. The target is the most gain reduction on the loudest peaks. "
                     "Threshold is then worked out from your recording; Ratio, Attack, Release and Knee stay as they are.";
        w.choiceTooltip = "Choose what you are compressing. The target below changes to match. These are starting points, not rules.";
        return LT::makeGainReductionProfile (w, 1.0, (double) minTargetDb, (double) maxTargetDb,
                                             [] (double v) { return targetText (v); },
                                             LT::instrumentChoices (false, 1.0), 0);
    }
}
