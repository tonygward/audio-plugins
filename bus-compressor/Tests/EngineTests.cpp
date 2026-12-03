// Songsmith Bus Compressor engine tests (BUS-01). Run through BusCompressorTests.exe (BusCompressorTests.cpp has main).
// Each test checks a behaviour written down in bus-compressor/docs/engine.md.
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <random>
#include <vector>
#include "BusEngine.h"
#include "BusPresets.h"

using namespace SongsmithBus;

namespace
{
    float amp (float db) { return std::pow (10.0f, db / 20.0f); }

    // A constant-envelope test signal: samples alternate +a, -a, so the detector sees a true level step at any sample rate.
    void runConstant (Engine& e, float levelDb, double seconds, double fs, std::vector<float>* grOut = nullptr)
    {
        const float a = amp (levelDb);
        const int samples = (int) (seconds * fs);
        for (int i = 0; i < samples; ++i)
        {
            float x = (i & 1) ? -a : a;
            float* ch[] = { &x };
            e.process (ch, 1, 1);
            if (grOut != nullptr)
                grOut->push_back (e.getGainReductionDb());
        }
    }

    // Time in ms for the gain reduction to move `fraction` of the way from its first to its last value, interpolated.
    float timeToFraction (const std::vector<float>& gr, double fs, float fraction)
    {
        const float start = gr.front(), end = gr.back();
        const float target = start + (end - start) * fraction;
        const bool rising = end > start;
        for (size_t i = 1; i < gr.size(); ++i)
        {
            if (rising ? gr[i] >= target : gr[i] <= target)
            {
                const float f = (target - gr[i - 1]) / (gr[i] - gr[i - 1]);
                return (float) (((double) i - 1.0 + (double) f) * 1000.0 / fs);
            }
        }
        return -1.0f;
    }

    Params base (float dial = 0.0f, int ratio = 1, int attack = 3, int release = 1, float makeup = 0.0f)
    {
        Params p;
        p.thresholdDial = dial;
        p.ratioIndex = ratio;
        p.attackIndex = attack;
        p.releaseIndex = release;
        p.makeupDb = makeup;
        return p;
    }

    // Starts a prepared engine with settled parameters.
    void start (Engine& e, double fs, const Params& p)
    {
        e.prepare (fs);
        e.setParams (p);
        e.reset();
        e.setParams (p);
    }

    // The time, in ms, for the reduction after a loud burst (then silence) to fall by `fraction` of where it started.
    float releaseMs (double fs, const Params& p, float burstSeconds, float levelDb, float fraction)
    {
        Engine e;
        start (e, fs, p);
        runConstant (e, levelDb, burstSeconds, fs);
        std::vector<float> gr { e.getGainReductionDb() };
        runConstant (e, -120.0f, 12.0, fs, &gr);
        const float target = gr.front() * (1.0f - fraction);
        for (size_t i = 1; i < gr.size(); ++i)
            if (gr[i] <= target)
                return (float) ((double) i * 1000.0 / fs);
        return -1.0f;
    }
}

class BusEngineTests final : public juce::UnitTest
{
public:
    BusEngineTests() : juce::UnitTest ("Bus Compressor engine", "BusCompressor") {}

    void runTest() override
    {
        constexpr double fs = 48000.0;

        beginTest ("The published steps: three ratios, six attack times, four release times and Auto");
        {
            expectEquals ((int) ratios.size(), 3);
            expectEquals (ratios[0], 2.0f);
            expectEquals (ratios[1], 4.0f);
            expectEquals (ratios[2], 10.0f);
            const float attacks[] = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
            for (size_t i = 0; i < 6; ++i)
                expectEquals (attackMilliseconds[i], attacks[i]);
            const float releases[] = { 0.1f, 0.3f, 0.6f, 1.2f };
            for (size_t i = 0; i < 4; ++i)
                expectEquals (releaseSeconds[i], releases[i]);
            expectEquals (autoReleaseIndex, 4, "Auto is the fifth release step");
            expectEquals (minThresholdDial, -15.0f);
            expectEquals (maxThresholdDial, 15.0f, "audio-plugins#397: -15 to +15, as published");
            expectEquals (maxMakeupDb, 15.0f);
        }

        beginTest ("The static curve: the dial sets the threshold, the ratio sets the slope, and the knee is smooth");
        {
            expectWithinAbsoluteError (thresholdDbfs (0.0f), -18.0f, 1.0e-5f, "0 on the dial is the suite's reference level");
            expectWithinAbsoluteError (thresholdDbfs (10.0f), -8.0f, 1.0e-5f);
            expectWithinAbsoluteError (thresholdDbfs (-15.0f), -33.0f, 1.0e-5f);
            expectWithinAbsoluteError (thresholdDbfs (15.0f), -3.0f, 1.0e-5f, "audio-plugins#397: the dial goes to +15, as published");
            expectWithinAbsoluteError (thresholdDbfs (99.0f), -3.0f, 1.0e-5f, "above the dial is clamped");
            expectWithinAbsoluteError (thresholdDbfs (-99.0f), -33.0f, 1.0e-5f, "below the dial is clamped");

            expectEquals (staticReductionDb (-60.0f, 0.0f, 1), 0.0f, "well below the threshold nothing is reduced");
            for (int r = 0; r < 3; ++r)
                expectWithinAbsoluteError (staticReductionDb (-8.0f, 0.0f, r), 10.0f * (1.0f - 1.0f / ratios[(size_t) r]), 1.0e-4f,
                                           "above the knee the slope is " + juce::String (ratios[(size_t) r]) + " to 1");
            expect (staticReductionDb (-8.0f, 0.0f, 2) > staticReductionDb (-8.0f, 0.0f, 1)
                    && staticReductionDb (-8.0f, 0.0f, 1) > staticReductionDb (-8.0f, 0.0f, 0), "a higher ratio reduces more");
            {
                // audio-plugins#397: a feedback loop. At the threshold the knee gives a little; and the knee reaches further over the
                // threshold at a higher ratio, so at a lower ratio compression is under way sooner (UA: "as Ratio is decreased, the
                // effective threshold is lowered").
                const float atThreshold = staticReductionDb (-18.0f, 0.0f, 1);
                expect (atThreshold > 0.05f && atThreshold < 1.0f, "at the threshold the knee gives a little, under 1 dB: " + juce::String (atThreshold));
                auto fractionOfFull = [] (float levelDb, int r) { return staticReductionDb (levelDb, 0.0f, r) / ((levelDb + 18.0f) * (1.0f - 1.0f / ratios[(size_t) r])); };
                juce::ignoreUnused (fractionOfFull);
                auto onset = [] (int r) { float level = -40.0f; while (staticReductionDb (level, 0.0f, r) < 0.25f) level += 0.05f; return level; };
                expect (onset (0) < onset (1) && onset (1) < onset (2),
                        "compression starts lower at a lower ratio: 2:1 at " + juce::String (onset (0)) + ", 4:1 at " + juce::String (onset (1)) + ", 10:1 at " + juce::String (onset (2)) + " dBFS");
                for (int r = 0; r < 3; ++r)
                {
                    // The settled reduction R satisfies the loop: R = sideChain (level - R), so the output sits where the side chain asks.
                    const float level = -10.0f, settled = staticReductionDb (level, 0.0f, r);
                    expectWithinAbsoluteError (sideChainDb (level - settled - thresholdDbfs (0.0f), loopSlopeFor (r), kneeFor (r)), settled, 1.0e-3f, "the loop settles where the side chain asks");
                }
            }

            // Continuous at both ends of the knee, and never falls as the level rises.
            for (int r = 0; r < 3; ++r)
            {
                const float lo = -18.0f - 0.5f * kneeFor (r), hi = -18.0f + 0.5f * kneeFor (r);
                expectWithinAbsoluteError (staticReductionDb (lo - 1.0e-3f, 0.0f, r), staticReductionDb (lo + 1.0e-3f, 0.0f, r), 1.0e-3f, "no step at the foot of the knee");
                expectWithinAbsoluteError (staticReductionDb (hi - 1.0e-3f, 0.0f, r), staticReductionDb (hi + 1.0e-3f, 0.0f, r), 1.0e-2f, "no step at the top of the knee");
                float previous = -1.0f;
                for (float level = -60.0f; level <= 0.0f; level += 0.25f)
                {
                    const float reduction = staticReductionDb (level, 0.0f, r);
                    expect (reduction >= previous - 1.0e-6f, "never falls as the level rises");
                    previous = reduction;
                }
            }
            expectEquals (staticReductionDb (-8.0f, 0.0f, 99), staticReductionDb (-8.0f, 0.0f, 2), "a step number past the end is clamped");
        }

        beginTest ("A steady signal settles on the static curve, at every ratio, and Threshold moves it");
        for (int ratio = 0; ratio < 3; ++ratio)
            for (float dial : { -10.0f, 0.0f, 6.0f })
            {
                Engine e;
                start (e, fs, base (dial, ratio, 3, 1));
                runConstant (e, -8.0f, 3.0, fs);
                expectWithinAbsoluteError (e.getGainReductionDb(), staticReductionDb (-8.0f, dial, ratio), 0.02f,
                                           "ratio " + juce::String (ratio) + ", dial " + juce::String (dial));
            }

        beginTest ("Attack (audio-plugins#397, feedback): the side chain uses the published time; the loop pulls the gain down faster, more so at higher ratios, the same at any sample rate");
        for (int ratio = 0; ratio < 3; ++ratio)
        {
            float previous = 0.0f;
            for (int attack = 0; attack < 6; ++attack)
            {
                float first = -1.0f;
                for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
                {
                    if (attack < 2 && rate < 96000.0)
                        continue;   // 0.1 and 0.3 ms are a few samples at 44.1 and 48 kHz
                    Engine e;
                    start (e, rate, base (0.0f, ratio, attack, 3));
                    runConstant (e, -60.0f, 0.2, rate);
                    std::vector<float> gr { e.getGainReductionDb() };
                    runConstant (e, -8.0f, 0.4, rate, &gr);
                    const float setting = attackMilliseconds[(size_t) attack];
                    const float t = timeToFraction (gr, rate, 0.632f);
                    const auto context = juce::String (setting) + " ms at " + juce::String (ratios[(size_t) ratio]) + ":1, " + juce::String (rate) + " Hz: 63 % in " + juce::String (t) + " ms";
                    expect (t > 0.0f && t <= setting * 1.05f + 0.02f, "never slower than the side chain's own time: " + context);
                    expect (t >= setting / (ratios[(size_t) ratio] * 1.6f), "and not faster than the loop allows: " + context);
                    if (first < 0.0f)
                    {
                        first = t;
                        logMessage ("MEASURED " + context);
                    }
                    else
                        expect (std::abs (t - first) <= 0.1f * first + 0.03f, "the same at every sample rate: " + context);
                }
                expect (first > previous, "a longer Attack setting is slower");
                previous = first;
            }
        }
        {
            auto attackAt = [&] (int ratio)
            {
                Engine e;
                start (e, 96000.0, base (0.0f, ratio, 4, 3));
                std::vector<float> gr { 0.0f };
                runConstant (e, -8.0f, 0.4, 96000.0, &gr);
                return timeToFraction (gr, 96000.0, 0.632f);
            };
            expect (attackAt (2) < attackAt (1) && attackAt (1) < attackAt (0), "the loop is faster at a higher ratio, as in a feedback compressor");
        }

        beginTest ("Release: the reduction lets go over about the release time, for each fixed release");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (int release = 0; release < 4; ++release)
            {
                const float expected = releaseSeconds[(size_t) release] * 1000.0f;
                const float t = releaseMs (rate, base (0.0f, 1, 3, release), 3.0f, -8.0f, 0.632f);
                expect (t > expected * 0.9f && t < expected * 1.3f,
                        juce::String (expected) + " ms release at " + juce::String (rate) + " Hz fell by 63 % in " + juce::String (t) + " ms");
            }

        beginTest ("Auto release: quick after a short hit, slow after a long hard push, and always between the two limits");
        {
            const auto autoSettings = base (0.0f, 1, 3, autoReleaseIndex);
            const float shortHit = releaseMs (fs, autoSettings, 0.05f, -8.0f, 0.632f);
            const float longPush = releaseMs (fs, autoSettings, 6.0f, -8.0f, 0.632f);
            expect (shortHit > 0.0f && shortHit < 250.0f, "a short hit lets go in " + juce::String (shortHit) + " ms");
            expect (longPush > 600.0f && longPush < 1500.0f, "a long push lets go in " + juce::String (longPush) + " ms");
            expect (longPush > 3.0f * shortHit, "the long push is much slower");

            Engine e;
            start (e, fs, autoSettings);
            expectWithinAbsoluteError (e.getReleaseSeconds(), autoFastSeconds, 1.0e-6f, "at rest Auto is as quick as it gets");
            runConstant (e, -8.0f, 12.0, fs);
            expectWithinAbsoluteError (e.getReleaseSeconds(), autoSlowSeconds, 0.02f, "after a long hard push Auto is as slow as it gets");
            Engine f;
            start (f, fs, base (0.0f, 1, 3, 2));
            expectEquals (f.getReleaseSeconds(), 0.6f, "a fixed release reports its own time");
        }

        beginTest ("Stereo linking: one gain for both channels, driven by the louder one, so the image does not move");
        {
            Engine e;
            start (e, fs, base (0.0f, 1, 3, 1));
            const float left = amp (-8.0f), right = amp (-40.0f);
            float l = 0.0f, r = 0.0f;
            for (int i = 0; i < (int) (fs * 2.0); ++i)
            {
                l = (i & 1) ? -left : left;
                r = (i & 1) ? -right : right;
                float* ch[] = { &l, &r };
                e.process (ch, 2, 1);
            }
            expectWithinAbsoluteError (std::abs (r) / std::abs (l), right / left, 1.0e-6f, "the left and right levels keep their balance");
            expectWithinAbsoluteError (20.0f * std::log10 (std::abs (l) / left), -e.getGainReductionDb(), 1.0e-3f, "both channels are turned down by the same amount");
            expect (e.getGainReductionDb() > 4.0f, "and it is the loud channel that sets it");

            // A quiet right channel on its own is not reduced at all.
            Engine q;
            start (q, fs, base (0.0f, 1, 3, 1));
            runConstant (q, -40.0f, 1.0, fs);
            expectEquals (q.getGainReductionDb(), 0.0f);
        }

        beginTest ("Make-up Gain adds exactly its amount, below the threshold nothing else changes, and parameters are clamped");
        {
            Engine e;
            start (e, fs, base (10.0f, 1, 3, 1, 0.0f));
            const float a = amp (-50.0f);
            bool identical = true;
            for (int i = 0; i < 4800; ++i)
            {
                float x = (i & 1) ? -a : a, y = x;
                float* ch[] = { &y };
                e.process (ch, 1, 1);
                identical = identical && y == x;
            }
            expect (identical, "below the threshold with no Make-up Gain the sound is untouched, bit for bit");

            Engine g;
            start (g, fs, base (10.0f, 1, 3, 1, 6.0f));
            float last = 0.0f;
            for (int i = 0; i < 4800; ++i)
            {
                float x = (i & 1) ? -a : a;
                float* ch[] = { &x };
                g.process (ch, 1, 1);
                last = std::abs (x);
            }
            expectWithinAbsoluteError (20.0f * std::log10 (last / a), 6.0f, 0.01f, "6 dB of Make-up Gain");

            Engine c;
            c.prepare (fs);
            c.setParams (base (99.0f, 99, 99, 99, 99.0f));
            expectEquals (c.getParams().thresholdDial, maxThresholdDial);
            expectEquals (c.getParams().ratioIndex, 2);
            expectEquals (c.getParams().attackIndex, 5);
            expectEquals (c.getParams().releaseIndex, 4);
            expectEquals (c.getParams().makeupDb, maxMakeupDb);
            c.setParams (base (-99.0f, -3, -3, -3, -99.0f));
            expectEquals (c.getParams().thresholdDial, minThresholdDial);
            expectEquals (c.getParams().ratioIndex, 0);
            expectEquals (c.getParams().attackIndex, 0);
            expectEquals (c.getParams().releaseIndex, 0);
            expectEquals (c.getParams().makeupDb, minMakeupDb);
        }

        beginTest ("Changing Make-up Gain while sound plays moves smoothly, without a click");
        {
            Engine e;
            start (e, fs, base (10.0f, 1, 3, 1, 0.0f));
            const float a = amp (-30.0f);
            float previous = a, worst = 0.0f;
            for (int i = 0; i < 9600; ++i)
            {
                if (i == 2000)
                    e.setParams (base (10.0f, 1, 3, 1, 15.0f));
                float x = a;
                float* ch[] = { &x };
                e.process (ch, 1, 1);
                worst = std::max (worst, std::abs (x / previous - 1.0f));
                previous = x;
            }
            expect (worst < 0.01f, "the biggest step in gain is " + juce::String (worst * 100.0f) + " %");
            expectWithinAbsoluteError (20.0f * std::log10 (previous / a), 15.0f, 0.01f, "and it arrives");
        }

        beginTest ("The result does not depend on the host's block size");
        {
            std::mt19937 rng (7);
            std::uniform_real_distribution<float> dist (-0.7f, 0.7f);
            std::vector<float> signal ((size_t) fs);
            for (auto& s : signal)
                s = dist (rng);

            std::vector<float> reference;
            for (int block : { 1, 7, 64, 480, 4096 })
            {
                Engine e;
                start (e, fs, base (-5.0f, 1, 3, autoReleaseIndex, 2.0f));
                std::vector<float> out = signal;
                for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
                {
                    float* ch[] = { out.data() + pos };
                    e.process (ch, 1, (int) std::min ((size_t) block, out.size() - pos));
                }
                if (reference.empty())
                    reference = out;
                else
                    expect (out == reference, "identical at a block size of " + juce::String (block));
            }
        }

        beginTest ("Silence, damaged input and every setting stay finite, and nothing lingers in silence");
        {
            std::mt19937 rng (11);
            std::uniform_real_distribution<float> dist (-1.5f, 1.5f);
            bool finite = true;
            for (int ratio = 0; ratio < 3; ++ratio)
                for (int attack = 0; attack < 6; ++attack)
                    for (int release = 0; release < 5; ++release)
                    {
                        Engine e;
                        start (e, fs, base (-15.0f, ratio, attack, release, 15.0f));
                        for (int i = 0; i < 6000; ++i)
                        {
                            float x = dist (rng);
                            if (i % 997 == 0) x = std::numeric_limits<float>::quiet_NaN();
                            if (i % 1999 == 0) x = std::numeric_limits<float>::infinity();
                            float y = x;
                            float* ch[] = { &y };
                            e.process (ch, 1, 1);
                            finite = finite && (std::isfinite (y) || ! std::isfinite (x)) && std::isfinite (e.getGainReductionDb());
                        }
                        float quiet = 0.0f;
                        for (int i = 0; i < 6000; ++i)
                        {
                            float x = 0.0f;
                            float* ch[] = { &x };
                            e.process (ch, 1, 1);
                            quiet = std::max (quiet, std::abs (x));
                        }
                        finite = finite && quiet == 0.0f;
                    }
            expect (finite, "every combination stays finite and goes silent");

            Engine e;
            start (e, fs, base (0.0f, 1, 3, 0));
            runConstant (e, -8.0f, 0.5, fs);
            runConstant (e, -150.0f, 4.0, fs);
            expectEquals (e.getGainReductionDb(), 0.0f, "the reduction lets go completely");
            expect (e.getAutoDepthDb() < 0.3f, "and Auto's memory of the push has faded: " + juce::String (e.getAutoDepthDb()) + " dB");
        }

        beginTest ("The meter reading is the deepest reduction since the last read");
        {
            Engine e;
            start (e, fs, base (0.0f, 1, 3, 1));
            runConstant (e, -8.0f, 0.5, fs);
            const float deepest = e.readMaxReductionDb();
            expect (deepest > 4.0f, "reads the deepest reduction: " + juce::String (deepest));
            runConstant (e, -8.0f, 0.01, fs);
            expectWithinAbsoluteError (e.readMaxReductionDb(), e.getGainReductionDb(), 0.05f, "then reads what is happening now");
        }

        beginTest ("Every factory starting point is level-matched at a peak level of -12 dBFS");
        for (const auto& preset : BusComp::Presets::factory())
        {
            const auto p = base (preset.threshold, preset.ratio, preset.attack, preset.release, preset.makeupDb);
            Engine e;
            start (e, fs, p);
            const float a = amp (referenceLevelDb);
            float last = 0.0f;
            for (int i = 0; i < (int) (fs * 8.0); ++i)
            {
                float x = (i & 1) ? -a : a;
                float* ch[] = { &x };
                e.process (ch, 1, 1);
                last = std::abs (x);
            }
            const float changeDb = 20.0f * std::log10 (last / a);
            expect (std::abs (changeDb) < 1.0f, juce::String (preset.name) + " changes the level by " + juce::String (changeDb) + " dB");
            expect (std::abs (preset.makeupDb - staticReductionDb (referenceLevelDb, preset.threshold, preset.ratio)) < 1.0f,
                    juce::String (preset.name) + ": Make-up Gain matches the reduction it adds at the reference level");
            expect (staticReductionDb (referenceLevelDb, preset.threshold, preset.ratio) > 0.5f, juce::String (preset.name) + " does something at the reference level");
            expect (staticReductionDb (referenceLevelDb, preset.threshold, preset.ratio) < 8.0f, juce::String (preset.name) + " is not extreme");
        }

        beginTest ("audio-plugins#439: the drum and vocal starting points use the tutorials' timings; Mix Bus Glue and every name and place are unchanged");
        {
            const auto& list = BusComp::Presets::factory();
            const char* names[] = { "Mix Bus Glue", "Finished Mix Gentle Glue", "Drum Bus Punch", "Drum Bus Heavy Control", "Vocal Group Glue" };
            expectEquals ((int) list.size(), 5);
            for (int i = 0; i < 5; ++i)
                expectEquals (juce::String (list[(size_t) i].name), juce::String (names[i]), "index " + juce::String (i) + " unchanged");
            expect (list[0].ratio == 0 && list[0].attack == 5 && list[0].release == 0, "Mix Bus Glue is untouched: 2:1, 30 ms, 0.1 s");
            expect (list[2].ratio == 1 && list[2].attack == 5, "Drum Bus Punch keeps 4:1 and 30 ms");
            expectEquals (list[2].release, 0, "Drum Bus Punch releases in 0.1 s (was 0.3 s)");
            expect (list[3].ratio == 2 && list[3].release == 0, "Drum Bus Heavy Control keeps its 10:1 ratio and 0.1 s release");
            expectEquals (list[3].attack, 5, "Drum Bus Heavy Control attacks in 30 ms (was 10 ms)");
            expect (! juce::String (list[3].hint).containsIgnoreCase ("fast"), "and its tooltip no longer implies a fast attack");
            expectEquals (list[4].attack, 5, "Vocal Group Glue attacks in 30 ms (was 3 ms)");
            expectEquals (list[4].ratio, 0, "at the lowest ratio, 2:1");
        }
    }
};

static BusEngineTests busEngineTests;

// audio-plugins#410: Auto release as the console's two-stage network. Written in bus-compressor/docs/engine.md "Auto release (BUS-02)".
class BusAutoNetworkTests final : public juce::UnitTest
{
public:
    BusAutoNetworkTests() : juce::UnitTest ("Bus Compressor: Auto release as the console's network (audio-plugins#410)", "BusCompressor") {}

    static Params autoParams (bool circuit, int attack = 2, int ratio = 1)
    {
        auto p = base (0.0f, ratio, attack, autoReleaseIndex);
        p.autoCircuit = circuit;
        return p;
    }

    // Seconds for the reduction to fall by 'gone' (0 to 1) of where it was, after a hold at 'levelDb'.
    static float releaseSeconds (double fs, const Params& p, double holdSeconds, float levelDb, float gone)
    {
        Engine e;
        start (e, fs, p);
        runConstant (e, levelDb, holdSeconds, fs);
        std::vector<float> gr { e.getGainReductionDb() };
        runConstant (e, -120.0f, 40.0, fs, &gr);
        const float target = gr.front() * (1.0f - gone);
        for (size_t i = 1; i < gr.size(); ++i)
            if (gr[i] <= target)
                return (float) ((double) i / fs);
        return -1.0f;
    }

    void runTest() override
    {
        constexpr double fs = 48000.0;

        beginTest ("The network's own two time constants: about 42 ms for the small capacitor's charge and about 4.2 s for the large one's");
        {
            expectWithinAbsoluteError (1.0 / autoNetworkRate (1.0, 1.0), 0.0416, 0.0015, "all the charge on the small capacitor");
            expectWithinAbsoluteError (1.0 / autoNetworkRate (1.0, -0.0278), 4.1765, 0.15, "the slowest mode, with the large capacitor holding it");
            expect (autoNetworkRate (1.0, 0.108) < autoNetworkRate (1.0, 1.0), "less on the small capacitor, slower to let go");
            logMessage ("MEASURED network rates: short push " + juce::String (1.0 / autoNetworkRate (1.0, 1.0), 4) + " s, steady push (v1 share 0.108) "
                        + juce::String (1.0 / autoNetworkRate (1.0, 0.108), 3) + " s, slow mode " + juce::String (1.0 / autoNetworkRate (1.0, -0.0278), 3) + " s");
        }

        beginTest ("Auto lets go quickly after a short push and slowly after a long one, from the passive parts alone");
        {
            const float shortHalf = releaseSeconds (fs, autoParams (true), 0.1, -8.0f, 0.5f);
            const float longHalf = releaseSeconds (fs, autoParams (true), 10.0, -8.0f, 0.5f);
            logMessage ("MEASURED Auto half release: after 0.1 s " + juce::String (shortHalf, 3) + " s, after 10 s " + juce::String (longHalf, 3) + " s");
            expect (shortHalf > 0.0f && shortHalf < 0.06f, "a short push: half gone in " + juce::String (shortHalf) + " s");
            expect (longHalf > 1.5f && longHalf < 3.5f, "a long push: half gone in " + juce::String (longHalf) + " s");
            expect (longHalf > 30.0f * shortHalf, "so the long push is much slower");
            Engine e;
            start (e, fs, autoParams (true));
            expect (e.getReleaseSeconds() < 0.05f, "at rest the time constant in use is the quick one");
            runConstant (e, -8.0f, 10.0, fs);
            runConstant (e, -120.0f, 0.2, fs);
            expect (e.getReleaseSeconds() > 0.2f, "after a long push the time constant has grown: " + juce::String (e.getReleaseSeconds()) + " s");
        }

        beginTest ("The network is the same at any depth of reduction");
        {
            const float deep = releaseSeconds (fs, autoParams (true), 2.0, -4.0f, 0.5f);
            const float light = releaseSeconds (fs, autoParams (true), 2.0, -10.0f, 0.5f);
            expect (std::abs (deep - light) < 0.06f * deep, "half release after 2 s at two depths: " + juce::String (deep, 3) + " and " + juce::String (light, 3) + " s");
        }

        beginTest ("It holds at every sample rate");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            const float half = releaseSeconds (rate, autoParams (true), 2.0, -8.0f, 0.5f);
            expect (half > 2.0f && half < 2.4f, "half release after 2 s at " + juce::String (rate) + " Hz: " + juce::String (half, 3) + " s");
        }

        beginTest ("The four fixed releases are the same with the setting on or off, bit for bit");
        {
            std::mt19937 rng (7);
            std::uniform_real_distribution<float> dist (-0.6f, 0.6f);
            std::vector<float> in (48000);
            for (auto& s : in) s = dist (rng);
            for (int release = 0; release < autoReleaseIndex; ++release)
            {
                auto render = [&] (bool circuit)
                {
                    Engine e;
                    auto p = base (-6.0f, 1, 3, release);
                    p.autoCircuit = circuit;
                    start (e, fs, p);
                    auto out = in;
                    float* ch[] = { out.data() };
                    e.process (ch, 1, (int) out.size());
                    return out;
                };
                expect (render (true) == render (false), "release step " + juce::String (release));
            }
        }

        beginTest ("Block-size independence, one gain for both channels, silence, and damaged input, with the network");
        {
            std::mt19937 rng (13);
            std::uniform_real_distribution<float> dist (-0.7f, 0.7f);
            std::vector<float> in (48000 * 3);
            for (auto& s : in) s = dist (rng);
            Engine whole;
            start (whole, fs, autoParams (true, 3, 0));
            auto reference = in;
            float* wholeCh[] = { reference.data() };
            whole.process (wholeCh, 1, (int) reference.size());
            for (int block : { 1, 7, 64, 480, 1000 })
            {
                Engine e;
                start (e, fs, autoParams (true, 3, 0));
                auto out = in;
                for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
                {
                    float* ch[] = { out.data() + pos };
                    e.process (ch, 1, (int) std::min<size_t> ((size_t) block, out.size() - pos));
                }
                expect (out == reference, "bit-identical at a block size of " + juce::String (block));
            }

            Engine st;
            start (st, fs, autoParams (true));
            std::vector<float> left (9600), right (9600);
            for (size_t i = 0; i < left.size(); ++i) { left[i] = 0.8f * ((i & 1) ? -1.0f : 1.0f); right[i] = 0.1f * ((i & 1) ? -1.0f : 1.0f); }
            float* both[] = { left.data(), right.data() };
            st.process (both, 2, (int) left.size());
            expectWithinAbsoluteError (std::abs (left.back()) / 0.8f, std::abs (right.back()) / 0.1f, 1.0e-5f, "the same gain on both channels");

            Engine quiet;
            start (quiet, fs, autoParams (true));
            std::vector<float> silence (48000, 0.0f);
            float* sc[] = { silence.data() };
            quiet.process (sc, 1, (int) silence.size());
            expect (std::all_of (silence.begin(), silence.end(), [] (float s) { return s == 0.0f; }), "silence stays silent");
            expectEquals (quiet.getGainReductionDb(), 0.0f, "and takes off no gain");

            Engine bad;
            start (bad, fs, autoParams (true));
            std::vector<float> junk (4000, 0.3f);
            junk[10] = std::numeric_limits<float>::infinity();
            junk[20] = std::numeric_limits<float>::quiet_NaN();
            junk[30] = 1.0e6f;
            float* jc[] = { junk.data() };
            bad.process (jc, 1, (int) junk.size());
            std::vector<float> after (4000, 0.2f);
            float* ac[] = { after.data() };
            bad.process (ac, 1, (int) after.size());
            expect (std::isfinite (bad.getGainReductionDb()) && std::isfinite (after.back()), "it recovers from damaged input");
            expect (std::isfinite (bad.getReleaseSeconds()), "and its time constant stays finite");
        }
    }
};

static BusAutoNetworkTests busAutoNetworkTests;
