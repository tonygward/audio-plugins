#pragma once

#include <complex>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <limits>

// Songsmith Optical Leveller engine (OPT-01): an LA-2A-inspired optical leveller. The design choices, which
// behaviours are published and which are Songsmith's own, and the test that checks each, are written down in
// optical-leveller/docs/engine.md.
//
//   input -> level detector (smoothed power of the loudest channel, in dB; one detector so the stereo image holds)
//         -> gain computer (Peak Reduction sets the threshold; Compress or Limit sets the ratio and knee)
//         -> optical cell: two light-sensitive parts that both darken in about 10 ms, then let go at their own pace.
//            One lets go quickly (about 60 ms to half), the other slowly (0.5 to 5 seconds). The longer and harder
//            the signal has pushed, the more of the reduction sits in the slow part, which is the optical "memory".
//         -> one gain applied to every channel, then Gain
//
// No latency, no look-ahead. process() does not allocate, lock or log; prepare() and reset() are for the message thread.
namespace SongsmithOptical
{
    // songsmithstudio#22: three models. Silver is the engine as it always was (every earlier session sounds the same);
    // Grey and Solid State change only the timing of the cell and the knee. See docs/engine.md "Models".
    enum class Model { silver = 0, grey = 1, solidState = 2 };
    inline constexpr int numModels = 3;

    struct Params
    {
        float peakReduction = 40.0f;   // 0 to 100: how much of the signal drives the optical cell
        float gainDb        = 0.0f;    // 0 to 40: the make-up Gain after the cell
        bool  limit         = false;   // false = Compress (gentle), true = Limit (firm)
        Model model         = Model::silver;
        float limitResponse = 0.0f;    // audio-plugins#421: 0 to 1, the LA-2A's rear Limit response control (R37) from flat to its largest. Ignored by Solid State
        bool  circuit       = false;   // audio-plugins#409: the LA-2A's own side chain (see sideChainDropDb). Off for sessions saved before; ignored by Solid State
    };

    inline constexpr float minPeakReduction = 0.0f, maxPeakReduction = 100.0f;
    inline constexpr float minGainDb = 0.0f, maxGainDb = 40.0f;

    // The level that ends up at "0 VU" on the meter and at which the factory presets are level-matched.
    inline constexpr float referenceLevelDb = -18.0f;

    // --- Published behaviour (Universal Audio's LA-2A specification), used as targets -----------------------------
    inline constexpr float attackSeconds = 0.010f;            // "attack time 10 ms"
    inline constexpr float halfReleaseSeconds = 0.060f;       // "50 % release in about 0.06 s" for a short signal
    inline constexpr float slowestReleaseSeconds = 5.0f;      // "complete release 0.5 to 5 s", by how long and how hard it was pushed
    inline constexpr float quickestSlowReleaseSeconds = 0.5f;

    // --- Songsmith design choices ----------------------------------------------------------------------------------
    // audio-plugins#397: Compress is about 3 to 1 and Limit about infinity to 1, as Universal Audio publishes for the LA-2A
    // (both vary with the signal on the hardware). Limit was 12 to 1 before.
    inline constexpr float compressRatio = 3.0f, limitRatio = std::numeric_limits<float>::infinity();
    inline constexpr float compressKneeDb = 10.0f, limitKneeDb = 4.0f;
    inline constexpr float cellAttackSeconds = 0.0085f;       // with the detector below, the reduction reaches 63 % in about attackSeconds
    inline constexpr float detectorSeconds = 0.002f;          // how quickly the detector follows the signal's power
    inline constexpr float memoryRiseSeconds = 3.0f, memoryFallSeconds = 8.0f;   // how fast the cell's memory builds and fades
    inline constexpr float memoryFullDb = 10.0f;              // reduction held this long makes the memory "full"
    inline constexpr float fastShareQuiet = 0.90f;            // share of the reduction in the quick part after a short signal...
    inline constexpr float fastShareFull = 0.25f;             // ...and when the memory is full

    // The release time constant of the quick part: gives half the release in halfReleaseSeconds once the slow part is
    // taken into account (see docs/engine.md).
    inline constexpr float quickReleaseSeconds = 0.069f;

    // --- Models (songsmithstudio#22) ---------------------------------------------------------------------------------
    // Silver: the LA-2A timing above, unchanged. Solid State: inspired by the LA-3A. audio-plugins#397: its attack follows the
    // original UREI catalogue, "less than 250 microseconds to 0.5 milliseconds depending on program material" (it was 1.3 ms,
    // from a later manual's "1.5 ms or less"), with the same two-stage release (the catalogue's 0.5 to 5 s). Grey: inspired by the earlier grey-faced
    // LA-2A, described as a little slower than the Silver; no figures are published, so its slower attack and softer
    // Compress knee are Songsmith design choices.
    struct Voicing
    {
        float cellAttackSeconds, detectorSeconds, compressKneeDb, limitKneeDb;
    };

    inline Voicing voicingFor (Model m) noexcept
    {
        switch (m)
        {
            case Model::grey:       return { 0.0135f, 0.0025f, 14.0f, limitKneeDb + 2.0f };   // about 15 ms to 63 %, a smoother knee
            case Model::solidState: return { 0.00030f, 0.00008f, compressKneeDb - 4.0f, limitKneeDb };   // about 0.35 ms to 63 %, a firmer knee
            case Model::silver:
            default:                return { cellAttackSeconds, detectorSeconds, compressKneeDb, limitKneeDb };
        }
    }

    // --- The LA-2A's side chain, from its schematic (audio-plugins#409) --------------------------------------------------
    // The 1966 Teletronix schematic (S-1014-1J) and manual put the side chain's tap at the junction of R6 (68 kOhm) and R7
    // (2.7 kOhm), inside the optical attenuator: input transformer -> R6 -> tap -> R7 -> [cell in parallel with the 100 kOhm
    // Gain control R1] -> the first valve. So the side chain hears the input, but the cell's own attenuation pulls the tap down.
    // That is a partial feedback loop. The tap's share of the input is (A + k (1 - A)) / a0, where A is the audio path's gain,
    // k = R7 / (R6 + R7) is the floor the tap never falls below, and a0 is the share with the cell dark. Values are read from
    // the scan; see docs/hardware-reference/circuits/la2a/README.md.
    inline constexpr double sideChainSeriesOhms = 68000.0, sideChainTapOhms = 2700.0, sideChainLoadOhms = 100000.0;
    inline constexpr double sideChainDarkGain = sideChainLoadOhms / (sideChainSeriesOhms + sideChainTapOhms + sideChainLoadOhms);   // the audio path's gain with the cell dark
    inline constexpr double sideChainFloor = sideChainTapOhms / (sideChainSeriesOhms + sideChainTapOhms);
    inline constexpr double sideChainDarkShare = sideChainDarkGain + sideChainFloor * (1.0 - sideChainDarkGain);

    // How many dB (zero or negative) the side chain's drive falls when the cell is holding back 'reductionDb' dB of gain.
    inline float sideChainDropDb (float reductionDb) noexcept
    {
        const double a = sideChainDarkGain * std::pow (10.0, -(double) juce::jmax (0.0f, reductionDb) * 0.05);
        return (float) (20.0 * std::log10 ((a + sideChainFloor * (1.0 - a)) / sideChainDarkShare));
    }

    // With the loop closed, the gain computer's own curve is steeper, so the unit as a whole still follows the published
    // static curve (about 3 to 1 in Compress, about infinity to 1 in Limit). The loop's effect is on timing: it acts sooner
    // when the reduction is light and the loop is strong, and more slowly when it is deep and the tap has hit its floor.
    // The two scales below stretch the cell's intrinsic times so the measured attack and release stay at the published
    // figures at the reference conditions of the tests (docs/engine.md).
    inline constexpr float circuitAttackScale = 2.19f, circuitQuickReleaseScale = 1.02f;

    // --- The Limit response control, from the same schematic (audio-plugins#421) ---------------------------------------------
    // The rear "LIM. RESP. ADJ." control R37 (0 to 1 MOhm) has C12 (.001 uF) across it and feeds the Peak Reduction control R2
    // (100 kOhm). With Z = R37 / (1 + s R37 C12), the side chain's response is R2 / (R2 + Z) = (1 + s tau) / ((1 + k) + s tau),
    // tau = R37 C12 and k = R37 / R2: one zero and one pole, flat at R37 = 0. At 1 MOhm the zero is at 159 Hz and the pole at 1.75 kHz.
    // The control's taper is not published, so the amount (0 to 1) is taken as the share of 1 MOhm (a Songsmith choice).
    inline constexpr double limitResponseMaxOhms = 1.0e6, limitResponsePeakReductionOhms = 100000.0, limitResponseFarads = 1.0e-9;

    // The response in dB of the side chain's drive at a frequency for an amount of the control, from the circuit.
    inline double limitResponseDb (double hz, double amount) noexcept
    {
        const double r37 = limitResponseMaxOhms * juce::jlimit (0.0, 1.0, amount);
        const double wTau = 2.0 * juce::MathConstants<double>::pi * hz * r37 * limitResponseFarads;
        const double k = r37 / limitResponsePeakReductionOhms;
        return 10.0 * std::log10 ((1.0 + wTau * wTau) / ((1.0 + k) * (1.0 + k) + wTau * wTau));
    }

    inline bool usesLoop (const Params& p) noexcept { return p.circuit && p.model != Model::solidState; }

    // The signal level (RMS dBFS) at which Peak Reduction starts to reduce the gain. Lower numbers start sooner.
    inline float thresholdDb (float peakReduction) noexcept
    {
        return -4.0f - 0.36f * juce::jlimit (minPeakReduction, maxPeakReduction, peakReduction);
    }

    // The steady gain reduction in dB (zero or positive) for a steady level, before the optical cell's timing.
    // A quadratic soft knee centred on the threshold.
    inline float staticReductionDb (float levelDb, float peakReduction, bool limit, Model model = Model::silver) noexcept
    {
        const auto v = voicingFor (model);
        const float ratio = limit ? limitRatio : compressRatio, knee = limit ? v.limitKneeDb : v.compressKneeDb;
        const float over = levelDb - thresholdDb (peakReduction);
        const float slope = 1.0f - 1.0f / ratio;
        if (over <= -0.5f * knee)
            return 0.0f;
        if (over >= 0.5f * knee)
            return over * slope;
        const float x = over + 0.5f * knee;
        return slope * x * x / (2.0f * knee);
    }

    class Engine
    {
    public:
        static constexpr int maxChannels = 2;

        void prepare (double newSampleRate)
        {
            sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
            voiceCoefficients();
            limitFilterCoefficients();
            controlStep = juce::jmax (1, juce::roundToInt (sampleRate / 3000.0));   // the slow quantities update about 3000 times a second
            gain.reset (sampleRate, 0.02);
            reset();
        }

        void reset()
        {
            power = 0.0f;
            limitState.fill (0.0f);
            quick = slow = memoryDb = 0.0f;
            slowCoef = coefficient (quickestSlowReleaseSeconds);
            fastShare = fastShareQuiet;
            stepCounter = 0;
            maxReduction = 0.0f;
            gain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.gainDb));
        }

        void setParams (const Params& p) noexcept
        {
            const bool newVoice = p.model != params.model || usesLoop (p) != usesLoop (params);
            const bool newFilter = p.limitResponse != params.limitResponse || p.model != params.model;
            const auto before = params;
            params = p;
            params.peakReduction = juce::jlimit (minPeakReduction, maxPeakReduction, p.peakReduction);
            params.gainDb = juce::jlimit (minGainDb, maxGainDb, p.gainDb);
            params.limitResponse = std::isfinite (p.limitResponse) ? juce::jlimit (0.0f, 1.0f, p.limitResponse) : 0.0f;
            if (newFilter)
                limitFilterCoefficients();   // a few arithmetic operations: safe on the audio thread
            if (newVoice)
                voiceCoefficients();   // only a few exp() calls: no allocation, safe on the audio thread
            if (usesLoop (params) && (! loopBuilt || params.peakReduction != before.peakReduction || params.limit != before.limit
                                      || params.model != before.model || ! usesLoop (before)))
                buildLoopCurve();      // a fixed-size table: no allocation, safe on the audio thread
            gain.setTargetValue (juce::Decibels::decibelsToGain (params.gainDb));
        }

        const Params& getParams() const noexcept { return params; }

        // How the detector's input is filtered at a frequency, in dB (0 when the Limit response is flat or the model ignores it).
        // The digital filter's own response, for the tests, so it can be compared with limitResponseDb.
        double limitResponseGainDb (double hz) const noexcept
        {
            if (! limitOn)
                return 0.0;
            const double w = 2.0 * juce::MathConstants<double>::pi * hz / sampleRate;
            const std::complex<double> z1 = std::polar (1.0, -w);
            return 20.0 * std::log10 (std::abs ((double) limitB0 + (double) limitB1 * z1) / std::abs (1.0 + (double) limitA1 * z1));
        }

        void process (float* const* channels, int numChannels, int numSamples) noexcept
        {
            numChannels = juce::jlimit (0, maxChannels, numChannels);
            const bool loop = usesLoop (params) && loopBuilt;
            for (int i = 0; i < numSamples; ++i)
            {
                float loudest = 0.0f;
                for (int c = 0; c < numChannels; ++c)
                {
                    const float x = channels[c][i];
                    if (std::isfinite (x))
                    {
                        const float heard = limitOn ? limitFilter (c, x) : x;   // audio-plugins#421: what the side chain listens to
                        loudest = juce::jmax (loudest, heard * heard);
                    }
                }
                power += (loudest - power) * detectorCoef;
                if (power < 1.0e-20f)
                    power = 0.0f;   // keep the detector clear of denormal numbers in silence

                if (stepCounter == 0)
                    updateControl();
                if (++stepCounter >= controlStep)
                    stepCounter = 0;

                // Both parts of the cell darken at the same quick rate, and let go each at their own.
                const float level = power > 0.0f ? 10.0f * std::log10 (power) : -120.0f;
                const float target = loop ? loopTarget (level + sideChainDropDb (quick + slow))
                                          : staticReductionDb (level, params.peakReduction, params.limit, params.model);
                quick += (target * fastShare - quick) * (target * fastShare > quick ? attackCoef : quickCoef);
                slow  += (target * (1.0f - fastShare) - slow) * (target * (1.0f - fastShare) > slow ? attackCoef : slowCoef);
                if (quick < 1.0e-9f) quick = 0.0f;
                if (slow < 1.0e-9f) slow = 0.0f;

                const float reduction = quick + slow;
                maxReduction = juce::jmax (maxReduction, reduction);
                const float linear = reduction > 0.0f ? std::pow (10.0f, -reduction * 0.05f) : 1.0f;
                const float g = gain.getNextValue() * linear;
                for (int c = 0; c < numChannels; ++c)
                    channels[c][i] *= g;
            }
        }

        // The current total gain reduction in dB (positive), for the meter and the tests.
        float getGainReductionDb() const noexcept { return quick + slow; }

        // The deepest reduction since the last read, in dB (positive).
        float readMaxReductionDb() noexcept
        {
            const float r = maxReduction;
            maxReduction = getGainReductionDb();
            return r;
        }

        // How full the cell's memory is, 0 to 1 (for the tests and the documentation).
        float getMemory() const noexcept { return juce::jlimit (0.0f, 1.0f, memoryDb / memoryFullDb); }

    private:
        // The Limit response network as one first-order section (bilinear, matched at the pole), on the detector's input only.
        void limitFilterCoefficients() noexcept
        {
            limitOn = params.limitResponse > 0.0f && params.model != Model::solidState;
            if (! limitOn)
                return;
            const double r37 = limitResponseMaxOhms * (double) params.limitResponse;
            const double tau = r37 * limitResponseFarads;
            const double k = r37 / limitResponsePeakReductionOhms;
            const double poleW = (1.0 + k) / tau;
            const double c = poleW / std::tan (juce::jmin (poleW / (2.0 * sampleRate), 1.5));   // matched at the pole
            const double a0 = 1.0 + k + tau * c;
            limitB0 = (float) ((1.0 + tau * c) / a0);
            limitB1 = (float) ((1.0 - tau * c) / a0);
            limitA1 = (float) ((1.0 + k - tau * c) / a0);
        }

        float limitFilter (int c, float x) noexcept
        {
            const float y = limitB0 * x + limitState[(size_t) c];
            float s = limitB1 * x - limitA1 * y;
            if (std::abs (s) < 1.0e-20f)
                s = 0.0f;
            limitState[(size_t) c] = s;
            return y;
        }

        void voiceCoefficients() noexcept
        {
            const auto v = voicingFor (params.model);
            detectorCoef = coefficient (v.detectorSeconds);
            const bool loop = usesLoop (params);
            attackCoef = coefficient (v.cellAttackSeconds * (loop ? circuitAttackScale : 1.0f));
            quickCoef = coefficient (quickReleaseSeconds * (loop ? circuitQuickReleaseScale : 1.0f));
        }

        // The gain computer for the closed loop: the reduction this tap level should lead to, so that at rest the unit follows
        // staticReductionDb exactly. Built from that curve: for each input level L the unit settles at F(L) with the tap at
        // L + drop (F(L)), so the computer maps the tap level to F. Monotonic, so it is a table with a binary search.
        void buildLoopCurve() noexcept
        {
            for (int i = 0; i < loopPoints; ++i)
            {
                const float level = loopLowDb + (float) i * loopStepDb;
                const float reduction = staticReductionDb (level, params.peakReduction, params.limit, params.model);
                loopTap[(size_t) i] = level + sideChainDropDb (reduction);
                loopReduction[(size_t) i] = reduction;
            }
            loopBuilt = true;
        }

        float loopTarget (float tapDb) const noexcept
        {
            if (tapDb <= loopTap[0])
                return loopReduction[0];
            const int last = loopPoints - 1;
            if (tapDb >= loopTap[(size_t) last])
            {
                const float slope = (loopReduction[(size_t) last] - loopReduction[(size_t) last - 1]) / juce::jmax (1.0e-6f, loopTap[(size_t) last] - loopTap[(size_t) last - 1]);
                return loopReduction[(size_t) last] + (tapDb - loopTap[(size_t) last]) * slope;
            }
            int lo = 0, hi = last;
            while (hi - lo > 1)
            {
                const int mid = (lo + hi) / 2;
                (loopTap[(size_t) mid] <= tapDb ? lo : hi) = mid;
            }
            const float span = loopTap[(size_t) hi] - loopTap[(size_t) lo];
            const float t = span > 1.0e-9f ? (tapDb - loopTap[(size_t) lo]) / span : 0.0f;
            return loopReduction[(size_t) lo] + t * (loopReduction[(size_t) hi] - loopReduction[(size_t) lo]);
        }

        float coefficient (float seconds) const noexcept
        {
            return 1.0f - std::exp (-1.0f / (float) (sampleRate * (double) seconds));
        }

        // Runs every few hundred microseconds: the memory builds with the reduction held, and sets how the reduction
        // is shared between the quick and the slow part and how slowly the slow part lets go.
        void updateControl() noexcept
        {
            const float reduction = quick + slow;
            const float stepSeconds = (float) controlStep / (float) sampleRate;
            const float seconds = reduction > memoryDb ? memoryRiseSeconds : memoryFallSeconds;
            memoryDb += (reduction - memoryDb) * (1.0f - std::exp (-stepSeconds / seconds));
            if (memoryDb < 1.0e-6f)
                memoryDb = 0.0f;

            const float full = getMemory();
            fastShare = fastShareQuiet + (fastShareFull - fastShareQuiet) * full;
            const float slowSeconds = quickestSlowReleaseSeconds + (slowestReleaseSeconds - quickestSlowReleaseSeconds) * full;
            slowCoef = 1.0f - std::exp (-1.0f / (float) (sampleRate * (double) slowSeconds));
        }

        static constexpr int loopPoints = 1153;                       // -120 to +24 dB in 0.125 dB steps
        static constexpr float loopLowDb = -120.0f, loopStepDb = 0.125f;
        std::array<float, loopPoints> loopTap {}, loopReduction {};
        bool loopBuilt = false;

        bool limitOn = false;
        float limitB0 = 1.0f, limitB1 = 0.0f, limitA1 = 0.0f;
        std::array<float, maxChannels> limitState {};

        Params params;
        double sampleRate = 44100.0;
        float detectorCoef = 0.0f, attackCoef = 0.0f, quickCoef = 0.0f, slowCoef = 0.0f;
        int controlStep = 15, stepCounter = 0;
        float power = 0.0f, quick = 0.0f, slow = 0.0f, memoryDb = 0.0f, fastShare = fastShareQuiet, maxReduction = 0.0f;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> gain { 1.0f };
    };
}
