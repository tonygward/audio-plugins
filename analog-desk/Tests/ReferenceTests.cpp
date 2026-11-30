// audio-plugins#397: the Analog Desk against the SSL 4000 E channel strip as published in the Waves SSL E-Channel manual
// (shared/reference-measurements/analog-desk.json). Each quantity is measured on the engine the plugin runs.

#include <juce_core/juce_core.h>
#include <memory>
#include "DeskEngine.h"
#include "../../shared/Tests/SongsmithReference.h"

namespace
{
    using namespace SongsmithDesk;
    constexpr float dbuToDbfs = -18.0f;   // the manual's alignment: -18 dBFS = 0 dBu

    std::unique_ptr<Engine> engine (const Params& p, double rate = 48000.0)
    {
        auto e = std::make_unique<Engine>();
        e->prepare (rate);
        e->setParams (p);
        e->reset();
        e->setParams (p);
        return e;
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

    double filterSlope (const juce::var& c)
    {
        Params p;
        const double hz = (double) c["hz"];
        if (c["filter"].toString() == "highPass")
        {
            p.highPassHz = (float) hz;
            auto e = engine (p, 96000.0);
            return e->responseDb (hz / 4.0) - e->responseDb (hz / 8.0);
        }
        p.lowPassHz = (float) hz;
        auto e = engine (p, 192000.0);
        return e->responseDb (hz * 4.0) - e->responseDb (hz * 8.0);
    }

    double filterCorner (const juce::var& c)
    {
        Params p;
        const double hz = (double) c["hz"];
        (c["filter"].toString() == "highPass" ? p.highPassHz : p.lowPassHz) = (float) hz;
        return engine (p, 96000.0)->responseDb (hz);
    }

    double filterRange (const juce::var& c)
    {
        Params p;
        const bool top = c["end"].toString() == "max";
        if (c["filter"].toString() == "highPass")
        {
            p.highPassHz = top ? 1.0e6f : 1.0f;
            return engine (p)->getParams().highPassHz;
        }
        p.lowPassHz = top ? 1.0e6f : 1.0f;
        return engine (p)->getParams().lowPassHz;
    }

    float& bandHz (Params& p, const juce::String& band)
    {
        return band == "lf" ? p.lfHz : band == "lmf" ? p.lmfHz : band == "hmf" ? p.hmfHz : p.hfHz;
    }

    double bandFrequency (const juce::var& c)
    {
        Params p;
        const auto band = c["band"].toString();
        bandHz (p, band) = c["end"].toString() == "max" ? 1.0e6f : 1.0f;
        auto e = engine (p);
        Params clamped = e->getParams();
        return bandHz (clamped, band);
    }

    // A band turned fully up, measured where it does the most: a bell at its centre, a shelf far beyond its corner.
    double bandFullGain (const juce::var& c)
    {
        Params p;
        const auto band = c["band"].toString();
        constexpr double rate = 192000.0;
        if (band == "lf")
        {
            p.lfBell = (bool) c["bell"];
            p.lfHz = p.lfBell ? 100.0f : 30.0f;
            p.lfDb = 99.0f;
            return engine (p, rate)->responseDb (p.lfBell ? 100.0 : 0.5);
        }
        if (band == "hf")
        {
            p.hfBell = (bool) c["bell"];
            p.hfHz = p.hfBell ? 5000.0f : 1500.0f;
            p.hfDb = 99.0f;
            return engine (p, rate)->responseDb (p.hfBell ? 5000.0 : 90000.0);
        }
        const float q = (float) (double) c["q"];
        if (band == "lmf") { p.lmfHz = 1000.0f; p.lmfQ = q; p.lmfDb = 99.0f; }
        else               { p.hmfHz = 3000.0f; p.hmfQ = q; p.hmfDb = 99.0f; }
        return engine (p, rate)->responseDb (band == "lmf" ? 1000.0 : 3000.0);
    }

    double bandQ (const juce::var& c)
    {
        Params p;
        const float v = c["end"].toString() == "max" ? 1000.0f : 0.0f;
        const bool low = c["band"].toString() == "lmf";
        (low ? p.lmfQ : p.hmfQ) = v;
        const auto& clamped = engine (p)->getParams();
        return low ? clamped.lmfQ : clamped.hmfQ;
    }

    double settledRatio (const juce::var&)
    {
        auto settledAt = [] (float overDb)
        {
            Params p;
            p.compThresholdDb = -30.0f; p.compRatio = 1.0e6f; p.compSoftKnee = false; p.compFastAttack = true; p.compReleaseSeconds = 0.1f;
            auto e = engine (p);
            run (*e, 48000.0, -30.0f + overDb, 1.0);
            return e->getGainReductionDb();
        };
        const double slope = (settledAt (20.0f) - settledAt (10.0f)) / 10.0;
        return slope >= 1.0 - 1.0e-6 ? 1.0e9 : 1.0 / (1.0 - slope);
    }

    double thresholdDbu (const juce::var& c)
    {
        Params p;
        const float v = c["end"].toString() == "max" ? 1000.0f : -1000.0f;
        const bool gate = c["section"].toString() == "gate";
        (gate ? p.gateThresholdDb : p.compThresholdDb) = v;
        const auto& clamped = engine (p)->getParams();
        return (gate ? clamped.gateThresholdDb : clamped.compThresholdDb) - dbuToDbfs;
    }

    double fastAttackTimeMs (const juce::var&)
    {
        Params p;
        p.compThresholdDb = -30.0f; p.compRatio = 10.0f; p.compSoftKnee = false; p.compFastAttack = true;
        auto e = engine (p, 96000.0);
        run (*e, 96000.0, -60.0f, 0.1);
        std::vector<float> gr;
        run (*e, 96000.0, -10.0f, 0.3, &gr);
        return timeToFractionMs (gr, 0.0f, gr.back(), 0.632f, 96000.0);
    }

    double releaseMs (const juce::var& c)
    {
        Params p;
        p.compThresholdDb = -30.0f; p.compRatio = 10.0f; p.compSoftKnee = false; p.compFastAttack = true;
        p.compReleaseSeconds = (float) (double) c["seconds"];
        auto e = engine (p);
        run (*e, 48000.0, -10.0f, 0.5);
        const float start = e->getGainReductionDb();
        std::vector<float> gr;
        run (*e, 48000.0, -60.0f, (double) p.compReleaseSeconds * 6.0, &gr);
        return timeToFractionMs (gr, start, 0.0f, 0.632f, 48000.0);
    }

    double gateDepth (const juce::var& c)
    {
        Params p;
        p.gateOn = true; p.gateExpander = false; p.gateFastAttack = true; p.gateReleaseSeconds = 0.1f;
        p.gateThresholdDb = -30.0f; p.gateRangeDb = (float) (double) c["rangeDb"];
        auto e = engine (p);
        run (*e, 48000.0, -70.0f, 1.5);
        return e->getGateReductionDb();
    }

    double trimDb (const juce::var&)
    {
        Params p;
        p.inputTrimDb = 1000.0f;
        auto e = engine (p);
        const float a = juce::Decibels::decibelsToGain (-60.0f);
        float y = 0.0f;
        for (int i = 0; i < 4800; ++i)
        {
            y = (i & 1) ? -a : a;
            float* ch[] = { &y };
            e->process (ch, 1, 1);
        }
        return juce::Decibels::gainToDecibels (std::abs (y) / a);
    }
}

class DeskReferenceTests final : public juce::UnitTest
{
public:
    DeskReferenceTests() : juce::UnitTest ("Analog Desk against the SSL 4000 E channel strip (audio-plugins#397)", "AnalogDesk") {}

    void runTest() override
    {
        beginTest ("Every published measurement of the unit in the reference file");
        const int n = Songsmith::Reference::run (*this, juce::File (SONGSMITH_REFERENCE_FILE), {
            { "filter_slope_db_per_octave", filterSlope },
            { "filter_corner_db", filterCorner },
            { "filter_range_hz", filterRange },
            { "band_frequency_hz", bandFrequency },
            { "band_full_gain_db", bandFullGain },
            { "band_q", bandQ },
            { "settled_ratio", settledRatio },
            { "threshold_dbu", thresholdDbu },
            { "attack_to_63_percent_ms", fastAttackTimeMs },
            { "release_to_63_percent_ms", releaseMs },
            { "gate_depth_db", gateDepth },
            { "trim_db", trimDb },
        });
        expectGreaterThan (n, 35, "filters, bands, dynamics and trims are all checked");
    }
};

static DeskReferenceTests deskReferenceTests;
