// audio-plugins#397: the Optical Leveller against measurements of the Teletronix LA-2A and the UREI LA-3A
// (shared/reference-measurements/optical-leveller.json). Each quantity is measured on the engine the plugin runs.

#include <juce_core/juce_core.h>
#include "OpticalEngine.h"
#include "../../shared/Tests/SongsmithReference.h"

namespace
{
    using namespace SongsmithOptical;
    constexpr double rate = 48000.0;

    Model modelFrom (const juce::var& c)
    {
        const auto m = c["model"].toString();
        return m == "grey" ? Model::grey : m == "solidState" ? Model::solidState : Model::silver;
    }

    Params paramsFrom (const juce::var& c)
    {
        Params p;
        p.peakReduction = c["peakReduction"].isVoid() ? 50.0f : (float) c["peakReduction"];
        p.limit = (bool) c["limit"];
        p.model = modelFrom (c);
        p.circuit = (bool) c["circuit"];   // audio-plugins#409
        return p;
    }

    // A constant-envelope signal (+A, -A, ...), so the level is a true step at any sample rate.
    void run (Engine& e, float levelDb, double seconds, std::vector<float>* gr = nullptr)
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

    double timeToFractionMs (const std::vector<float>& gr, float start, float end, float fraction)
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

    double attackMs (const juce::var& c)
    {
        Engine e;
        e.prepare (rate);
        e.setParams (paramsFrom (c));
        std::vector<float> gr;
        run (e, (float) c["levelDb"], 0.5, &gr);
        return timeToFractionMs (gr, 0.0f, gr.back(), 0.632f);
    }

    double releaseHalfMs (const juce::var& c)
    {
        Engine e;
        e.prepare (rate);
        e.setParams (paramsFrom (c));
        run (e, (float) c["levelDb"], (double) c["signalSeconds"]);
        const float start = e.getGainReductionDb();
        std::vector<float> gr;
        run (e, -120.0f, 3.0, &gr);
        return timeToFractionMs (gr, start, 0.0f, 0.5f);
    }

    // The ratio once settled, from the reduction at two levels well above the threshold.
    double settledRatio (const juce::var& c)
    {
        auto settledAt = [&c] (float overDb)
        {
            Engine e;
            e.prepare (rate);
            const auto p = paramsFrom (c);
            e.setParams (p);
            run (e, thresholdDb (p.peakReduction) + overDb, 8.0);
            return e.getGainReductionDb();
        };
        const double slope = (settledAt (20.0f) - settledAt (10.0f)) / 10.0;
        return slope >= 1.0 - 1.0e-6 ? 1.0e9 : 1.0 / (1.0 - slope);
    }
}

class OpticalReferenceTests final : public juce::UnitTest
{
public:
    OpticalReferenceTests() : juce::UnitTest ("Optical Leveller against the LA-2A and LA-3A (audio-plugins#397)", "OpticalLeveller") {}

    void runTest() override
    {
        beginTest ("Every published measurement of the units in the reference file");
        const int n = Songsmith::Reference::run (*this, juce::File (SONGSMITH_REFERENCE_FILE), {
            { "attack_to_63_percent_ms", attackMs },
            { "release_to_50_percent_ms", releaseHalfMs },
            { "settled_ratio", settledRatio },
            { "limit_response_db", [] (const juce::var& c)   // audio-plugins#421: the engine's own filter, at 48 kHz
              {
                  Engine e;
                  e.prepare (48000.0);
                  Params p;
                  p.limitResponse = (float) (double) c["amount"];
                  e.setParams (p);
                  return e.limitResponseGainDb ((double) c["hz"]);
              } },
            { "side_chain_drop_db", [] (const juce::var& c) { return (double) sideChainDropDb ((float) c["reductionDb"]); } },   // audio-plugins#409
        });
        expectGreaterThan (n, 12, "the attack, release, ratios and the side chain are all checked");
    }
};

static OpticalReferenceTests opticalReferenceTests;
