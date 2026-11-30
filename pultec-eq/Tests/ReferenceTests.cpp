// audio-plugins#397: the Passive EQ against the published panels of the Pultec EQP-1A, MEQ-5 and HLF-3C
// (shared/reference-measurements/passive-eq.json). Gains and slopes are measured on the engine's own response, settled.

#include <juce_core/juce_core.h>
#include "PassiveEngine.h"
#include "../../shared/Tests/SongsmithReference.h"

namespace
{
    using namespace SongsmithPassive;

    // The response once the gains have glided to their settings.
    float settled (Params p, double rate, double hz)
    {
        Engine e;
        e.prepare (rate);
        e.setParams (p);
        std::vector<float> silence (4096, 0.0f);
        for (int i = 0; i < (int) (rate / 4096.0) + 2; ++i)
        {
            float* ch[] = { silence.data() };
            e.process (ch, 1, (int) silence.size());
        }
        return e.responseDb (hz);
    }

    double switchPositionHz (const juce::var& c)
    {
        const auto sw = c["switch"].toString();
        const int i = (int) c["index"];
        auto at = [i] (const auto& list) { return i >= 0 && i < (int) list.size() ? (double) list[(size_t) i] : -1.0; };
        if (sw == "lowFrequency")       return at (lowFrequencies);
        if (sw == "highBoostFrequency") return at (highBoostFrequencies);
        if (sw == "highCutFrequency")   return at (highCutFrequencies);
        if (sw == "midLowFrequency")    return at (midLowFrequencies);
        if (sw == "midDipFrequency")    return at (midDipFrequencies);
        if (sw == "midHighFrequency")   return at (midHighFrequencies);
        if (sw == "highPass")           return at (highPassFrequencies);
        if (sw == "lowPass")            return at (lowPassFrequencies);
        return -1.0;
    }

    // A control turned fully up, measured where it does the most (a shelf far beyond its corner, a peak at its centre).
    double fullGainDb (const juce::var& c)
    {
        const auto control = c["control"].toString();
        Params p;
        if (control == "lowBoost")    { p.lowFrequencyIndex = 0; p.lowBoostDb = 99.0f; return settled (p, 48000.0, 0.5); }
        if (control == "lowCut")      { p.lowFrequencyIndex = 0; p.lowCutDb = 99.0f;   return settled (p, 48000.0, 0.5); }
        if (control == "highBoost")   { p.highBoostFrequencyIndex = 3; p.highBoostDb = 99.0f; return settled (p, 48000.0, 8000.0); }
        if (control == "highCut")     { p.highCutFrequencyIndex = 0; p.highCutDb = 99.0f;  return settled (p, 192000.0, 90000.0); }
        p.mode = Mode::midShaper;
        if (control == "midLowBoost")  { p.midLowFrequencyIndex = 2; p.midLowBoostDb = 99.0f; return settled (p, 48000.0, 500.0); }
        if (control == "midDip")       { p.midDipFrequencyIndex = 4; p.midDipDb = 99.0f;      return settled (p, 48000.0, 1000.0); }
        if (control == "midHighBoost") { p.midHighFrequencyIndex = 2; p.midHighBoostDb = 99.0f; return settled (p, 48000.0, 3000.0); }
        return -1000.0;
    }

    // How much broader the high boost is at Bandwidth 10 than at Bandwidth 0, in octaves at half its boost.
    double bandwidthBroadening (const juce::var&)
    {
        auto widthAtHalf = [] (float bandwidth01)
        {
            Params p;
            p.highBoostFrequencyIndex = 3;   // 8 kHz
            p.highBoostDb = 12.0f;
            p.bandwidth = bandwidth01;
            double lo = 8000.0, hi = 8000.0;
            while (lo > 20.0 && settled (p, 96000.0, lo) > 6.0f) lo /= 1.02;
            while (hi < 40000.0 && settled (p, 96000.0, hi) > 6.0f) hi *= 1.02;
            return std::log2 (hi / lo);
        };
        return widthAtHalf (1.0f) - widthAtHalf (0.0f);
    }

    // The slope well past the corner, in dB per octave (between two and three octaves away).
    double filterSlope (const juce::var& c)
    {
        Params p;
        p.mode = Mode::frequencyFilter;
        const int i = (int) c["index"];
        if (c["filter"].toString() == "highPass")
        {
            p.highPassIndex = i;
            const double f = highPassFrequencies[(size_t) i];
            return settled (p, 96000.0, f / 4.0) - settled (p, 96000.0, f / 8.0);
        }
        p.lowPassIndex = i;
        const double f = lowPassFrequencies[(size_t) i];
        return settled (p, 192000.0, f * 4.0) - settled (p, 192000.0, f * 8.0);
    }
}

class PassiveReferenceTests final : public juce::UnitTest
{
public:
    PassiveReferenceTests() : juce::UnitTest ("Passive EQ against the EQP-1A, MEQ-5 and HLF-3C (audio-plugins#397)", "PassiveEQ") {}

    void runTest() override
    {
        beginTest ("Every published panel value and measurement of the units in the reference file");
        const int n = Songsmith::Reference::run (*this, juce::File (SONGSMITH_REFERENCE_FILE), {
            { "switch_position_hz", switchPositionHz },
            { "full_gain_db", fullGainDb },
            { "bandwidth_broadening_octaves", bandwidthBroadening },
            { "filter_slope_db_per_octave", filterSlope },
        });
        expectGreaterThan (n, 60, "every switch position, gain and slope is checked");

        beginTest ("Every switch has exactly the published number of positions");
        expectEquals ((int) midDipFrequencies.size(), 11, "MEQ-5 dip");
        expectEquals ((int) midHighFrequencies.size(), 5, "MEQ-5 high peak");
        expectEquals ((int) highPassFrequencies.size(), 11, "HLF-3C low cut, with Off");
        expectEquals ((int) lowPassFrequencies.size(), 11, "HLF-3C high cut, with Off");
    }
};

static PassiveReferenceTests passiveReferenceTests;
