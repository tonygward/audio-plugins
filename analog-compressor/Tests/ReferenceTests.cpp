// audio-plugins#397: the Analog Compressor against the published specification of the UREI / Universal Audio 1176LN
// (shared/reference-measurements/analog-compressor.json), measured with the procedures in EngineMeasure.h.

#include <juce_core/juce_core.h>
#include "EngineMeasure.h"
#include "../../shared/Tests/SongsmithReference.h"

namespace
{
    double attackMs (const juce::var& c)
    {
        return Measure::attackSeconds ((double) c["rate"], 0, (float) (double) c["knob"], 20.0f) * 1000.0;
    }

    double releaseMs (const juce::var& c)
    {
        return Measure::releaseSeconds ((double) c["rate"], 0, (float) (double) c["knob"], 10.0f) * 1000.0;
    }

    // The ratio once settled, from the static curve 20 and 30 dB over the threshold (well above every knee).
    double settledRatio (const juce::var& c)
    {
        const int r = (int) c["ratioIndex"];
        FET::Engine e;
        e.prepare (48000.0);
        e.setRatioIndex (r);
        const float t = FET::Engine::thresholdsDb[(size_t) r];
        const double slope = (e.staticGainReductionDb (t + 30.0f) - e.staticGainReductionDb (t + 20.0f)) / 10.0;
        return slope >= 1.0 - 1.0e-6 ? 1.0e9 : 1.0 / (1.0 - slope);
    }
}

class AnalogCompressorReferenceTests final : public juce::UnitTest
{
public:
    AnalogCompressorReferenceTests() : juce::UnitTest ("Analog Compressor against the 1176LN (audio-plugins#397)", "FET") {}

    void runTest() override
    {
        beginTest ("Every published measurement of the unit in the reference file");
        const int n = Songsmith::Reference::run (*this, juce::File (SONGSMITH_REFERENCE_FILE), {
            { "attack_ms", attackMs },
            { "release_ms", releaseMs },
            { "settled_ratio", settledRatio },
        });
        expectGreaterThan (n, 7, "attack, release and all four ratios are checked");
    }
};

static AnalogCompressorReferenceTests analogCompressorReferenceTests;
