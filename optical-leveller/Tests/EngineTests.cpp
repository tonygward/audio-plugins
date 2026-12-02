// Songsmith Optical Leveller engine tests (OPT-01). Run through OpticalLevellerTests.exe (OpticalLevellerTests.cpp has main).
// Each test checks a behaviour written down in optical-leveller/docs/engine.md.
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <functional>
#include <cmath>
#include <limits>
#include <random>
#include <vector>
#include "OpticalEngine.h"
#include "OptPresets.h"

using namespace SongsmithOptical;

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

    Params base (float peakReduction = 50.0f, bool limit = false, float gainDb = 0.0f)
    {
        Params p;
        p.peakReduction = peakReduction;
        p.limit = limit;
        p.gainDb = gainDb;
        return p;
    }

    // Reduction from a burst of `burstSeconds` at `levelDb`, then silence: how long, in ms, until `fraction` of it has gone.
    float releaseMs (double fs, float burstSeconds, float levelDb, float fraction, float peakReduction = 50.0f, Model model = Model::silver)
    {
        Engine e;
        e.prepare (fs);
        auto p = base (peakReduction);
        p.model = model;
        e.setParams (p);
        runConstant (e, levelDb, burstSeconds, fs);
        const float start = e.getGainReductionDb();
        std::vector<float> gr { start };
        runConstant (e, -120.0f, 30.0, fs, &gr);
        // Time until the reduction has fallen to (1 - fraction) of where it started.
        const float target = start * (1.0f - fraction);
        for (size_t i = 1; i < gr.size(); ++i)
            if (gr[i] <= target)
                return (float) ((double) i * 1000.0 / fs);
        return -1.0f;
    }
}

class OpticalEngineTests final : public juce::UnitTest
{
public:
    OpticalEngineTests() : juce::UnitTest ("Optical Leveller engine", "OpticalLeveller") {}

    void runTest() override
    {
        constexpr double fs = 48000.0;

        beginTest ("The static curve: Peak Reduction sets the threshold, Compress is gentle and Limit is firm");
        {
            expectWithinAbsoluteError (thresholdDb (0.0f), -4.0f, 1.0e-5f);
            expectWithinAbsoluteError (thresholdDb (50.0f), -22.0f, 1.0e-5f);
            expectWithinAbsoluteError (thresholdDb (100.0f), -40.0f, 1.0e-5f);
            expectWithinAbsoluteError (thresholdDb (-5.0f), -4.0f, 1.0e-5f, "below the range is clamped");
            expectWithinAbsoluteError (thresholdDb (500.0f), -40.0f, 1.0e-5f, "above the range is clamped");

            expectEquals (staticReductionDb (-40.0f, 50.0f, false), 0.0f, "well below the threshold nothing is reduced");
            expectWithinAbsoluteError (staticReductionDb (-12.0f, 50.0f, false), 10.0f * (1.0f - 1.0f / compressRatio), 1.0e-4f, "above the knee: 3 to 1");
            expectWithinAbsoluteError (staticReductionDb (-12.0f, 50.0f, true), 10.0f * (1.0f - 1.0f / limitRatio), 1.0e-4f, "above the knee: infinity to 1, all of it (audio-plugins#397)");
            expect (staticReductionDb (-12.0f, 50.0f, true) > staticReductionDb (-12.0f, 50.0f, false), "Limit reduces more than Compress");
            expectWithinAbsoluteError (staticReductionDb (-22.0f, 50.0f, false), 0.5f * 0.5f * compressKneeDb * (1.0f - 1.0f / compressRatio) * 0.5f, 1.0e-3f, "at the threshold the knee gives a little");

            float previous = -1.0f;
            for (float level = -60.0f; level <= 0.0f; level += 0.5f)
            {
                const float r = staticReductionDb (level, 60.0f, false);
                expect (r >= previous - 1.0e-6f, "never falls as the level rises");
                previous = r;
            }
            for (float pr : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
            {
                float prev = -1.0f;
                for (float level = -60.0f; level <= 0.0f; level += 1.0f)
                {
                    expect (staticReductionDb (level, pr, true) >= prev - 1.0e-6f, "Limit never falls as the level rises");
                    prev = staticReductionDb (level, pr, true);
                }
            }
            expect (staticReductionDb (-20.0f, 80.0f, false) > staticReductionDb (-20.0f, 20.0f, false), "turning Peak Reduction up gives more reduction");
        }

        beginTest ("A steady level settles at the static reduction");
        for (bool limit : { false, true })
            for (float level : { -30.0f, -22.0f, -12.0f, -6.0f })
            {
                Engine e;
                e.prepare (fs);
                e.setParams (base (50.0f, limit));
                runConstant (e, level, 25.0, fs);
                expectWithinAbsoluteError (e.getGainReductionDb(), staticReductionDb (level, 50.0f, limit), 0.05f,
                                           juce::String (limit ? "Limit" : "Compress") + " at " + juce::String (level) + " dB");
            }

        beginTest ("With nothing to reduce the sound passes through unchanged, and Gain is applied exactly");
        {
            Engine e;
            e.prepare (fs);
            e.setParams (base (0.0f, false, 0.0f));
            std::mt19937 rng (7);
            std::uniform_real_distribution<float> dist (-0.12f, 0.12f);   // always below -18 dBFS
            std::vector<float> in (48000), out;
            for (auto& s : in)
                s = dist (rng);
            out = in;
            float* ch[] = { out.data() };
            e.process (ch, 1, (int) out.size());
            expect (std::equal (in.begin(), in.end(), out.begin()), "bit-identical at Peak Reduction 0 and Gain 0");

            e.reset();
            e.setParams (base (0.0f, false, 6.0f));
            e.reset();
            out = in;
            float* ch2[] = { out.data() };
            e.process (ch2, 1, (int) out.size());
            for (size_t i = 0; i < in.size(); i += 997)
                expectWithinAbsoluteError (out[i], in[i] * amp (6.0f), 1.0e-5f);
        }

        beginTest ("Attack: about 10 ms, as published");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            Engine e;
            e.prepare (rate);
            e.setParams (base (50.0f));
            std::vector<float> gr { 0.0f };
            runConstant (e, -6.0f, 0.5, rate, &gr);
            const float t63 = timeToFraction (gr, rate, 0.632f);
            logMessage ("MEASURED attack to 63 %: " + juce::String (t63, 1) + " ms at " + juce::String (rate) + " Hz");
            expect (t63 > 6.0f && t63 < 16.0f, "reaches 63 % in " + juce::String (t63) + " ms at " + juce::String (rate) + " Hz");
        }

        beginTest ("Models (songsmithstudio#22): Silver is the engine as it was, Grey acts more slowly, Solid State in 0.25 to 0.5 ms (audio-plugins#397), all release alike");
        {
            expect (Params().model == Model::silver, "Silver is the default");
            for (double rate : { 44100.0, 48000.0, 96000.0 })
            {
                auto attackMs = [&] (Model m)
                {
                    Engine e;
                    e.prepare (rate);
                    auto p = base (50.0f);
                    p.model = m;
                    e.setParams (p);
                    std::vector<float> gr { 0.0f };
                    runConstant (e, -6.0f, 0.5, rate, &gr);
                    return timeToFraction (gr, rate, 0.632f);
                };
                const float silver = attackMs (Model::silver), grey = attackMs (Model::grey), solid = attackMs (Model::solidState);
                logMessage ("MEASURED attack to 63 % at " + juce::String (rate) + " Hz: Silver " + juce::String (silver, 2) + " ms, Grey "
                            + juce::String (grey, 2) + " ms, Solid State " + juce::String (solid, 2) + " ms");
                expect (silver > 6.0f && silver < 16.0f, "Silver about 10 ms (the LA-2A's published attack): " + juce::String (silver));
                expect (grey > silver * 1.3f && grey < 22.0f, "Grey a little slower (a Songsmith choice, about 15 ms): " + juce::String (grey));
                expect (solid >= 0.2f && solid <= 0.55f, "Solid State 0.25 to 0.5 ms (the UREI LA-3A catalogue): " + juce::String (solid));

                for (auto m : { Model::grey, Model::solidState })
                {
                    const float half = releaseMs (rate, 0.3f, -12.0f, 0.5f, 50.0f, m);
                    expect (half > 40.0f && half < 90.0f, "the same two-stage release, half in about 60 ms: " + juce::String (half));
                }
            }

            // Silver is bit-identical to the engine before models existed: its voicing is the original constants.
            const auto v = voicingFor (Model::silver);
            expect (v.cellAttackSeconds == cellAttackSeconds && v.detectorSeconds == detectorSeconds
                    && v.compressKneeDb == compressKneeDb && v.limitKneeDb == limitKneeDb, "Silver uses the original timing and knees");
            for (float level : { -40.0f, -26.0f, -22.0f, -18.0f, -6.0f })
                expect (staticReductionDb (level, 50.0f, false) == staticReductionDb (level, 50.0f, false, Model::silver), "and the original curve");

            // The knees: Grey starts more softly, Solid State more firmly; well above the threshold they agree.
            const float at = thresholdDb (50.0f);
            expect (staticReductionDb (at - 6.0f, 50.0f, false, Model::grey) > staticReductionDb (at - 6.0f, 50.0f, false, Model::silver),
                    "Grey's softer knee starts reducing earlier");
            expect (staticReductionDb (at - 4.0f, 50.0f, false, Model::solidState) < staticReductionDb (at - 4.0f, 50.0f, false, Model::silver),
                    "Solid State's firmer knee waits a little longer");
            for (auto m : { Model::grey, Model::solidState })
                expectWithinAbsoluteError (staticReductionDb (at + 20.0f, 50.0f, false, m), staticReductionDb (at + 20.0f, 50.0f, false), 1.0e-4f,
                                           "the same ratio well above the threshold");

            // Changing model while running: no allocation, no jump to silence, finite output.
            Engine e;
            e.prepare (fs);
            e.setParams (base (60.0f));
            runConstant (e, -10.0f, 0.3, fs);
            auto p = base (60.0f);
            p.model = Model::solidState;
            e.setParams (p);
            std::vector<float> gr { e.getGainReductionDb() };
            runConstant (e, -10.0f, 0.3, fs, &gr);
            bool finite = true;
            for (float g : gr)
                finite = finite && std::isfinite (g) && g >= 0.0f && g < 60.0f;
            expect (finite, "switching model while running stays finite");
        }

        beginTest ("Release after a short signal: half is gone in about 60 ms, the rest follows more slowly");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            const float half = releaseMs (rate, 0.3f, -12.0f, 0.5f);
            logMessage ("MEASURED short signal release: half " + juce::String (half, 1) + " ms, 80 % " + juce::String (releaseMs (rate, 0.3f, -12.0f, 0.8f), 0) + " ms at " + juce::String (rate) + " Hz");
            expect (half > 40.0f && half < 90.0f, "half gone after " + juce::String (half) + " ms at " + juce::String (rate) + " Hz");
            const float most = releaseMs (rate, 0.3f, -12.0f, 0.8f);
            expect (most > half * 1.5f, "the last part lets go more slowly (" + juce::String (most) + " ms to 80 %)");
            expect (most < 800.0f, "but a short signal is clear within a second");
        }

        beginTest ("Release depends on the programme: a long, hard signal lets go far more slowly than a short one");
        {
            const float shortBurst = releaseMs (fs, 0.3f, -6.0f, 0.8f), longBurst = releaseMs (fs, 20.0f, -6.0f, 0.8f);
            logMessage ("MEASURED 80 % release: 0.3 s signal " + juce::String (shortBurst, 0) + " ms, 20 s signal " + juce::String (longBurst, 0) + " ms; 50 %: " + juce::String (releaseMs (fs, 0.3f, -6.0f, 0.5f), 0) + " ms and " + juce::String (releaseMs (fs, 20.0f, -6.0f, 0.5f), 0) + " ms");
            expect (shortBurst > 0.0f && shortBurst < 600.0f, "a 0.3 second signal is 80 % clear in " + juce::String (shortBurst) + " ms");
            expect (longBurst > 2000.0f, "a 20 second signal takes " + juce::String (longBurst) + " ms to be 80 % clear");
            expect (longBurst > 3.0f * shortBurst, "the long signal takes much more than three times as long");
            expect (longBurst < 12000.0f, "and still lets go within the published few seconds");

            // A harder signal holds on for longer than a gentler one of the same length.
            const float gentle = releaseMs (fs, 10.0f, -22.0f, 0.8f), hard = releaseMs (fs, 10.0f, -6.0f, 0.8f);
            expect (hard > gentle, "the harder signal lets go more slowly than the gentler one");
        }

        beginTest ("The memory builds while the reduction is held and fades afterwards");
        {
            Engine e;
            e.prepare (fs);
            e.setParams (base (50.0f));
            expectEquals (e.getMemory(), 0.0f);
            runConstant (e, -6.0f, 0.2, fs);
            const float brief = e.getMemory();
            runConstant (e, -6.0f, 15.0, fs);
            const float held = e.getMemory();
            expect (held > 0.8f && held > 5.0f * brief, "held: " + juce::String (held) + ", brief: " + juce::String (brief));
            runConstant (e, -120.0f, 40.0, fs);
            expect (e.getMemory() < 0.1f * held, "the memory fades in silence");
        }

        beginTest ("Compress and Limit: the same signal is reduced more in Limit, and the reduction follows Peak Reduction");
        {
            Engine compress, limit;
            compress.prepare (fs);
            limit.prepare (fs);
            compress.setParams (base (50.0f, false));
            limit.setParams (base (50.0f, true));
            runConstant (compress, -10.0f, 10.0, fs);
            runConstant (limit, -10.0f, 10.0, fs);
            expect (limit.getGainReductionDb() > compress.getGainReductionDb() + 1.0f);

            float previous = -1.0f;
            for (float pr : { 0.0f, 20.0f, 40.0f, 60.0f, 80.0f, 100.0f })
            {
                Engine e;
                e.prepare (fs);
                e.setParams (base (pr));
                runConstant (e, -14.0f, 10.0, fs);
                expect (e.getGainReductionDb() >= previous - 1.0e-3f, "more Peak Reduction never gives less reduction");
                previous = e.getGainReductionDb();
            }
        }

        beginTest ("Stereo: one gain for both channels, so the image holds");
        {
            Engine e;
            e.prepare (fs);
            e.setParams (base (60.0f));
            const float loud = amp (-8.0f), quiet = amp (-40.0f);
            std::vector<float> l (96000), r (96000);
            for (size_t i = 0; i < l.size(); ++i)
            {
                l[i] = (i & 1) ? -loud : loud;
                r[i] = (i & 1) ? -quiet : quiet;
            }
            float* ch[] = { l.data(), r.data() };
            e.process (ch, 2, (int) l.size());
            const float gl = std::abs (l.back()) / loud, gr = std::abs (r.back()) / quiet;
            expectWithinAbsoluteError (gl, gr, 1.0e-4f, "left and right are turned down by the same amount");
            expect (gl < 0.7f, "and the loud side drove it");
        }

        beginTest ("The result does not depend on the block size");
        {
            std::mt19937 rng (11);
            std::uniform_real_distribution<float> dist (-0.6f, 0.6f);
            std::vector<float> in (48000 * 2);
            for (auto& s : in)
                s = dist (rng);

            Engine whole;
            whole.prepare (fs);
            whole.setParams (base (65.0f, false, 3.0f));
            auto reference = in;
            float* wholeCh[] = { reference.data() };
            whole.process (wholeCh, 1, (int) reference.size());

            for (int block : { 1, 7, 64, 480, 1000 })
            {
                Engine e;
                e.prepare (fs);
                e.setParams (base (65.0f, false, 3.0f));
                auto out = in;
                for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
                {
                    float* ch[] = { out.data() + pos };
                    e.process (ch, 1, (int) std::min<size_t> ((size_t) block, out.size() - pos));
                }
                expect (out == reference, "bit-identical at a block size of " + juce::String (block));
            }
        }

        beginTest ("Silence, extreme and non-finite input leave the engine finite and quiet");
        {
            Engine e;
            e.prepare (fs);
            e.setParams (base (90.0f, true, 20.0f));
            std::vector<float> x (4800, 0.0f);
            float* ch[] = { x.data() };
            e.process (ch, 1, (int) x.size());
            expect (std::all_of (x.begin(), x.end(), [] (float s) { return s == 0.0f; }), "silence stays silent");

            std::fill (x.begin(), x.end(), 1.0e6f);
            e.process (ch, 1, (int) x.size());
            expect (std::isfinite (e.getGainReductionDb()), "a huge input keeps the reduction finite");

            x.assign (4800, 0.3f);
            x[100] = std::numeric_limits<float>::infinity();
            x[200] = std::numeric_limits<float>::quiet_NaN();
            e.process (ch, 1, (int) x.size());
            expect (std::isfinite (e.getGainReductionDb()), "infinity and NaN do not poison the detector");

            x.assign (4800, 0.3f);
            e.process (ch, 1, (int) x.size());
            expect (std::all_of (x.begin(), x.end(), [] (float s) { return std::isfinite (s); }), "and later sound is clean");

            runConstant (e, -120.0f, 80.0, fs);
            expect (e.getGainReductionDb() < 0.01f, "reduction falls to nothing in silence");
        }

        beginTest ("Out-of-range settings are clamped");
        {
            Engine e;
            e.prepare (fs);
            Params p;
            p.peakReduction = 1000.0f;
            p.gainDb = 500.0f;
            e.setParams (p);
            expectEquals (e.getParams().peakReduction, maxPeakReduction);
            expectEquals (e.getParams().gainDb, maxGainDb);
            p.peakReduction = -1000.0f;
            p.gainDb = -500.0f;
            e.setParams (p);
            expectEquals (e.getParams().peakReduction, minPeakReduction);
            expectEquals (e.getParams().gainDb, minGainDb);
        }

        beginTest ("Every factory starting point is level-matched at -18 dBFS");
        for (const auto& preset : Opt::Presets::factory())
        {
            Engine e;
            e.prepare (fs);
            e.setParams (base (preset.peakReduction, preset.limit, preset.gainDb));
            e.reset();
            e.setParams (base (preset.peakReduction, preset.limit, preset.gainDb));
            const float a = amp (referenceLevelDb);
            float last = 0.0f;
            for (int i = 0; i < (int) (fs * 25.0); ++i)
            {
                float x = (i & 1) ? -a : a;
                float* ch[] = { &x };
                e.process (ch, 1, 1);
                last = std::abs (x);
            }
            const float changeDb = 20.0f * std::log10 (last / a);
            expect (std::abs (changeDb) < 1.0f, juce::String (preset.name) + " changes the level by " + juce::String (changeDb) + " dB");
            expect (std::abs (preset.gainDb - staticReductionDb (referenceLevelDb, preset.peakReduction, preset.limit)) < 1.0f,
                    juce::String (preset.name) + ": Gain matches the reduction it adds at the reference level");
        }
    }
};

static OpticalEngineTests opticalEngineTests;

// audio-plugins#409 (HW-01 step 3): the LA-2A's own side chain. Written in docs/engine.md "The LA-2A's side chain".
class OpticalSideChainTests final : public juce::UnitTest
{
public:
    OpticalSideChainTests() : juce::UnitTest ("Optical Leveller: the LA-2A's side chain (audio-plugins#409)", "OpticalLeveller") {}

    static Params circuitParams (float peakReduction = 50.0f, bool limit = false, Model model = Model::silver)
    {
        auto p = base (peakReduction, limit);
        p.model = model;
        p.circuit = true;
        return p;
    }

    void runTest() override
    {
        constexpr double fs = 48000.0;

        beginTest ("The side chain's drive falls as the cell darkens, as the schematic's divider says");
        {
            // The attenuator solved directly as resistors: input -> R6 -> tap -> R7 -> (cell in parallel with R1) -> ground.
            auto share = [] (double cell, double& reductionDb)
            {
                const double zc = std::isfinite (cell) ? 1.0 / (1.0 / cell + 1.0 / sideChainLoadOhms) : sideChainLoadOhms;
                const double total = sideChainSeriesOhms + sideChainTapOhms + zc;
                const double m = zc / total, n = (sideChainTapOhms + zc) / total;
                reductionDb = -20.0 * std::log10 (m / sideChainDarkGain);
                return n;
            };
            double dark = 0.0;
            const double darkTap = share (std::numeric_limits<double>::infinity(), dark);
            expectWithinAbsoluteError (dark, 0.0, 1.0e-9, "the dark cell is no reduction");
            for (double cell : { 200.0, 1000.0, 3000.0, 10000.0, 30000.0, 300000.0 })
            {
                double reduction = 0.0;
                const double tap = share (cell, reduction);
                const double dropDb = 20.0 * std::log10 (tap / darkTap);
                expectWithinAbsoluteError ((double) sideChainDropDb ((float) reduction), dropDb, 2.0e-3,
                                           "the engine's drop matches the divider at " + juce::String (cell) + " ohms");
            }
            expectEquals (sideChainDropDb (0.0f), 0.0f, "no reduction, no drop");
            float previous = 0.0f;
            for (float g = 1.0f; g <= 60.0f; g += 1.0f)
            {
                const float d = sideChainDropDb (g);
                expect (d < previous, "the drop keeps growing with the reduction");
                previous = d;
            }
            const float floorDb = (float) (20.0 * std::log10 (sideChainFloor / sideChainDarkShare));
            expect (previous > floorDb - 0.01f, "but never below the floor R7 and R6 set on their own");
            logMessage ("MEASURED side chain drop: 10 dB " + juce::String (sideChainDropDb (10.0f), 2) + ", 20 dB " + juce::String (sideChainDropDb (20.0f), 2)
                        + ", 30 dB " + juce::String (sideChainDropDb (30.0f), 2) + ", floor " + juce::String (floorDb, 2));
        }

        beginTest ("The unit as a whole still follows the published static curve, in Compress and Limit, at every Peak Reduction");
        for (Model model : { Model::silver, Model::grey })
            for (bool limit : { false, true })
                for (float pr : { 20.0f, 50.0f, 80.0f })
                    for (float overDb : { -3.0f, 0.0f, 4.0f, 10.0f, 20.0f })
                    {
                        const float level = thresholdDb (pr) + overDb;
                        Engine e;
                        e.prepare (fs);
                        e.setParams (circuitParams (pr, limit, model));
                        runConstant (e, level, 25.0, fs);
                        const float expected = staticReductionDb (level, pr, limit, model);
                        expectWithinAbsoluteError (e.getGainReductionDb(), expected, 0.25f,
                                                   juce::String (limit ? "Limit" : "Compress") + " Peak Reduction " + juce::String (pr) + ", " + juce::String (overDb) + " dB over");
                    }

        beginTest ("The published attack and release hold with the loop closed, at every sample rate");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            Engine e;
            e.prepare (rate);
            e.setParams (circuitParams (50.0f));
            std::vector<float> gr { 0.0f };
            runConstant (e, -6.0f, 0.5, rate, &gr);
            const float t63 = timeToFraction (gr, rate, 0.632f);
            logMessage ("MEASURED circuit attack to 63 %: " + juce::String (t63, 1) + " ms at " + juce::String (rate) + " Hz");
            expect (t63 > 6.0f && t63 < 16.0f, "attack " + juce::String (t63) + " ms at " + juce::String (rate) + " Hz");

            Engine r;
            r.prepare (rate);
            r.setParams (circuitParams (50.0f));
            runConstant (r, -12.0f, 0.3, rate);
            const float start = r.getGainReductionDb();
            std::vector<float> grr { start };
            runConstant (r, -120.0f, 30.0, rate, &grr);
            float half = -1.0f, most = -1.0f;
            for (size_t i = 1; i < grr.size(); ++i)
            {
                if (half < 0.0f && grr[i] <= start * 0.5f) half = (float) ((double) i * 1000.0 / rate);
                if (most < 0.0f && grr[i] <= start * 0.2f) most = (float) ((double) i * 1000.0 / rate);
            }
            logMessage ("MEASURED circuit release: half " + juce::String (half, 1) + " ms, 80 % " + juce::String (most, 0) + " ms at " + juce::String (rate) + " Hz");
            expect (half > 40.0f && half < 90.0f, "half gone after " + juce::String (half) + " ms");
            expect (most > half * 1.5f && most < 800.0f, "the last part lets go more slowly, within a second (" + juce::String (most) + " ms)");
        }

        beginTest ("Release still depends on the programme with the loop closed");
        {
            auto release80 = [fs] (float seconds, float level)
            {
                Engine e;
                e.prepare (fs);
                e.setParams (circuitParams (50.0f));
                runConstant (e, level, seconds, fs);
                const float start = e.getGainReductionDb();
                std::vector<float> gr { start };
                runConstant (e, -120.0f, 30.0, fs, &gr);
                for (size_t i = 1; i < gr.size(); ++i)
                    if (gr[i] <= start * 0.2f)
                        return (float) ((double) i * 1000.0 / fs);
                return -1.0f;
            };
            const float shortBurst = release80 (0.3f, -6.0f), longBurst = release80 (20.0f, -6.0f);
            logMessage ("MEASURED circuit 80 % release: 0.3 s " + juce::String (shortBurst, 0) + " ms, 20 s " + juce::String (longBurst, 0) + " ms");
            expect (shortBurst > 0.0f && shortBurst < 600.0f, "a short signal clears in " + juce::String (shortBurst) + " ms");
            expect (longBurst > 2000.0f && longBurst < 12000.0f && longBurst > 3.0f * shortBurst, "a long, hard signal takes " + juce::String (longBurst) + " ms");
        }

        beginTest ("The attack stays near the published 10 ms at light and at deep reduction");
        for (float level : { -20.0f, -12.0f, -6.0f, 0.0f })
        {
            Engine e;
            e.prepare (fs);
            e.setParams (circuitParams (50.0f));
            std::vector<float> gr { 0.0f };
            runConstant (e, level, 0.5, fs, &gr);
            const float t63 = timeToFraction (gr, fs, 0.632f);
            logMessage ("MEASURED circuit attack at " + juce::String (level, 0) + " dBFS: " + juce::String (t63, 1) + " ms, to " + juce::String (gr.back(), 1) + " dB");
            expect (t63 > 6.0f && t63 < 16.0f, "attack " + juce::String (t63) + " ms at " + juce::String (level) + " dBFS");
        }

        beginTest ("Solid State is a different circuit: the setting changes nothing there, bit for bit");
        {
            std::mt19937 rng (5);
            std::uniform_real_distribution<float> dist (-0.7f, 0.7f);
            std::vector<float> in (48000);
            for (auto& s : in) s = dist (rng);
            auto render = [&] (bool circuit)
            {
                Engine e;
                e.prepare (fs);
                auto p = circuitParams (60.0f, false, Model::solidState);
                p.circuit = circuit;
                e.setParams (p);
                auto out = in;
                float* ch[] = { out.data() };
                e.process (ch, 1, (int) out.size());
                return out;
            };
            expect (render (true) == render (false), "Solid State with and without the setting is identical");
        }

        beginTest ("With the setting off the engine is exactly as before, and changing Peak Reduction while playing re-aims the loop");
        {
            Engine e;
            e.prepare (fs);
            e.setParams (circuitParams (30.0f));
            runConstant (e, -14.0f, 3.0, fs);
            e.setParams (circuitParams (75.0f));
            runConstant (e, -14.0f, 25.0, fs);
            expectWithinAbsoluteError (e.getGainReductionDb(), staticReductionDb (-14.0f, 75.0f, false), 0.25f, "settles at the new setting's static reduction");

            Engine defaults;
            defaults.prepare (fs);
            defaults.setParams (base (60.0f));
            expect (! defaults.getParams().circuit, "the setting is off unless asked for");
        }

        beginTest ("Circuit mode: block-size independence, one gain for both channels, and safe input");
        {
            std::mt19937 rng (11);
            std::uniform_real_distribution<float> dist (-0.6f, 0.6f);
            std::vector<float> in (48000 * 2);
            for (auto& s : in) s = dist (rng);
            Engine whole;
            whole.prepare (fs);
            whole.setParams (circuitParams (65.0f));
            auto reference = in;
            float* wholeCh[] = { reference.data() };
            whole.process (wholeCh, 1, (int) reference.size());
            for (int block : { 1, 7, 64, 480, 1000 })
            {
                Engine e;
                e.prepare (fs);
                e.setParams (circuitParams (65.0f));
                auto out = in;
                for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
                {
                    float* ch[] = { out.data() + pos };
                    e.process (ch, 1, (int) std::min<size_t> ((size_t) block, out.size() - pos));
                }
                expect (out == reference, "bit-identical at a block size of " + juce::String (block));
            }

            Engine st;
            st.prepare (fs);
            st.setParams (circuitParams (70.0f));
            std::vector<float> left (4800), right (4800);
            for (size_t i = 0; i < left.size(); ++i) { left[i] = 0.8f * ((i & 1) ? -1.0f : 1.0f); right[i] = 0.1f * ((i & 1) ? -1.0f : 1.0f); }
            float* both[] = { left.data(), right.data() };
            st.process (both, 2, (int) left.size());
            expectWithinAbsoluteError (std::abs (left.back()) / 0.8f, std::abs (right.back()) / 0.1f, 1.0e-5f, "the same gain on both channels");

            Engine bad;
            bad.prepare (fs);
            bad.setParams (circuitParams (90.0f, true));
            std::vector<float> x (4800, 0.0f);
            float* jc[] = { x.data() };
            bad.process (jc, 1, (int) x.size());
            expect (std::all_of (x.begin(), x.end(), [] (float v) { return v == 0.0f; }), "silence stays silent");
            std::fill (x.begin(), x.end(), 1.0e6f);
            bad.process (jc, 1, (int) x.size());
            expect (std::isfinite (bad.getGainReductionDb()), "a huge input keeps the reduction finite");
            x.assign (4800, 0.3f);
            x[100] = std::numeric_limits<float>::infinity();
            x[200] = std::numeric_limits<float>::quiet_NaN();
            bad.process (jc, 1, (int) x.size());
            expect (std::isfinite (bad.getGainReductionDb()), "infinity and NaN do not poison the detector");
            x.assign (4800, 0.3f);
            bad.process (jc, 1, (int) x.size());
            expect (std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); }), "and later sound is clean");
            runConstant (bad, -120.0f, 80.0, fs);
            expect (bad.getGainReductionDb() < 0.01f, "reduction falls to nothing in silence");
        }

        beginTest ("Every factory starting point is still level-matched at -18 dBFS with the loop closed");
        for (const auto& preset : Opt::Presets::factory())
        {
            Engine e;
            e.prepare (fs);
            auto p = circuitParams (preset.peakReduction, preset.limit);
            p.gainDb = preset.gainDb;
            e.setParams (p);
            const float a = amp (referenceLevelDb);
            float last = 0.0f;
            for (int i = 0; i < (int) (fs * 25.0); ++i)
            {
                float x = (i & 1) ? -a : a;
                float* ch[] = { &x };
                e.process (ch, 1, 1);
                last = std::abs (x);
            }
            expect (std::abs (20.0f * std::log10 (last / a)) < 1.0f, juce::String (preset.name) + " stays level-matched");
        }
    }
};

static OpticalSideChainTests opticalSideChainTests;

// audio-plugins#421: the LA-2A's Limit response control. Written in docs/engine.md "The Limit response control".
class OpticalLimitResponseTests final : public juce::UnitTest
{
public:
    OpticalLimitResponseTests() : juce::UnitTest ("Optical Leveller: the Limit response control (audio-plugins#421)", "OpticalLeveller") {}

    static Params withAmount (float amount, bool circuit = true, Model model = Model::silver, float peakReduction = 50.0f)
    {
        auto p = base (peakReduction, false);
        p.model = model;
        p.circuit = circuit;
        p.limitResponse = amount;
        return p;
    }

    // A steady sine at a level (RMS dBFS), returning the settled gain reduction.
    static float reductionForTone (const Params& p, double hz, float rmsDb, double fs)
    {
        Engine e;
        e.prepare (fs);
        e.setParams (p);
        const float peak = amp (rmsDb) * std::sqrt (2.0f);
        const int n = (int) (fs * 12.0);
        for (int i = 0; i < n; ++i)
        {
            float x = peak * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) i / fs);
            float* ch[] = { &x };
            e.process (ch, 1, 1);
        }
        return e.getGainReductionDb();
    }

    void runTest() override
    {
        constexpr double fs = 48000.0;

        beginTest ("The filter follows the circuit's response at several settings, at every sample rate");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (float amount : { 0.1f, 0.25f, 0.5f, 0.75f, 1.0f })
                for (double hz : { 100.0, 1000.0, 5000.0, 15000.0 })
                {
                    Engine e;
                    e.prepare (rate);
                    e.setParams (withAmount (amount));
                    const double wanted = limitResponseDb (hz, amount), got = e.limitResponseGainDb (hz);
                    expectWithinAbsoluteError (got, wanted, 0.5, "amount " + juce::String (amount) + " at " + juce::String (hz) + " Hz, " + juce::String (rate) + " Hz rate: "
                                                                   + juce::String (got, 2) + " dB against the circuit's " + juce::String (wanted, 2));
                    if (rate == 48000.0 && amount == 1.0f)
                        logMessage ("MEASURED limit response at 1 MOhm, " + juce::String (hz) + " Hz: engine " + juce::String (got, 2) + " dB, circuit " + juce::String (wanted, 2) + " dB");
                }

        beginTest ("The circuit formula gives the corner frequencies and the 20 dB span the schematic shows");
        {
            expectWithinAbsoluteError (limitResponseDb (1000.0, 0.0), 0.0, 1.0e-12, "flat at zero");
            expectWithinAbsoluteError (limitResponseDb (15000.0, 1.0) - limitResponseDb (100.0, 1.0), 19.3, 0.5, "about 20 dB between 100 Hz and 15 kHz");
            expect (limitResponseDb (100.0, 0.5) > limitResponseDb (100.0, 1.0), "less of the control, less of the cut");
        }

        beginTest ("Flat is bit-identical, whether the setting was never touched or was moved and put back");
        {
            std::mt19937 rng (3);
            std::uniform_real_distribution<float> dist (-0.7f, 0.7f);
            std::vector<float> in (48000);
            for (auto& s : in) s = dist (rng);
            auto render = [&] (const std::function<void (Engine&)>& setup)
            {
                Engine e;
                e.prepare (fs);
                setup (e);
                auto out = in;
                float* ch[] = { out.data() };
                e.process (ch, 1, (int) out.size());
                return out;
            };
            for (bool circuit : { false, true })
            {
                const auto untouched = render ([&] (Engine& e) { auto p = base (60.0f, false); p.circuit = circuit; e.setParams (p); });
                const auto moved = render ([&] (Engine& e) { e.setParams (withAmount (0.8f, circuit, Model::silver, 60.0f)); e.setParams (withAmount (0.0f, circuit, Model::silver, 60.0f)); });
                expect (untouched == moved, juce::String (circuit ? "circuit" : "classic") + " side chain: flat after moving the control equals never moving it");
            }
        }

        beginTest ("At its largest the unit turns the highs down more than the lows, and flat treats them alike");
        for (bool circuit : { false, true })
        {
            const float flatLow = reductionForTone (withAmount (0.0f, circuit), 100.0, -10.0f, fs);
            const float flatHigh = reductionForTone (withAmount (0.0f, circuit), 15000.0, -10.0f, fs);
            const float lifted = reductionForTone (withAmount (1.0f, circuit), 100.0, -10.0f, fs);
            const float liftedHigh = reductionForTone (withAmount (1.0f, circuit), 15000.0, -10.0f, fs);
            logMessage ("MEASURED reduction at -10 dBFS (" + juce::String (circuit ? "circuit" : "classic") + "): flat 100 Hz " + juce::String (flatLow, 2) + ", 15 kHz " + juce::String (flatHigh, 2)
                        + "; lifted 100 Hz " + juce::String (lifted, 2) + ", 15 kHz " + juce::String (liftedHigh, 2) + " dB");
            expectWithinAbsoluteError (flatLow, flatHigh, 1.0f, "flat: nearly the same reduction at 100 Hz and 15 kHz (the detector ripples a little on a low tone)");
            expect (liftedHigh > lifted + 6.0f, "lifted: much more reduction at 15 kHz than at 100 Hz");
            expect (lifted < flatLow - 3.0f, "and less reduction at 100 Hz than flat");
            expectWithinAbsoluteError (liftedHigh, flatHigh, 1.0f, "while 15 kHz is left almost as it was");
        }

        beginTest ("Solid State ignores the control, bit for bit");
        {
            std::mt19937 rng (5);
            std::uniform_real_distribution<float> dist (-0.7f, 0.7f);
            std::vector<float> in (48000);
            for (auto& s : in) s = dist (rng);
            auto render = [&] (float amount)
            {
                Engine e;
                e.prepare (fs);
                e.setParams (withAmount (amount, true, Model::solidState, 60.0f));
                auto out = in;
                float* ch[] = { out.data() };
                e.process (ch, 1, (int) out.size());
                return out;
            };
            expect (render (0.0f) == render (1.0f), "Solid State with and without the control is identical");
        }

        beginTest ("Block-size independence, one gain for both channels, silence, and damaged input, with the control up");
        for (bool circuit : { false, true })
        {
            std::mt19937 rng (11);
            std::uniform_real_distribution<float> dist (-0.6f, 0.6f);
            std::vector<float> in (48000 * 2);
            for (auto& s : in) s = dist (rng);
            Engine whole;
            whole.prepare (fs);
            whole.setParams (withAmount (0.7f, circuit, Model::silver, 65.0f));
            auto reference = in;
            float* wholeCh[] = { reference.data() };
            whole.process (wholeCh, 1, (int) reference.size());
            for (int block : { 1, 7, 64, 480, 1000 })
            {
                Engine e;
                e.prepare (fs);
                e.setParams (withAmount (0.7f, circuit, Model::silver, 65.0f));
                auto out = in;
                for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
                {
                    float* ch[] = { out.data() + pos };
                    e.process (ch, 1, (int) std::min<size_t> ((size_t) block, out.size() - pos));
                }
                expect (out == reference, "bit-identical at a block size of " + juce::String (block));
            }

            Engine st;
            st.prepare (fs);
            st.setParams (withAmount (1.0f, circuit, Model::silver, 70.0f));
            std::vector<float> left (4800), right (4800);
            for (size_t i = 0; i < left.size(); ++i) { left[i] = 0.8f * ((i & 1) ? -1.0f : 1.0f); right[i] = 0.1f * ((i & 1) ? -1.0f : 1.0f); }
            float* both[] = { left.data(), right.data() };
            st.process (both, 2, (int) left.size());
            expectWithinAbsoluteError (std::abs (left.back()) / 0.8f, std::abs (right.back()) / 0.1f, 1.0e-5f, "the same gain on both channels");

            Engine quiet;
            quiet.prepare (fs);
            quiet.setParams (withAmount (1.0f, circuit));
            std::vector<float> silence (48000, 0.0f);
            float* sc[] = { silence.data() };
            quiet.process (sc, 1, (int) silence.size());
            expect (std::all_of (silence.begin(), silence.end(), [] (float s) { return s == 0.0f; }), "silence stays silent");
            expectEquals (quiet.getGainReductionDb(), 0.0f, "and takes off no gain");

            Engine bad;
            bad.prepare (fs);
            bad.setParams (withAmount (1.0f, circuit, Model::silver, 90.0f));
            std::vector<float> junk (2000, 0.0f);
            junk[10] = std::numeric_limits<float>::infinity();
            junk[20] = std::numeric_limits<float>::quiet_NaN();
            junk[30] = 1.0e6f;
            float* jc[] = { junk.data() };
            bad.process (jc, 1, (int) junk.size());
            expect (std::isfinite (bad.getGainReductionDb()), "finite reduction after damaged input");
            std::vector<float> after (2000, 0.2f);
            float* ac[] = { after.data() };
            bad.process (ac, 1, (int) after.size());
            expect (std::isfinite (bad.getGainReductionDb()), "and it recovers");
        }

        beginTest ("A damaged setting is taken as flat, and the setting is limited to 0 to 1");
        {
            Engine e;
            e.prepare (fs);
            e.setParams (withAmount (std::numeric_limits<float>::quiet_NaN()));
            expectEquals (e.getParams().limitResponse, 0.0f, "not a number: flat");
            e.setParams (withAmount (7.0f));
            expectEquals (e.getParams().limitResponse, 1.0f, "too high: the largest");
            e.setParams (withAmount (-2.0f));
            expectEquals (e.getParams().limitResponse, 0.0f, "negative: flat");
        }
    }
};

static OpticalLimitResponseTests opticalLimitResponseTests;
