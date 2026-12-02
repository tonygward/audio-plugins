#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

// Songsmith Bus Compressor engine (BUS-01): a stereo-linked bus compressor in the style of the compressor on
// the SSL 4000 G series console. Which behaviours are published, which are Songsmith's own design choices, and the
// test that checks each, are written down in bus-compressor/docs/engine.md.
//
//   input -> one gain for every channel -> output -> Make-up Gain
//              ^                             |
//              +-- attack and release <- gain computer <- level detector (the louder of the output's channel peaks)
//
// audio-plugins#397: a feedback design, as published for the SSL G series bus compressor (the side chain listens after
// the gain cell). It was feed-forward before. A feedback loop's gain computer works on the output level with a slope of
// (Ratio - 1), which gives the published ratio once settled; the loop is solved exactly for every sample, so there is no
// one-sample delay and no ringing at 10:1 with the fastest attack. The gain moves faster than the side chain's own Attack
// time above the threshold, more so at higher ratios, as in any feedback compressor. The knee is wider at lower ratios, so
// compression starts further below the threshold at 2:1 (Universal Audio: "as Ratio is decreased, the effective threshold
// is lowered"); the widths are Songsmith choices. The peak detector holds the input's peak for a few milliseconds, and the
// loop works on that peak times the gain: the output's own peak, without the detector lagging behind its own reduction.
//
// No latency, no look-ahead. process() does not allocate, lock or log; prepare() and reset() are for the message thread.
namespace SongsmithBus
{
    // The steps of the stepped controls. The values are the published ones for the hardware.
    inline constexpr std::array<float, 3> ratios { 2.0f, 4.0f, 10.0f };                                   // to 1
    inline constexpr std::array<float, 6> attackMilliseconds { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
    inline constexpr std::array<float, 5> releaseSeconds { 0.1f, 0.3f, 0.6f, 1.2f, 0.0f };               // the last step is Auto
    inline constexpr int autoReleaseIndex = 4;

    struct Params
    {
        float thresholdDial = 4.0f;   // -15 to +15, as printed around the Threshold knob (audio-plugins#397; it stopped at +10)
        int   ratioIndex    = 0;      // into ratios
        int   attackIndex   = 4;      // into attackMilliseconds
        int   releaseIndex  = 4;      // into releaseSeconds (the last is Auto)
        float makeupDb      = 0.0f;   // 0 to 15
        bool  autoCircuit   = false;  // audio-plugins#410: Auto release as the console's two-stage network (see autoNetworkRate). Off for sessions saved before
    };

    inline constexpr float minThresholdDial = -15.0f, maxThresholdDial = 15.0f;
    inline constexpr float minMakeupDb = 0.0f, maxMakeupDb = 15.0f;

    // --- Songsmith design choices --------------------------------------------------------------------------------
    // 0 on the Threshold dial sits at the suite's reference level of -18 dBFS (so +4 is -14 dBFS, and the dial's
    // -15 to +15 span is -33 to -3 dBFS). The hardware's own scale is in volts at its analogue input.
    inline constexpr float dialZeroDbfs = -18.0f;
    inline constexpr float referenceLevelDb = -12.0f;   // the peak level the factory starting points are level-matched at
    inline constexpr std::array<float, 3> kneesDb { 8.0f, 4.0f, 2.0f };   // the soft knee's width at 2:1, 4:1 and 10:1, at the side chain
    inline constexpr float detectorReleaseSeconds = 0.010f;   // how quickly the peak detector lets go (it never lags on the way up)
    inline constexpr float autoFastSeconds = 0.1f, autoSlowSeconds = 1.2f;   // Auto release: the quickest and the slowest let-go
    inline constexpr float autoDepthSeconds = 1.5f;     // how slowly Auto notices that the compressor has been working hard for a while
    inline constexpr float autoFullDb = 6.0f;           // a held reduction this deep makes Auto release as slow as it gets

    // --- Auto release from the console's time constants card (audio-plugins#410) -------------------------------------------
    // SSL drawing 82E27 ("Compressor Time Constants"), as redrawn by Gyraf: the Auto position puts a second timing network on the
    // control voltage's node T: C1 (0.47 uF) in parallel with R7 (91 kOhm), in series with C2 (6.8 uF) in parallel with R8
    // (750 kOhm), to ground; R13 (3.3 MOhm) also loads the node. (91 kOhm goes with the SMALL capacitor and 750 kOhm with the
    // LARGE one: the pairing quoted on Gyraf's page, "91k+6u8 and 750k+u47", is the other way round to the drawing.) The gain
    // cell is decibel-linear (the THAT 2180's 6.1 mV per dB, the dbx 202's equivalent), so the node's voltage is the gain
    // reduction in dB and the network's behaviour is the same at any depth. With v1 the voltage across C1:
    //     v1' = ( C2 r' + r / R8 - v1 (1 / R8 + 1 / R7) ) / (C1 + C2)         while the node follows r, the reduction
    //     r'  = -( r (1 / C1 + 1 / C2) / R13 + v1 / (R7 C1) + (r - v1) / (R8 C2) )   when it is left to release
    // so a short push charges mostly the small capacitor, which lets go in about 40 ms, and a long push charges the large one,
    // whose charge lasts seconds: a programme-dependent release from the passive parts alone. Values read from the scan, not
    // yet checked by a person: docs/hardware-reference/circuits/ssl-g-bus/README.md.
    inline constexpr double autoC1 = 0.47e-6, autoR7 = 91000.0, autoC2 = 6.8e-6, autoR8 = 750000.0, autoR13 = 3.3e6;

    // The rate (per second) at which a reduction of r dB lets go when v1 of it is held on the small capacitor.
    inline double autoNetworkRate (double r, double v1) noexcept
    {
        const double share = r > 1.0e-3 ? juce::jlimit (-0.1, 1.0, v1 / r) : 1.0;   // the part of the node's voltage on C1
        const double rate = (1.0 / autoC1 + 1.0 / autoC2) / autoR13 + share / (autoR7 * autoC1) + (1.0 - share) / (autoR8 * autoC2);
        return juce::jmax (0.05, rate);
    }

    inline float clampDial (float dial) noexcept { return juce::jlimit (minThresholdDial, maxThresholdDial, dial); }
    inline float thresholdDbfs (float dial) noexcept { return dialZeroDbfs + clampDial (dial); }

    // The side chain's gain computer: the reduction (dB, zero or positive) it asks for at an OUTPUT level 'overOut' dB above
    // the threshold. Slope (Ratio - 1), with a quadratic soft knee of 'kneeDb' centred on the threshold.
    inline float sideChainDb (float overOut, float loopSlope, float kneeDb) noexcept
    {
        if (overOut <= -0.5f * kneeDb)
            return 0.0f;
        if (overOut >= 0.5f * kneeDb)
            return loopSlope * overOut;
        const float x = overOut + 0.5f * kneeDb;
        return loopSlope * x * x / (2.0f * kneeDb);
    }

    inline float loopSlopeFor (int ratioIndex) noexcept
    {
        return ratios[(size_t) juce::jlimit (0, (int) ratios.size() - 1, ratioIndex)] - 1.0f;
    }

    inline float kneeFor (int ratioIndex) noexcept
    {
        return kneesDb[(size_t) juce::jlimit (0, (int) kneesDb.size() - 1, ratioIndex)];
    }

    // One step of the loop, solved exactly: the new reduction r' with r' = keep + c * sideChainDb (overIn - r', slope), where
    // overIn is the input's level over the threshold, keep = (1 - c) * r and c the attack or release coefficient. The right
    // side falls as r' rises, so there is exactly one answer; each piece of the knee has a closed form.
    inline float solveLoop (float overIn, float keep, float c, float slope, float kneeDb) noexcept
    {
        if (slope <= 0.0f || c <= 0.0f)
            return keep;
        const float half = 0.5f * kneeDb;
        // Above the knee: r' = keep + c k (overIn - r') -> r' = (keep + c k overIn) / (1 + c k).
        const float above = (keep + c * slope * overIn) / (1.0f + c * slope);
        if (overIn - above >= half)
            return above;
        // Below the knee: r' = keep.
        if (overIn - keep <= -half)
            return keep;
        // In the knee: with u = overIn + half - r' (0 to kneeDb), a u^2 + u - (overIn + half - keep) = 0, a = c k / (2 knee).
        const float a = c * slope / (2.0f * kneeDb), b = overIn + half - keep;
        const float u = b <= 0.0f ? 0.0f : 2.0f * b / (1.0f + std::sqrt (1.0f + 4.0f * a * b));
        return juce::jmax (0.0f, overIn + half - juce::jlimit (0.0f, kneeDb, u));
    }

    // The steady gain reduction in dB (zero or positive) for a steady peak level at the INPUT, once the loop has settled.
    // Above the knee it is (1 - 1/Ratio) of the overshoot, as in any compressor with that ratio.
    inline float staticReductionDb (float levelDb, float thresholdDial, int ratioIndex) noexcept
    {
        return solveLoop (levelDb - thresholdDbfs (thresholdDial), 0.0f, 1.0f, loopSlopeFor (ratioIndex), kneeFor (ratioIndex));
    }

    class Engine
    {
    public:
        static constexpr int maxChannels = 2;

        void prepare (double newSampleRate)
        {
            sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
            detectorCoef = coefficient (detectorReleaseSeconds);
            controlStep = juce::jmax (1, juce::roundToInt (sampleRate / 3000.0));   // the slow quantities update about 3000 times a second
            makeup.reset (sampleRate, 0.02);
            updateTimes();
            reset();
        }

        void reset()
        {
            peak = 0.0f;
            reduction = depthDb = 0.0f;
            autoV1 = 0.0f;
            lastControlReduction = 0.0f;
            stepCounter = 0;
            maxReduction = 0.0f;
            makeup.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.makeupDb));
        }

        void setParams (const Params& p) noexcept
        {
            params.thresholdDial = clampDial (p.thresholdDial);
            params.ratioIndex = juce::jlimit (0, (int) ratios.size() - 1, p.ratioIndex);
            params.attackIndex = juce::jlimit (0, (int) attackMilliseconds.size() - 1, p.attackIndex);
            params.releaseIndex = juce::jlimit (0, (int) releaseSeconds.size() - 1, p.releaseIndex);
            params.makeupDb = juce::jlimit (minMakeupDb, maxMakeupDb, p.makeupDb);
            params.autoCircuit = p.autoCircuit;
            makeup.setTargetValue (juce::Decibels::decibelsToGain (params.makeupDb));
            updateTimes();
        }

        const Params& getParams() const noexcept { return params; }

        void process (float* const* channels, int numChannels, int numSamples) noexcept
        {
            numChannels = juce::jlimit (0, maxChannels, numChannels);
            for (int i = 0; i < numSamples; ++i)
            {
                float loudest = 0.0f;
                for (int c = 0; c < numChannels; ++c)
                {
                    const float x = channels[c][i];
                    if (std::isfinite (x))
                        loudest = juce::jmax (loudest, std::abs (x));
                }

                if (stepCounter == 0)
                    updateControl();
                if (++stepCounter >= controlStep)
                    stepCounter = 0;

                // The peak detector rises at once and lets go over a few milliseconds (on the input's peak).
                if (loudest > peak)
                    peak = loudest;
                else
                    peak += (loudest - peak) * detectorCoef;
                if (peak < 1.0e-12f)
                    peak = 0.0f;

                // audio-plugins#397: the side chain hears the output (that peak after this sample's own gain), so the reduction
                // depends on itself; solveLoop finds it exactly. Attack while the side chain asks for more, release otherwise.
                const float slope = loopSlopeFor (params.ratioIndex), knee = kneeFor (params.ratioIndex);
                const float overIn = (peak > 1.0e-9f ? 20.0f * std::log10 (peak) : -180.0f) - thresholdDbfs (params.thresholdDial);
                float next = solveLoop (overIn, (1.0f - attackCoef) * reduction, attackCoef, slope, knee);
                if (sideChainDb (overIn - next, slope, knee) <= reduction)
                    next = solveLoop (overIn, (1.0f - releaseCoef) * reduction, releaseCoef, slope, knee);
                reduction = next < 1.0e-9f ? 0.0f : next;

                maxReduction = juce::jmax (maxReduction, reduction);
                const float linear = reduction > 0.0f ? std::exp (-reduction * 0.115129255f) : 1.0f;
                const float g = makeup.getNextValue() * linear;
                for (int c = 0; c < numChannels; ++c)
                    channels[c][i] *= g;
            }
        }

        // The current gain reduction in dB (positive), for the meter and the tests.
        float getGainReductionDb() const noexcept { return reduction; }

        // The deepest reduction since the last read, in dB (positive).
        float readMaxReductionDb() noexcept
        {
            const float r = maxReduction;
            maxReduction = reduction;
            return r;
        }

        // The release time constant in seconds now in use (for Auto it moves with how hard the compressor has been working).
        float getReleaseSeconds() const noexcept
        {
            if (params.releaseIndex != autoReleaseIndex)
                return releaseSeconds[(size_t) params.releaseIndex];
            return params.autoCircuit ? (float) (1.0 / autoNetworkRate ((double) reduction, (double) autoV1)) : autoSecondsFor (depthDb);
        }

        float getAutoDepthDb() const noexcept { return depthDb; }

    private:
        float coefficient (float seconds) const noexcept
        {
            return 1.0f - std::exp (-1.0f / (float) (sampleRate * (double) seconds));
        }

        static float autoSecondsFor (float depth) noexcept
        {
            const float held = juce::jlimit (0.0f, 1.0f, depth / autoFullDb);
            return autoFastSeconds + (autoSlowSeconds - autoFastSeconds) * held;
        }

        void updateTimes() noexcept
        {
            attackCoef = coefficient (attackMilliseconds[(size_t) params.attackIndex] * 0.001f);
            if (params.releaseIndex != autoReleaseIndex)
                releaseCoef = coefficient (releaseSeconds[(size_t) params.releaseIndex]);
        }

        // Runs every few hundred microseconds: Auto release notices how hard the compressor has been working and
        // chooses how quickly to let go (a short hit lets go quickly, a long hard push lets go slowly).
        void updateControl() noexcept
        {
            const float stepSeconds = (float) controlStep / (float) sampleRate;
            depthDb += (reduction - depthDb) * (1.0f - std::exp (-stepSeconds / autoDepthSeconds));
            if (depthDb < 1.0e-6f)
                depthDb = 0.0f;
            if (params.releaseIndex == autoReleaseIndex && params.autoCircuit)
            {
                // audio-plugins#410: the node follows the reduction, and the voltage across the small capacitor follows the node.
                const double dt = (double) stepSeconds, r = (double) reduction, change = r - (double) lastControlReduction;
                autoV1 += (float) ((autoC2 * change + (r / autoR8 - (double) autoV1 * (1.0 / autoR8 + 1.0 / autoR7)) * dt) / (autoC1 + autoC2));
                if (std::abs (autoV1) < 1.0e-9f)
                    autoV1 = 0.0f;
                lastControlReduction = reduction;
                releaseCoef = 1.0f - (float) std::exp (-autoNetworkRate (r, (double) autoV1) / sampleRate);   // per sample, as coefficient() gives
            }
            else if (params.releaseIndex == autoReleaseIndex)
                releaseCoef = coefficient (autoSecondsFor (depthDb));
        }

        Params params;
        double sampleRate = 44100.0;
        float detectorCoef = 0.0f, attackCoef = 0.0f, releaseCoef = 0.0f;
        int controlStep = 15, stepCounter = 0;
        float peak = 0.0f, reduction = 0.0f, depthDb = 0.0f, maxReduction = 0.0f;
        float autoV1 = 0.0f, lastControlReduction = 0.0f;   // audio-plugins#410: the voltage on the small capacitor, and the reduction at the last step
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> makeup { 1.0f };
    };
}
