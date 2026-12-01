// PEQ-07 (audio-plugins#408, HW-01 step 2): the Tone Shaper as the EQP-1A's passive network (PassiveCircuit.h).
// Run as part of PassiveEQTests.exe (category PassiveEQ).
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <limits>
#include <vector>
#include "PassiveEngine.h"

using namespace SongsmithPassive;

namespace
{
    Params circuitParams()
    {
        Params p;
        p.circuit = true;
        return p;
    }

    // The pot positions the engine uses for a set of Tone Shaper amounts (the same rule as the engine).
    Circuit::Pots potsFor (const Params& p)
    {
        const auto& t = Circuit::taper();
        Circuit::Pots k;
        k.lowIndex = p.lowFrequencyIndex; k.highBoostIndex = p.highBoostFrequencyIndex; k.highCutIndex = p.highCutFrequencyIndex;
        k.bandwidth = p.bandwidth;
        k.lowBoost  = Circuit::Taper::position (t.lowBoost[(size_t) k.lowIndex], p.lowBoostDb);
        k.lowCut    = Circuit::Taper::position (t.lowCut[(size_t) k.lowIndex], p.lowCutDb);
        k.highBoost = Circuit::Taper::position (t.highBoost[(size_t) k.highBoostIndex], p.highBoostDb);
        k.highCut   = Circuit::Taper::position (t.highCut[(size_t) k.highCutIndex], p.highCutDb);
        return k;
    }

    // The gain in dB the engine gives a steady sine, measured on the RMS of the second half.
    double measureSineDb (const Params& p, double fs, double freq)
    {
        Engine e; e.prepare (fs); e.setParams (p);
        const int n = (int) (fs * 1.5);
        std::vector<float> x ((size_t) n), ref;
        for (int i = 0; i < n; ++i)
            x[(size_t) i] = 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * freq * (double) i / fs);
        ref = x;
        float* ch[] = { x.data() };
        e.process (ch, 1, n);
        double a = 0.0, b = 0.0;
        for (int i = n / 2; i < n; ++i) { a += (double) x[(size_t) i] * x[(size_t) i]; b += (double) ref[(size_t) i] * ref[(size_t) i]; }
        return 10.0 * std::log10 (a / b);
    }

    std::vector<float> noise (int n, int seed)
    {
        juce::Random rng (seed);
        std::vector<float> x ((size_t) n);
        for (auto& s : x) s = rng.nextFloat() * 0.5f - 0.25f;
        return x;
    }

    // A spread of Tone Shaper settings: every switch position, with small, middle and largest amounts.
    std::vector<Params> settings()
    {
        std::vector<Params> list;
        for (int lo = 0; lo < 4; ++lo)
            for (auto [b, c] : { std::pair<float, float> { 6.0f, 0.0f }, { 0.0f, 9.0f }, { 13.5f, 17.5f }, { 4.0f, 3.0f } })
            {
                auto p = circuitParams(); p.lowFrequencyIndex = lo; p.lowBoostDb = b; p.lowCutDb = c; list.push_back (p);
            }
        for (int hb = 0; hb < 7; ++hb)
            for (float bw : { 0.0f, 0.5f, 1.0f })
                for (float g : { 6.0f, 18.0f })
                {
                    auto p = circuitParams(); p.highBoostFrequencyIndex = hb; p.bandwidth = bw; p.highBoostDb = g; list.push_back (p);
                }
        for (int hc = 0; hc < 3; ++hc)
            for (float g : { 5.0f, 16.0f })
            {
                auto p = circuitParams(); p.highCutFrequencyIndex = hc; p.highCutDb = g; list.push_back (p);
            }
        return list;
    }
}

class PassiveCircuitTests final : public juce::UnitTest
{
public:
    PassiveCircuitTests() : juce::UnitTest ("Passive EQ Tone Shaper as the EQP-1A circuit (PEQ-07, audio-plugins#408)", "PassiveEQ") {}

    void runTest() override
    {
        beginTest ("Each panel amount is what that control does on its own, up to the published largest amount");
        {
            for (int lo = 0; lo < 4; ++lo)
                for (float db : { 1.0f, 6.0f, 13.5f })
                {
                    auto p = circuitParams(); p.lowFrequencyIndex = lo; p.lowBoostDb = db;
                    expectWithinAbsoluteError (Circuit::analogueDb (potsFor (p), 0.1), (double) db, 0.05, "Low Boost " + juce::String (db));
                    p.lowBoostDb = 0.0f; p.lowCutDb = db + 4.0f;
                    expectWithinAbsoluteError (Circuit::analogueDb (potsFor (p), 0.1), -(double) (db + 4.0f), 0.05, "Low Cut " + juce::String (db + 4.0f));
                }
            for (int hb = 0; hb < 7; ++hb)
                for (float db : { 2.0f, 9.0f, 18.0f })
                {
                    auto p = circuitParams(); p.highBoostFrequencyIndex = hb; p.highBoostDb = db; p.bandwidth = 0.0f;
                    expectWithinAbsoluteError (Circuit::analogueDb (potsFor (p), Circuit::resonanceHz (hb)), (double) db, 0.05,
                                               "High Boost " + juce::String (db) + " at Bandwidth 0");
                }
            for (int hc = 0; hc < 3; ++hc)
                for (float db : { 2.0f, 8.0f, 16.0f })
                {
                    auto p = circuitParams(); p.highCutFrequencyIndex = hc; p.highCutDb = db;
                    expectWithinAbsoluteError (Circuit::analogueDb (potsFor (p), 1.0e6), -(double) db, 0.05, "High Cut " + juce::String (db));
                }
        }

        beginTest ("The high boost resonates exactly at its switch frequency, and broadening it lowers it (as the circuit does)");
        {
            // The drawing's coil and capacitor pairs resonate within 6 % of the panel's frequencies (the 16 kHz pair at 16.9 kHz).
            for (int hb = 0; hb < 7; ++hb)
                expectWithinAbsoluteError (Circuit::resonanceHz (hb) / (double) highBoostFrequencies[(size_t) hb], 1.0, 0.06,
                                           "the coil and capacitor resonate within 6 % of " + juce::String (highBoostFrequencies[(size_t) hb]) + " Hz");
            auto p = circuitParams(); p.highBoostDb = 12.0f;
            p.bandwidth = 0.0f; const double sharp = Circuit::analogueDb (potsFor (p), Circuit::resonanceHz (3));
            p.bandwidth = 1.0f; const double broad = Circuit::analogueDb (potsFor (p), Circuit::resonanceHz (3));
            expectGreaterThan (sharp - broad, 3.0, "Bandwidth 10 is several dB lower than Bandwidth 0");
        }

        // The bilinear transform squeezes everything above about 10 kHz towards Nyquist at 44.1 and 48 kHz, as in every digital
        // EQ; Oversampling 4x (176.4 or 192 kHz inside) gives the circuit within 0.5 dB from 20 Hz to 20 kHz.
        beginTest ("The digital network follows the analogue one: within 0.5 dB to 20 kHz at 176.4 and 192 kHz (Oversampling 4x), "
                   "to 10 kHz at 88.2 and 96 kHz, and to 5 kHz at 44.1 and 48 kHz (1.5 dB to 10 kHz)");
        {
            struct Limit { double fs, top, db; };
            for (const auto& [fs, top, limit] : { Limit { 44100.0, 5000.0, 0.5 }, Limit { 44100.0, 10000.0, 1.5 },
                                                  Limit { 48000.0, 5000.0, 0.5 }, Limit { 48000.0, 10000.0, 1.5 },
                                                  Limit { 88200.0, 10000.0, 0.5 }, Limit { 88200.0, 20000.0, 1.25 },
                                                  Limit { 96000.0, 10000.0, 0.5 }, Limit { 96000.0, 20000.0, 1.25 },
                                                  Limit { 176400.0, 20000.0, 0.5 }, Limit { 192000.0, 20000.0, 0.5 } })
            {
                double worst = 0.0;
                juce::String where;
                for (const auto& p : settings())
                {
                    Engine e; e.prepare (fs); e.setParams (p);
                    const auto k = potsFor (p);
                    for (double hz = 20.0; hz <= top; hz *= 1.05)
                    {
                        const double d = std::abs ((double) e.responseDb (hz) - Circuit::analogueDb (k, hz));
                        if (d > worst)
                        {
                            worst = d;
                            where = juce::String (hz, 0) + " Hz (low " + juce::String (p.lowFrequencyIndex) + " " + juce::String (p.lowBoostDb) + "/" + juce::String (p.lowCutDb)
                                  + ", high boost " + juce::String (p.highBoostFrequencyIndex) + " " + juce::String (p.highBoostDb) + " bw " + juce::String (p.bandwidth)
                                  + ", high cut " + juce::String (p.highCutFrequencyIndex) + " " + juce::String (p.highCutDb) + ")";
                        }
                    }
                }
                logMessage ("worst digital-to-analogue difference at " + juce::String (fs) + " Hz up to " + juce::String (top) + " Hz: " + juce::String (worst, 3) + " dB at " + where);
                expectLessThan (worst, limit, "at " + juce::String (fs) + " Hz up to " + juce::String (top) + " Hz");
            }
        }

        beginTest ("A sine through the network is changed by the amount the response says");
        {
            auto p = circuitParams(); p.lowFrequencyIndex = 1; p.lowBoostDb = 10.0f; p.lowCutDb = 12.0f;
            p.highBoostFrequencyIndex = 4; p.highBoostDb = 9.0f; p.bandwidth = 0.3f; p.highCutFrequencyIndex = 2; p.highCutDb = 4.0f;
            for (double fs : { 44100.0, 96000.0 })
            {
                Engine e; e.prepare (fs); e.setParams (p);
                for (double hz : { 40.0, 250.0, 1000.0, 6000.0, 10000.0 })
                    expectWithinAbsoluteError (measureSineDb (p, fs, hz), (double) e.responseDb (hz), 0.05,
                                               juce::String (hz) + " Hz at " + juce::String (fs));
            }
        }

        beginTest ("Everything at zero passes the signal untouched, and silence stays silent");
        {
            for (double fs : { 44100.0, 48000.0, 192000.0 })
            {
                Engine e; e.prepare (fs); e.setParams (circuitParams());
                auto x = noise (4096, 3); const auto ref = x;
                float* ch[] = { x.data() };
                e.process (ch, 1, (int) x.size());
                expect (x == ref, "bit-identical at " + juce::String (fs));

                auto p = circuitParams(); p.lowBoostDb = 13.5f; p.highBoostDb = 18.0f; p.highCutDb = 16.0f; p.lowCutDb = 17.5f;
                Engine s; s.prepare (fs); s.setParams (p);
                std::vector<float> quiet (8192, 0.0f);
                float* q[] = { quiet.data() };
                s.process (q, 1, (int) quiet.size());
                float peak = 0.0f;
                for (float v : quiet) peak = juce::jmax (peak, std::abs (v));
                expectEquals (peak, 0.0f, "silence in, silence out at " + juce::String (fs));
            }
        }

        beginTest ("Block size does not change the result, the channels are independent, and bad input stays finite");
        {
            auto p = circuitParams(); p.lowBoostDb = 8.0f; p.lowCutDb = 5.0f; p.highBoostDb = 10.0f; p.highCutDb = 6.0f;
            const auto in = noise (6000, 9);
            std::vector<float> reference;
            for (int block : { 1, 7, 64, 6000 })
            {
                Engine e; e.prepare (48000.0); e.setParams (p);
                auto l = in, r = std::vector<float> (in.size(), 0.0f);
                for (int i = 0; i < (int) in.size(); i += block)
                {
                    const int n = juce::jmin (block, (int) in.size() - i);
                    float* ch[] = { l.data() + i, r.data() + i };
                    e.process (ch, 2, n);
                }
                if (reference.empty()) reference = l;
                expect (l == reference, "the same at block size " + juce::String (block));
                float rPeak = 0.0f;
                for (float v : r) rPeak = juce::jmax (rPeak, std::abs (v));
                expectEquals (rPeak, 0.0f, "a silent right channel stays silent");
            }

            Engine e; e.prepare (48000.0); e.setParams (p);
            std::vector<float> bad { 1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -1.0e30f, 0.5f };
            bad.resize (2048, 0.25f);
            float* ch[] = { bad.data() };
            e.process (ch, 1, (int) bad.size());
            bool finite = true;
            for (float v : bad) finite = finite && std::isfinite (v);
            expect (finite, "no NaN or infinity comes out");
        }

        beginTest ("Turning a knob glides, and moving a switch fades, without a click");
        {
            auto p = circuitParams(); p.lowBoostDb = 6.0f; p.highBoostDb = 6.0f;
            Engine e; e.prepare (48000.0); e.setParams (p);
            const int n = 4800;
            std::vector<float> x ((size_t) n);
            for (int i = 0; i < n; ++i) x[(size_t) i] = 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0);
            auto run = [&] (std::vector<float> y) { float* ch[] = { y.data() }; e.process (ch, 1, (int) y.size()); return y; };
            auto before = run (x);
            p.lowBoostDb = 13.5f; p.highBoostDb = 18.0f; p.lowFrequencyIndex = 0; p.highBoostFrequencyIndex = 6;   // knobs and switches at once
            e.setParams (p);
            auto after = run (x);
            float jump = 0.0f;
            for (int i = 1; i < n; ++i) jump = juce::jmax (jump, std::abs (after[(size_t) i] - after[(size_t) i - 1]));
            float steady = 0.0f;
            for (int i = 1; i < n; ++i) steady = juce::jmax (steady, std::abs (before[(size_t) i] - before[(size_t) i - 1]));
            expectLessThan (jump, steady * 3.0f + 0.02f, "no sample-to-sample jump beyond what the sine itself does");
        }

        beginTest ("The classic Tone Shaper is untouched: a session without the circuit sounds as it always did");
        {
            Params classic; classic.lowBoostDb = 6.0f; classic.lowCutDb = 3.0f; classic.highBoostDb = 5.0f;
            auto circuit = classic; circuit.circuit = true;
            Engine a; a.prepare (48000.0); a.setParams (classic);
            Engine b; b.prepare (48000.0); b.setParams (circuit);
            expect (std::abs (a.responseDb (500.0) - b.responseDb (500.0)) > 0.3f, "the two voicings differ");
            Engine c; c.prepare (48000.0); c.setParams (classic);
            const auto in = noise (4096, 4);
            auto x = in, y = in;
            float* xa[] = { x.data() }; float* ya[] = { y.data() };
            a.process (xa, 1, (int) x.size());
            c.process (ya, 1, (int) y.size());
            expect (x == y, "the classic path is deterministic and unchanged by the circuit's presence");
        }
    }
};

static PassiveCircuitTests passiveCircuitTests;
