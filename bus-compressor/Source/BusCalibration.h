#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include "../../shared/Source/SongsmithLevelProfiles.h"
#include "BusEngine.h"
#include "BusParams.h"

// Set Levels for the Bus Compressor (audio-plugins#393), the same feature and wording as the Optical Leveller's
// (songsmithstudio#19): the musician plays a typical part, and the plugin suggests the Threshold that gives a chosen
// average gain reduction on it, with the Ratio, Attack and Release in use.
//
// The measuring replays the captured sound through the compressor's own engine (the same code and the same parameters
// that play it), so the figure is real, not a cosmetic estimate. Nothing here touches the audio thread: it runs on the
// message thread once listening has finished.
//
// What the number means: the target is the gain reduction averaged over the sound that was playing (silence is left out).
// The compressor follows the music, so it turns loud parts down more and quiet parts less.
namespace BusComp::Calibration
{
    inline constexpr float defaultTargetDb = 2.0f;           // gentle mix-bus glue, as a positive dB of reduction
    inline constexpr float minTargetDb = 0.0f, maxTargetDb = 20.0f;   // what the needle meter can show
    inline constexpr double minSeconds = 3.0;                // shorter than this is too little to judge
    inline constexpr float silenceRmsDb = -80.0f;            // the whole capture quieter than this counts as silence
    inline constexpr float quietBlockDb = -60.0f;            // blocks quieter than this are left out of the average
    inline constexpr double settleSeconds = 0.25;            // the compressor's first moments are not representative
    inline constexpr float tolerableErrorDb = 0.5f;          // closer than this counts as reached
    inline constexpr float thresholdStep = 0.5f;             // the Threshold knob's own step

    enum class Status { good, silent, tooShort, tooQuiet, tooLoud };

    // What the compressor was set to when listening began; only Threshold is changed by Apply.
    struct Settings
    {
        float thresholdDial = BusComp::defaultThreshold;
        int ratioIndex = BusComp::defaultRatio, attackIndex = BusComp::defaultAttack, releaseIndex = BusComp::defaultRelease;
        bool autoCircuit = false;   // audio-plugins#410: Auto release as the plugin runs it now
    };

    struct Result
    {
        Status status = Status::silent;
        float targetDb = defaultTargetDb;       // asked for, as a positive amount of reduction
        float currentReductionDb = 0.0f;        // measured at the Threshold in use now
        float thresholdDial = 0.0f;             // suggested
        float reductionDb = 0.0f;               // measured at the suggested Threshold
        bool usable() const noexcept { return status == Status::good || status == Status::tooQuiet || status == Status::tooLoud; }
    };

    inline float toDb (double power) noexcept { return power > 1.0e-15 ? (float) (10.0 * std::log10 (power)) : -150.0f; }

    // The average gain reduction (positive dB) over the loud-enough blocks of the capture, at one Threshold.
    inline float averageReductionDb (const float* const* in, int numCh, int n, double rate, const Settings& s, float thresholdDial)
    {
        SongsmithBus::Engine engine;
        engine.prepare (rate);
        SongsmithBus::Params p;
        p.thresholdDial = thresholdDial;
        p.ratioIndex = s.ratioIndex;
        p.attackIndex = s.attackIndex;
        p.releaseIndex = s.releaseIndex;
        p.makeupDb = 0.0f;   // Make-up Gain comes after the detector and never changes the reduction
        p.autoCircuit = s.autoCircuit;
        engine.setParams (p);
        engine.reset();

        constexpr int block = 64;
        const int skip = (int) (settleSeconds * rate);
        float buf[2][block] = {};
        double sum = 0.0;
        int counted = 0;
        for (int pos = 0; pos < n; pos += block)
        {
            const int num = std::min (block, n - pos);
            double power = 0.0;
            for (int c = 0; c < numCh; ++c)
                for (int i = 0; i < num; ++i)
                {
                    buf[c][i] = in[c][pos + i];
                    power += (double) buf[c][i] * buf[c][i];
                }
            float* ptr[2] = { buf[0], buf[1] };
            engine.process (ptr, numCh, num);
            if (pos < skip)
                continue;
            if (toDb (power / (double) (num * numCh)) > quietBlockDb)
            {
                sum += engine.getGainReductionDb();
                ++counted;
            }
        }
        return counted > 0 ? (float) (sum / counted) : 0.0f;
    }

    // Finds the Threshold that gives targetDb (a positive amount of reduction). Message thread only.
    inline Result analyse (const float* const* in, int numCh, int n, double rate, const Settings& s, float targetDb)
    {
        Result r;
        r.targetDb = juce::jlimit (minTargetDb, maxTargetDb, targetDb);
        numCh = juce::jlimit (1, 2, numCh);
        if (n <= 0 || rate <= 0.0)
            return r;

        double power = 0.0;
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < numCh; ++c)
                power += (double) in[c][i] * in[c][i];
        if (toDb (power / ((double) n * numCh)) < silenceRmsDb) { r.status = Status::silent; return r; }
        if ((double) n < minSeconds * rate) { r.status = Status::tooShort; return r; }

        const auto at = [&] (float dial) { return averageReductionDb (in, numCh, n, rate, s, dial); };
        r.currentReductionDb = at (s.thresholdDial);

        // A lower Threshold always means more gain reduction, so bisect.
        float lo = SongsmithBus::minThresholdDial, hi = SongsmithBus::maxThresholdDial;
        const float atLowest = at (lo), atHighest = at (hi);
        if (atLowest < r.targetDb - tolerableErrorDb)
        {
            r.status = Status::tooQuiet;
            r.thresholdDial = lo;
            r.reductionDb = atLowest;
            return r;
        }
        if (atHighest > r.targetDb + tolerableErrorDb)
        {
            r.status = Status::tooLoud;
            r.thresholdDial = hi;
            r.reductionDb = atHighest;
            return r;
        }
        for (int i = 0; i < 14; ++i)
        {
            const float mid = 0.5f * (lo + hi);
            (at (mid) > r.targetDb ? lo : hi) = mid;
        }
        r.thresholdDial = juce::jlimit (SongsmithBus::minThresholdDial, SongsmithBus::maxThresholdDial,
                                        std::round (0.5f * (lo + hi) / thresholdStep) * thresholdStep);
        r.reductionDb = at (r.thresholdDial);
        r.status = Status::good;
        return r;
    }

    // "-2.0 dB": a gain reduction is written with a minus sign, as the number it takes off the level (as in the Optical Leveller).
    inline juce::String targetText (double reductionDb)
    {
        return (reductionDb > 0.05 ? "-" : "") + juce::String (std::abs (reductionDb) < 0.05 ? 0.0 : reductionDb, 1) + " dB";
    }

    // Reads "-2", "-2.5 dB", "2" or "2.0": every one means 2 dB of reduction (the sign is the convention, not a boost).
    inline bool parseTarget (const juce::String& text, double& reductionDb)
    {
        const auto digits = text.retainCharacters ("0123456789.");
        if (! digits.containsAnyOf ("0123456789") || digits.indexOfChar ('.') != digits.lastIndexOfChar ('.'))
            return false;
        reductionDb = (double) juce::jlimit (minTargetDb, maxTargetDb, (float) digits.getDoubleValue());
        return true;
    }

    // audio-plugins#435: the setup before listening. The target is an AVERAGE gain reduction, kept as a positive number of decibels (as
    // the saved target and the field beside Set Levels are) and written with a minus sign (-2.0 dB is 2 dB of reduction). The Threshold
    // is solved from the recording with the Ratio, Attack and Release in use; none of them is changed.
    inline Songsmith::LevelTargets::Profile levelProfile()
    {
        namespace LT = Songsmith::LevelTargets;
        LT::GainReductionWording w;
        w.kind = "average gain reduction";
        w.choiceCaption = "Bus or use";
        w.targetCaption = "Target average gain reduction";
        w.targetTooltip = "Target average gain reduction: how much Set Levels aims to turn the level down on average over what you play, in dB. "
                          "-2.0 dB means 2 dB of reduction, gentle glue for a mix. Click the number to type a value; the bus above then says Custom.";
        w.guidance = "Play a typical part of the song while it listens. The target is the average gain reduction over what you play. "
                     "The Threshold is then worked out from your recording with the Ratio, Attack and Release you have now.";
        w.choiceTooltip = "Choose which bus or use you are compressing. The target below changes to match. These are starting points, not rules.";
        return LT::makeGainReductionProfile (w, 1.0, (double) minTargetDb, (double) maxTargetDb,
                                             [] (double v) { return targetText (v); },
                                             LT::busChoices (1.0), 0);
    }

    inline juce::String thresholdText (float dial)
    {
        return (dial > 0.005f ? "+" : "") + juce::String (dial, 1) + " dB";
    }

    inline juce::String messageFor (const Result& r)
    {
        const auto got = juce::String (r.reductionDb, 1) + " dB";
        const auto now = juce::String (r.currentReductionDb, 1) + " dB";
        const juce::String goal = "The target is an average over the sound you played: loud parts are turned down more and quiet parts less.";
        switch (r.status)
        {
            case Status::silent:   return "No sound was heard. Check that audio is playing, then try again.";
            case Status::tooShort: return "That was too short to judge. Play at least 3 seconds of a typical part, then try again.";
            case Status::good:
                return "Now: " + now + " of gain reduction. Threshold " + thresholdText (r.thresholdDial) + " gives about " + got + ". " + goal;
            case Status::tooQuiet:
                return "Very quiet: even the lowest Threshold only reaches about " + got + ". Apply anyway, or Cancel.";
            case Status::tooLoud:
                return "Very loud: even the highest Threshold already gives about " + got + ". Apply anyway, or Cancel.";
        }
        return {};
    }
}
