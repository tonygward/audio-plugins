// audio-plugins#397: the Bus Compressor against the published behaviour of the SSL G series bus compressor
// (shared/reference-measurements/bus-compressor.json). Each quantity is measured on the engine the plugin runs.

#include <juce_core/juce_core.h>
#include "BusEngine.h"
#include "../../shared/Tests/SongsmithReference.h"

namespace
{
    using namespace SongsmithBus;

    Params settings (int ratio, int attack, int release, float makeup = 0.0f)
    {
        Params p;
        p.thresholdDial = 0.0f;   // -18 dBFS
        p.ratioIndex = ratio;
        p.attackIndex = attack;
        p.releaseIndex = release;
        p.makeupDb = makeup;
        return p;
    }

    void run (Engine& e, double rate, float levelDb, double seconds, std::vector<float>* gr = nullptr)
    {
        const float a = juce::Decibels::decibelsToGain (levelDb);
        for (int i = 0; i < (int) (seconds * rate); ++i)
        {
            float x = (i & 1) ? -a : a;
            float* ch[] = { &x };
            e.process (ch, 1, 1);
            if (gr != nullptr)
                gr->push_back (e.getGainReductionDb());
        }
    }

    Engine started (double rate, const Params& p)
    {
        Engine e;
        e.prepare (rate);
        e.setParams (p);
        e.reset();
        return e;
    }

    double timeToFractionMs (const std::vector<float>& gr, float start, float end, float fraction, double rate)
    {
        const float target = start + (end - start) * fraction;
        const bool rising = end > start;
        float previous = start;
        for (size_t i = 0; i < gr.size(); ++i)
        {
            if (rising ? gr[i] >= target : gr[i] <= target)
            {
                const float f = gr[i] == previous ? 1.0f : (target - previous) / (gr[i] - previous);
                return ((double) i + (double) f) * 1000.0 / rate;
            }
            previous = gr[i];
        }
        return -1.0;
    }

    // The ratio once settled, from the reduction at 15 and 25 dB over the threshold.
    double settledRatio (const juce::var& c)
    {
        auto settledAt = [&c] (float levelDb)
        {
            auto e = started (48000.0, settings ((int) c["ratioIndex"], 0, 0));
            run (e, 48000.0, levelDb, 1.0);
            return e.getGainReductionDb();
        };
        const double slope = (settledAt (-18.0f + 25.0f) - settledAt (-18.0f + 15.0f)) / 10.0;
        return slope >= 1.0 - 1.0e-6 ? 1.0e9 : 1.0 / (1.0 - slope);
    }

    double releaseMs (const juce::var& c)
    {
        constexpr double rate = 48000.0;
        auto e = started (rate, settings (1, 0, (int) c["releaseIndex"]));
        run (e, rate, -8.0f, 1.0);
        const float start = e.getGainReductionDb();
        std::vector<float> gr;
        run (e, rate, -120.0f, 6.0, &gr);
        return timeToFractionMs (gr, start, 0.0f, 0.632f, rate);
    }

    // audio-plugins#410: Auto release as every new session has it (the console's two-stage network): the time for the gain
    // reduction to fall by a fraction of what it was, after being held for a while at a steady level. 4:1, 1 ms attack.
    double autoReleaseSeconds (const juce::var& c)
    {
        constexpr double rate = 48000.0;
        auto p = settings (1, 2, autoReleaseIndex);
        p.autoCircuit = true;
        auto e = started (rate, p);
        run (e, rate, -8.0f, (double) c["holdSeconds"]);
        const float start = e.getGainReductionDb();
        std::vector<float> gr;
        run (e, rate, -120.0f, 40.0, &gr);
        return timeToFractionMs (gr, start, 0.0f, (float) (double) c["fractionGone"], rate) / 1000.0;
    }

    double attackMs (const juce::var& c)
    {
        constexpr double rate = 96000.0;
        auto e = started (rate, settings (1, (int) c["attackIndex"], 3));
        run (e, rate, -60.0f, 0.2);
        std::vector<float> gr;
        run (e, rate, -8.0f, 0.4, &gr);
        return timeToFractionMs (gr, 0.0f, gr.back(), 0.632f, rate);
    }

    double thresholdDialDb (const juce::var& c)
    {
        return thresholdDbfs (c["end"].toString() == "max" ? 1000.0f : -1000.0f) - dialZeroDbfs;
    }

    double makeUpGainDb (const juce::var& c)
    {
        auto e = started (48000.0, settings (1, 3, 1, (float) (double) c["setting"]));
        std::vector<float> out;
        const float a = juce::Decibels::decibelsToGain (-60.0f);
        float y = 0.0f;
        for (int i = 0; i < 4800; ++i)
        {
            y = (i & 1) ? -a : a;
            float* ch[] = { &y };
            e.process (ch, 1, 1);
        }
        return juce::Decibels::gainToDecibels (std::abs (y) / a);
    }

    // Where 0.25 dB of reduction starts, at 10:1 minus at 2:1.
    double onsetDifference (const juce::var&)
    {
        auto onset = [] (int r) { float level = -40.0f; while (staticReductionDb (level, 0.0f, r) < 0.25f && level < 0.0f) level += 0.05f; return (double) level; };
        return onset (2) - onset (0);
    }
}

class BusReferenceTests final : public juce::UnitTest
{
public:
    BusReferenceTests() : juce::UnitTest ("Bus Compressor against the SSL G bus compressor (audio-plugins#397)", "BusCompressor") {}

    void runTest() override
    {
        beginTest ("Every published measurement of the unit in the reference file");
        const int n = Songsmith::Reference::run (*this, juce::File (SONGSMITH_REFERENCE_FILE), {
            { "settled_ratio", settledRatio },
            { "release_to_63_percent_ms", releaseMs },
            { "attack_to_63_percent_ms", attackMs },
            { "auto_release_seconds", autoReleaseSeconds },   // audio-plugins#410
            { "threshold_dial_db", thresholdDialDb },
            { "make_up_gain_db", makeUpGainDb },
            { "onset_difference_db", onsetDifference },
        });
        expectGreaterThan (n, 15, "ratios, times, ranges and the knee are all checked");
    }
};

static BusReferenceTests busReferenceTests;
