// audio-plugins#397: the Maximiser against the published behaviour of the Waves L1 Ultramaximizer
// (shared/reference-measurements/maximiser.json), measured on the limiter the plugin runs.

#include <juce_core/juce_core.h>
#include <random>
#include "BrickwallLimiter.h"
#include "../../shared/Tests/SongsmithReference.h"

namespace
{
    constexpr double rate = 48000.0;

    Max::BrickwallLimiter limiter (const juce::var& c)
    {
        Max::BrickwallLimiter l;
        l.prepare (rate);
        l.setTruePeak (false);
        l.setThresholdDb ((float) (double) c["thresholdDb"]);
        l.setCeilingDb ((float) (double) c["ceilingDb"]);
        l.setReleaseMs (100.0f);
        l.reset();
        return l;
    }

    // Full-band noise driven 10 dB into limiting: the loudest sample out, over the ceiling (dB; 0 or below is a brickwall).
    double peakOverCeiling (const juce::var& c)
    {
        auto l = limiter (c);
        std::mt19937 rng (397);
        std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        float peak = 0.0f;
        std::vector<float> block (512);
        for (int b = 0; b < (int) (rate * 2.0 / 512.0); ++b)
        {
            for (auto& s : block)
                s = u (rng);
            float* ch[] = { block.data() };
            l.process (ch, 1, (int) block.size());
            if (b > 4)
                for (auto s : block)
                    peak = juce::jmax (peak, std::abs (s));
        }
        return juce::Decibels::gainToDecibels (peak) - (double) c["ceilingDb"];
    }

    // A quiet sound, below the threshold: the gain it gets (Out Ceiling minus Threshold).
    double quietGain (const juce::var& c)
    {
        auto l = limiter (c);
        const float a = juce::Decibels::decibelsToGain (-40.0f);
        std::vector<float> in (9600), out;
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = a * (float) std::sin (0.05 * (double) i);
        out = in;
        float* ch[] = { out.data() };
        l.process (ch, 1, (int) out.size());
        const int delay = Max::BrickwallLimiter::latencySamples (rate);
        double sumIn = 0.0, sumOut = 0.0;
        for (size_t i = 4800; i < out.size(); ++i)
        {
            sumIn += (double) in[i - (size_t) delay] * in[i - (size_t) delay];
            sumOut += (double) out[i] * out[i];
        }
        return 10.0 * std::log10 (sumOut / sumIn);
    }
}

class MaximiserReferenceTests final : public juce::UnitTest
{
public:
    MaximiserReferenceTests() : juce::UnitTest ("Maximiser against the Waves L1 (audio-plugins#397)", "Maximiser") {}

    void runTest() override
    {
        beginTest ("Every published behaviour of the L1 in the reference file");
        const int n = Songsmith::Reference::run (*this, juce::File (SONGSMITH_REFERENCE_FILE), {
            { "peak_over_ceiling_db", peakOverCeiling },
            { "quiet_gain_db", quietGain },
        });
        expectEquals (n, 2, "the brickwall and the level increase are checked");
    }
};

static MaximiserReferenceTests maximiserReferenceTests;
