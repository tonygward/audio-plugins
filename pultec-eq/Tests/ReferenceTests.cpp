// audio-plugins#397: the Passive EQ against the published panels of the Pultec EQP-1A, MEQ-5 and HLF-3C
// (shared/reference-measurements/passive-eq.json). Gains and slopes are measured on the engine's own response, settled.

#include <juce_core/juce_core.h>
#include "PassiveEngine.h"
#include "../../shared/Tests/SongsmithReference.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace
{
    using namespace SongsmithPassive;

    // The response once the gains have glided to their settings. PEQ-07 (audio-plugins#408): the Tone Shaper is measured as
    // every new session has it, the EQP-1A circuit (Params::circuit); the other modes are the same in both voicings.
    float settled (Params p, double rate, double hz)
    {
        p.circuit = true;
        p.filterCircuit = true;   // audio-plugins#416: the Frequency Filter as every new session has it, the HLF-3C's ladder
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
        // The panel's 18 dB is the boost at the sharpest Bandwidth: in the EQP-1A circuit, broadening lowers it (PEQ-07).
        if (control == "highBoost")   { p.highBoostFrequencyIndex = 3; p.highBoostDb = 99.0f; p.bandwidth = 0.0f; return settled (p, 48000.0, 8000.0); }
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
            // Half of its own peak: in the EQP-1A circuit (PEQ-07) broadening also lowers the boost, so a fixed level would not do.
            const double half = settled (p, 192000.0, 8000.0) / 2.0;
            double lo = 8000.0, hi = 8000.0;
            while (lo > 20.0 && settled (p, 192000.0, lo) > half) lo /= 1.02;
            while (hi < 80000.0 && settled (p, 192000.0, hi) > half) hi *= 1.02;
            return std::log2 (hi / lo);
        };
        return widthAtHalf (1.0f) - widthAtHalf (0.0f);
    }

    // HW-01 / PEQ-07 (audio-plugins#408): figures from the EQP-1A circuit model (docs/hardware-reference/circuits/eqp1a).
    // The engine is settled once, then its response is read across a logarithmic grid.
    template <typename Fn>
    void scan (Params p, double rate, double lo, double hi, Fn&& visit)
    {
        p.circuit = true;
        Engine e;
        e.prepare (rate);
        e.setParams (p);
        std::vector<float> silence (4096, 0.0f);
        for (int i = 0; i < (int) (rate / 4096.0) + 2; ++i)
        {
            float* ch[] = { silence.data() };
            e.process (ch, 1, (int) silence.size());
        }
        const int n = 800;
        for (int i = 0; i < n; ++i)
        {
            const double f = lo * std::pow (hi / lo, i / (double) (n - 1));
            visit (f, (double) e.responseDb (f));
        }
    }

    // Low Boost and Low Cut both at their largest amounts at one switch position: where the dip above the boost is, and how deep.
    std::pair<double, double> boostAndCutDip (const juce::var& c)
    {
        Params p;
        p.lowFrequencyIndex = (int) c["index"];
        p.lowBoostDb = maxLowBoostDb;
        p.lowCutDb = maxLowCutDb;
        double dipDb = 1.0e9, dipHz = 0.0;
        scan (p, 96000.0, 20.0, 5000.0, [&] (double f, double db) { if (db < dipDb) { dipDb = db; dipHz = f; } });
        return { dipHz, dipDb };
    }
    double boostAndCutDipHz (const juce::var& c) { return boostAndCutDip (c).first; }
    double boostAndCutDipDb (const juce::var& c) { return boostAndCutDip (c).second; }

    // High Boost at its largest amount at 8 kHz, at a Bandwidth (0 sharp, 1 broad): its peak, and its width at half the peak in octaves.
    std::pair<double, double> highBoostShape (const juce::var& c)
    {
        Params p;
        p.highBoostFrequencyIndex = 3;
        p.highBoostDb = maxHighBoostDb;
        p.bandwidth = (float) (double) c["bandwidth"];
        std::vector<std::pair<double, double>> curve;
        scan (p, 192000.0, 500.0, 80000.0, [&] (double f, double db) { curve.emplace_back (f, db); });   // 192 kHz: the top octave is not squeezed
        double peak = -1.0e9;
        for (auto& [f, db] : curve) peak = juce::jmax (peak, db);
        double lo = 0.0, hi = 0.0;
        for (auto& [f, db] : curve)
            if (db > peak / 2.0) { if (lo == 0.0) lo = f; hi = f; }
        return { peak, std::log2 (hi / lo) };
    }
    double highBoostPeakDb (const juce::var& c) { return highBoostShape (c).first; }
    double highBoostWidthOctaves (const juce::var& c) { return highBoostShape (c).second; }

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

    // audio-plugins#416: how far down (dB, positive) a position of the HLF-3C's low cut or high cut is, 'octaves' beyond its panel frequency.
    double cutAttenuation (const juce::var& c, bool lowCut)
    {
        Params p;
        p.mode = Mode::frequencyFilter;
        const int i = (int) c["position"];
        const double ratio = std::pow (2.0, (double) c["octaves"]);
        if (lowCut)
        {
            p.highPassIndex = i;
            return -(double) settled (p, 96000.0, (double) highPassFrequencies[(size_t) i] / ratio);
        }
        p.lowPassIndex = i;
        const double at = (double) lowPassFrequencies[(size_t) i] * ratio;
        // A sample rate high enough that the bilinear transform's own bending of the top of the band does not enter: this checks the filter's shape.
        return -(double) settled (p, std::max (192000.0, 48.0 * at), at);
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
            { "low_cut_attenuation_db",  [] (const juce::var& c) { return cutAttenuation (c, true); } },    // audio-plugins#416
            { "high_cut_attenuation_db", [] (const juce::var& c) { return cutAttenuation (c, false); } },
            { "boost_and_cut_dip_hz", boostAndCutDipHz },
            { "boost_and_cut_dip_db", boostAndCutDipDb },
            { "high_boost_peak_db", highBoostPeakDb },
            { "high_boost_width_octaves", highBoostWidthOctaves },
        });
        expectGreaterThan (n, 80, "every switch position, gain and slope is checked");

        beginTest ("Every switch has exactly the published number of positions");
        expectEquals ((int) midDipFrequencies.size(), 11, "MEQ-5 dip");
        expectEquals ((int) midHighFrequencies.size(), 5, "MEQ-5 high peak");
        expectEquals ((int) highPassFrequencies.size(), 11, "HLF-3C low cut, with Off");
        expectEquals ((int) lowPassFrequencies.size(), 11, "HLF-3C high cut, with Off");
    }
};

static PassiveReferenceTests passiveReferenceTests;
