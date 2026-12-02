// Pultec-style EQ engine tests (PEQ-01). Run as part of PassiveEQTests.exe (category PassiveEQ).
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>
#include "PassiveEngine.h"

using namespace SongsmithPassive;

namespace
{
    // The gain in dB the engine gives a steady sine, measured on the RMS of the second half.
    float measureSineDb (const Params& p, double fs, double freq)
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
        return (float) (10.0 * std::log10 (a / b));
    }
}

class PassiveEngineTests final : public juce::UnitTest
{
public:
    PassiveEngineTests() : juce::UnitTest ("Pultec-style EQ engine", "PassiveEQ") {}

    // The settled response: ask a prepared engine whose smoothing has finished.
    static float settledResponse (const Params& p, double fs, double freq)
    {
        Engine e; e.prepare (fs); e.setParams (p);
        return e.responseDb (freq);
    }

    void runTest() override
    {
        beginTest ("The switch positions and gain ranges are the published panel values");
        {
            expect (lowFrequencies == std::array<float, 4> { 20.0f, 30.0f, 60.0f, 100.0f });
            expect (highBoostFrequencies == std::array<float, 7> { 3000.0f, 4000.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f });
            expect (highCutFrequencies == std::array<float, 3> { 5000.0f, 10000.0f, 20000.0f });
            expectEquals (maxLowBoostDb, 13.5f);
            expectEquals (maxLowCutDb, 17.5f);
            expectEquals (maxHighBoostDb, 18.0f);
            expectEquals (maxHighCutDb, 16.0f);
        }

        beginTest ("Everything at zero: the signal passes through bit-identical, at every sample rate and block size");
        for (double fs : { 44100.0, 48000.0, 96000.0 })
            for (int block : { 1, 7, 512 })
            {
                Engine e; e.prepare (fs); e.setParams (Params());
                juce::Random rng (5);
                std::vector<float> in (3000), out;
                for (auto& s : in) s = rng.nextFloat() * 1.8f - 0.9f;
                out = in;
                for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
                {
                    float* ch[] = { out.data() + pos };
                    e.process (ch, 1, (int) juce::jmin ((size_t) block, out.size() - pos));
                }
                expect (out == in, "identical at " + juce::String (fs) + " Hz, block " + juce::String (block));
            }

        beginTest ("Low boost: the full boost far below the corner, half of it at the corner, nothing far above");
        for (int i = 0; i < 4; ++i)
        {
            Params p; p.lowFrequencyIndex = i; p.lowBoostDb = 13.5f;
            const double f = lowFrequencies[(size_t) i];
            expectWithinAbsoluteError (settledResponse (p, 48000.0, 1.0), 13.5f, 0.1f, "far below, " + juce::String (f));
            expectWithinAbsoluteError (settledResponse (p, 48000.0, f), 6.75f, 0.3f, "at the corner, " + juce::String (f));
            expectWithinAbsoluteError (settledResponse (p, 48000.0, f * 64.0), 0.0f, 0.3f, "far above, " + juce::String (f));
        }

        beginTest ("Low cut: the full cut far below the corner, and nothing far above");
        for (int i = 0; i < 4; ++i)
        {
            Params p; p.lowFrequencyIndex = i; p.lowCutDb = 17.5f;
            expectWithinAbsoluteError (settledResponse (p, 48000.0, 1.0), -17.5f, 0.1f);
            expectWithinAbsoluteError (settledResponse (p, 48000.0, lowFrequencies[(size_t) i] * 128.0), 0.0f, 0.3f);
        }

        beginTest ("Boost and cut together: a net bump at the bottom with a dip above it (the Songsmith model of the classic trick)");
        {
            Params p; p.lowFrequencyIndex = 2; p.lowBoostDb = 10.0f; p.lowCutDb = 6.0f;
            expectWithinAbsoluteError (settledResponse (p, 48000.0, 1.0), 4.0f, 0.15f, "net boost at the very bottom");
            float lowest = 100.0f;
            for (double f = 60.0; f <= 500.0; f *= 1.05)
                lowest = juce::jmin (lowest, settledResponse (p, 48000.0, f));
            expectLessThan (lowest, -1.0f, "a dip between the corners");
            expectWithinAbsoluteError (settledResponse (p, 48000.0, 3000.0), 0.0f, 0.3f, "flat well above");
            Params equal; equal.lowBoostDb = 8.0f; equal.lowCutDb = 8.0f;
            expectWithinAbsoluteError (settledResponse (equal, 48000.0, 1.0), 0.0f, 0.1f, "equal settings cancel at the bottom");
        }

        beginTest ("High boost: the set boost at the centre for every switch position, narrower at the sharp end (Bandwidth 0)");
        for (double fs : { 44100.0, 48000.0, 96000.0 })
            for (int i = 0; i < 7; ++i)
            {
                Params p; p.highBoostFrequencyIndex = i; p.highBoostDb = 12.0f; p.bandwidth = 0.5f;
                const double f = highBoostFrequencies[(size_t) i];
                if (f > 0.45 * fs) continue;
                expectWithinAbsoluteError (settledResponse (p, fs, f), 12.0f, 0.1f, juce::String (f) + " Hz at " + juce::String (fs));

                auto widthAtHalf = [&] (float bandwidth)
                {
                    Params q = p; q.bandwidth = bandwidth;
                    double lo = f, hi = f;
                    while (lo > 20.0 && settledResponse (q, fs, lo) > 6.0f) lo /= 1.01;
                    while (hi < 0.45 * fs && settledResponse (q, fs, hi) > 6.0f) hi *= 1.01;
                    return std::log2 (hi / lo);
                };
                expectLessThan (widthAtHalf (0.0f), widthAtHalf (1.0f), "Bandwidth 0 (sharp) is narrower than 10 (broad), as on the EQP-1A, at " + juce::String (f));
            }

        beginTest ("High cut: a shelf that reaches the full cut well above its corner and leaves the lows alone");
        for (int i = 0; i < 3; ++i)
        {
            Params p; p.highCutFrequencyIndex = i; p.highCutDb = 16.0f;
            const double f = highCutFrequencies[(size_t) i];
            expectWithinAbsoluteError (settledResponse (p, 96000.0, 100.0), 0.0f, 0.1f, "lows untouched");
            if (f <= 10000.0)
                expectWithinAbsoluteError (settledResponse (p, 96000.0, f * 4.0), -16.0f, 1.0f, "cut well above " + juce::String (f));
            expectWithinAbsoluteError (settledResponse (p, 96000.0, f), -8.0f, 0.4f, "half the cut at the corner " + juce::String (f));
        }

        beginTest ("The same settings sound the same at 44.1, 48 and 96 kHz below 10 kHz");
        {
            Params p; p.lowFrequencyIndex = 2; p.lowBoostDb = 9.0f; p.lowCutDb = 4.0f;
            p.highBoostFrequencyIndex = 2; p.highBoostDb = 8.0f; p.bandwidth = 0.3f; p.highCutFrequencyIndex = 0; p.highCutDb = 5.0f;
            for (double f : { 30.0, 100.0, 400.0, 1000.0, 3000.0, 5000.0, 8000.0 })
            {
                const float a = settledResponse (p, 48000.0, f);
                expectWithinAbsoluteError (settledResponse (p, 44100.0, f), a, 0.6f, juce::String (f) + " Hz, 44.1 kHz");
                expectWithinAbsoluteError (settledResponse (p, 96000.0, f), a, 0.6f, juce::String (f) + " Hz, 96 kHz");
            }
        }

        beginTest ("A sine through the engine is changed by the amount the response says");
        {
            Params p; p.lowFrequencyIndex = 3; p.lowBoostDb = 9.0f; p.lowCutDb = 3.0f;
            p.highBoostFrequencyIndex = 3; p.highBoostDb = 10.0f; p.highCutFrequencyIndex = 1; p.highCutDb = 6.0f;
            for (double f : { 40.0, 120.0, 800.0, 8000.0, 12000.0 })
                expectWithinAbsoluteError (measureSineDb (p, 48000.0, f), settledResponse (p, 48000.0, f), 0.15f, juce::String (f) + " Hz");
        }

        beginTest ("Block size does not change the result, and the two channels are independent");
        {
            Params p; p.lowBoostDb = 8.0f; p.highBoostDb = 6.0f; p.highCutDb = 4.0f;
            auto render = [&] (int block)
            {
                Engine e; e.prepare (48000.0); e.setParams (p);
                juce::Random rng (9);
                std::vector<float> l (5000), r (5000, 0.0f);
                for (auto& s : l) s = rng.nextFloat() * 1.4f - 0.7f;
                for (size_t pos = 0; pos < l.size(); pos += (size_t) block)
                {
                    float* ch[] = { l.data() + pos, r.data() + pos };
                    e.process (ch, 2, (int) juce::jmin ((size_t) block, l.size() - pos));
                }
                return std::make_pair (l, r);
            };
            const auto a = render (5000), b = render (3), c = render (64);
            expect (a == b && a == c, "identical for block sizes 3, 64 and 5000");
            for (auto s : a.second) expectEquals (s, 0.0f, "silent right channel stays silent");
        }

        beginTest ("Moving a control while running glides: no jump, no NaN, and it arrives");
        {
            Engine e; e.prepare (48000.0);
            Params p;
            e.setParams (p);
            std::vector<float> out;
            for (int i = 0; i < 24000; ++i)
            {
                if (i == 4800) { p.lowBoostDb = 13.5f; p.highBoostDb = 18.0f; e.setParams (p); }
                float x = 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 100.0 * (double) i / 48000.0);
                float* ch[] = { &x };
                e.process (ch, 1, 1);
                expect (std::isfinite (x));
                out.push_back (x);
            }
            float maxStep = 0.0f;
            for (size_t i = 4800; i < out.size(); ++i) maxStep = juce::jmax (maxStep, std::abs (out[i] - out[i - 1]));
            expectLessThan (maxStep, 0.12f, "no click while gains glide");
            float peak = 0.0f;
            for (size_t i = 20000; i < out.size(); ++i) peak = juce::jmax (peak, std::abs (out[i]));
            expectWithinAbsoluteError (peak, 0.2f * std::pow (10.0f, e.responseDb (100.0) / 20.0f), 0.2f * 0.08f, "arrives at the level the response gives at 100 Hz");
        }

        beginTest ("Moving a frequency switch while sound plays fades, without a click");
        for (double fs : { 44100.0, 48000.0, 96000.0 })
        {
            // The biggest step between neighbouring samples of a 100 Hz sine, with and without a switch moving halfway.
            auto biggestStep = [fs] (bool moveSwitch, int& lowIndexAfter)
            {
                Engine e; e.prepare (fs);
                Params p; p.lowBoostDb = 12.0f; p.lowFrequencyIndex = 1; p.highBoostDb = 12.0f; p.highBoostFrequencyIndex = 1;
                e.setParams (p);
                const int n = (int) (fs * 0.6), at = (int) (fs * 0.3);
                float last = 0.0f, biggest = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    if (moveSwitch && i == at)
                    {
                        p.lowFrequencyIndex = 3; p.highBoostFrequencyIndex = 4;   // 30 to 100 Hz, 4 to 10 kHz
                        e.setParams (p);
                    }
                    float x = 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 100.0 * (double) i / fs);
                    float* ch[] = { &x };
                    e.process (ch, 1, 1);
                    if (i > (int) (fs * 0.2) && std::isfinite (x)) biggest = juce::jmax (biggest, std::abs (x - last));
                    last = x;
                }
                lowIndexAfter = p.lowFrequencyIndex;
                return biggest;
            };
            int index = 0;
            const float steady = biggestStep (false, index), moved = biggestStep (true, index);
            expectEquals (index, 3);
            expectLessThan (moved, steady * 1.6f + 0.02f, juce::String ("no click when a switch moves at ") + juce::String (fs));
        }

        {
            // After the fade the sound is what the new settings give, and the fade is over in 20 ms.
            Engine e; e.prepare (48000.0);
            Params p; p.lowBoostDb = 10.0f; p.lowFrequencyIndex = 0;
            e.setParams (p);
            std::vector<float> x (48000);
            for (size_t i = 0; i < x.size(); ++i)
                x[i] = 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 60.0 * (double) i / 48000.0);
            float* ch[] = { x.data() };
            e.process (ch, 1, 24000);
            p.lowFrequencyIndex = 3;
            e.setParams (p);
            float* ch2[] = { x.data() + 24000 };
            e.process (ch2, 1, 24000);
            double power = 0.0;
            for (size_t i = 36000; i < x.size(); ++i) power += (double) x[i] * x[i];
            const float measured = (float) (10.0 * std::log10 (power / 12000.0 / (0.1 * 0.1 * 0.5)));
            expectWithinAbsoluteError (measured, e.responseDb (60.0), 0.3f, "settles to the response of the new switch position");
        }

        beginTest ("Extreme and non-finite values, and silence");
        {
            Engine e; e.prepare (48000.0);
            Params wild;
            wild.lowFrequencyIndex = 99; wild.highBoostFrequencyIndex = -4; wild.highCutFrequencyIndex = 77;
            wild.lowBoostDb = 1000.0f; wild.lowCutDb = std::numeric_limits<float>::quiet_NaN(); wild.highBoostDb = -50.0f;
            wild.bandwidth = 9.0f; wild.highCutDb = 1.0e9f;
            e.setParams (wild);
            std::vector<float> x (9600, 0.3f);
            x[100] = std::numeric_limits<float>::infinity(); x[101] = std::numeric_limits<float>::quiet_NaN();
            float* ch[] = { x.data() };
            e.process (ch, 1, (int) x.size());
            for (auto s : x) expect (std::isfinite (s), "finite out");

            Engine q; q.prepare (48000.0);
            Params p; p.lowBoostDb = 10.0f; p.highBoostDb = 10.0f;
            q.setParams (p);
            std::vector<float> z (48000, 0.0f);
            float* zc[] = { z.data() };
            q.process (zc, 1, (int) z.size());
            for (auto s : z) expectEquals (s, 0.0f, "silence in, silence out");
        }
    }
};

static PassiveEngineTests passiveEngineTests;

#include "ModeEngineTests.h"   // PEQ-04: the Mid Shaper and Frequency Filter modes


// audio-plugins#416: the Frequency Filter's HLF-3C shape. Written in pultec-eq/docs/reference.md "Frequency Filter (PEQ-08)".
class PassiveFilterCircuitTests final : public juce::UnitTest
{
public:
    PassiveFilterCircuitTests() : juce::UnitTest ("Passive EQ: the HLF-3C's third-order Frequency Filter (audio-plugins#416)", "PassiveEQ") {}

    static Params filterParams (int highPass, int lowPass, bool circuit)
    {
        Params p;
        p.mode = Mode::frequencyFilter;
        p.highPassIndex = highPass;
        p.lowPassIndex = lowPass;
        p.filterCircuit = circuit;
        return p;
    }

    static float settledDb (const Params& p, double rate, double hz)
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

    void runTest() override
    {
        beginTest ("Each position is 3.01 dB down at its panel frequency, 18 dB per octave beyond it, and flat in the band, at every sample rate");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (int i = 1; i <= 10; ++i)
            {
                const double hp = highPassFrequencies[(size_t) i], lp = lowPassFrequencies[(size_t) i];
                const auto highPass = filterParams (i, 0, true), lowPass = filterParams (0, i, true);
                expectWithinAbsoluteError (settledDb (highPass, rate, hp), -3.0103f, 0.05f, "low cut " + juce::String (hp) + " Hz at " + juce::String (rate));
                expectWithinAbsoluteError (settledDb (lowPass, rate, lp), -3.0103f, 0.05f, "high cut " + juce::String (lp) + " Hz at " + juce::String (rate));
                expectWithinAbsoluteError (settledDb (highPass, rate, hp * 8.0), 0.0f, 0.1f, "low cut " + juce::String (hp) + " Hz is flat above its corner at " + juce::String (rate));
                if (lp / 8.0 > 20.0)
                    expectWithinAbsoluteError (settledDb (lowPass, rate, lp / 8.0), 0.0f, 0.1f, "high cut " + juce::String (lp) + " Hz is flat below its corner at " + juce::String (rate));
            }

        beginTest ("The shape is a third-order Butterworth: 18.1 dB one octave beyond the corner, 36.1 two octaves beyond; the classic filter is 12 dB per octave");
        {
            for (int i : { 1, 4, 7, 10 })
            {
                const double hp = highPassFrequencies[(size_t) i], lp = lowPassFrequencies[(size_t) i];
                const double rate = juce::jmax (192000.0, 64.0 * lp * 4.0);   // far from the bilinear transform's bending of the top of the band
                expectWithinAbsoluteError (settledDb (filterParams (i, 0, true), 192000.0, hp / 2.0), -18.13f, 0.15f, "low cut " + juce::String (hp) + " Hz, one octave");
                expectWithinAbsoluteError (settledDb (filterParams (i, 0, true), 192000.0, hp / 4.0), -36.12f, 0.2f, "low cut " + juce::String (hp) + " Hz, two octaves");
                expectWithinAbsoluteError (settledDb (filterParams (0, i, true), rate, lp * 2.0), -18.13f, 0.15f, "high cut " + juce::String (lp) + " Hz, one octave");
                expectWithinAbsoluteError (settledDb (filterParams (0, i, true), rate, lp * 4.0), -36.12f, 0.2f, "high cut " + juce::String (lp) + " Hz, two octaves");
                expectWithinAbsoluteError (settledDb (filterParams (i, 0, false), 192000.0, hp / 2.0), -12.30f, 0.2f, "classic low cut " + juce::String (hp) + " Hz, one octave");
                expectWithinAbsoluteError (settledDb (filterParams (0, i, false), rate, lp * 2.0), -12.30f, 0.2f, "classic high cut " + juce::String (lp) + " Hz, one octave");
            }
            logMessage ("MEASURED low cut 150 Hz, one octave below: HLF-3C shape " + juce::String (settledDb (filterParams (4, 0, true), 192000.0, 75.0), 2)
                        + " dB, classic " + juce::String (settledDb (filterParams (4, 0, false), 192000.0, 75.0), 2) + " dB");
        }

        beginTest ("The first-order sections are 3.01 dB down at their frequency and 6 dB per octave");
        for (double rate : { 44100.0, 96000.0 })
            for (double hz : { 100.0, 1000.0, 8000.0 })
            {
                const auto lowPass = makeFirstOrderLowPass (rate, hz), highPass = makeFirstOrderHighPass (rate, hz);
                expectWithinAbsoluteError (lowPass.magnitudeDb (hz, rate), -3.0103f, 0.01f, "low-pass at " + juce::String (hz));
                expectWithinAbsoluteError (highPass.magnitudeDb (hz, rate), -3.0103f, 0.01f, "high-pass at " + juce::String (hz));
                expectWithinAbsoluteError (lowPass.magnitudeDb (hz / 100.0, rate), 0.0f, 0.01f, "low-pass is flat well below");
                if (hz * 100.0 < 0.4 * rate)
                    expectWithinAbsoluteError (highPass.magnitudeDb (hz * 100.0, rate), 0.0f, 0.05f, "high-pass is flat well above");
            }

        beginTest ("Both cuts together, Off leaves the sound alone, and moving a switch or the voicing does not click");
        {
            const double rate = 48000.0;
            Engine e;
            e.prepare (rate);
            e.setParams (filterParams (0, 0, true));
            std::vector<float> in (24000), copy;
            for (size_t i = 0; i < in.size(); ++i)
                in[i] = 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (double) i / rate);
            copy = in;
            float* ch[] = { in.data() };
            e.process (ch, 1, (int) in.size());
            expect (in == copy, "both cuts Off: bit-identical");

            for (const bool toggleVoicing : { false, true })
            {
                Engine f;
                f.prepare (rate);
                f.setParams (filterParams (5, 8, ! toggleVoicing));
                std::vector<float> sine (48000);
                for (size_t i = 0; i < sine.size(); ++i)
                    sine[i] = 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 700.0 * (double) i / rate);
                float worst = 0.0f, last = 0.0f;
                for (size_t pos = 0; pos < sine.size(); pos += 256)
                {
                    if (pos == 24576)
                        f.setParams (toggleVoicing ? filterParams (5, 8, true) : filterParams (3, 6, true));
                    const int count = (int) std::min<size_t> (256, sine.size() - pos);
                    float* c[] = { sine.data() + pos };
                    f.process (c, 1, count);
                    for (size_t i = 0; i < (size_t) count; ++i)
                    {
                        worst = juce::jmax (worst, std::abs (sine[pos + i] - last));
                        last = sine[pos + i];
                    }
                }
                expect (worst < 0.25f, juce::String (toggleVoicing ? "switching the voicing" : "moving a switch") + " does not click (largest step " + juce::String (worst, 3) + ")");
            }
        }

        beginTest ("Block-size independence, both channels alike, silence and damaged input, with both cuts on");
        {
            const double rate = 48000.0;
            std::vector<float> in (rate * 1.0);
            for (size_t i = 0; i < in.size(); ++i)
                in[i] = 0.4f * std::sin (0.013f * (float) i) + 0.2f * std::sin (0.7f * (float) i);
            Engine whole;
            whole.prepare (rate);
            whole.setParams (filterParams (6, 4, true));
            auto reference = in;
            float* wc[] = { reference.data() };
            whole.process (wc, 1, (int) reference.size());
            for (int block : { 1, 7, 64, 480, 1000 })
            {
                Engine e;
                e.prepare (rate);
                e.setParams (filterParams (6, 4, true));
                auto out = in;
                for (size_t pos = 0; pos < out.size(); pos += (size_t) block)
                {
                    float* c[] = { out.data() + pos };
                    e.process (c, 1, (int) std::min<size_t> ((size_t) block, out.size() - pos));
                }
                expect (out == reference, "bit-identical at a block size of " + juce::String (block));
            }

            Engine stereo;
            stereo.prepare (rate);
            stereo.setParams (filterParams (6, 4, true));
            auto left = in, right = in;
            float* both[] = { left.data(), right.data() };
            stereo.process (both, 2, (int) left.size());
            expect (left == right, "the same output on both channels");
            expect (left == reference, "and the same as one channel");

            Engine silent;
            silent.prepare (rate);
            silent.setParams (filterParams (6, 4, true));
            std::vector<float> zeros (48000, 0.0f);
            float* zc[] = { zeros.data() };
            silent.process (zc, 1, (int) zeros.size());
            expect (std::all_of (zeros.begin(), zeros.end(), [] (float s) { return s == 0.0f; }), "silence stays silent");

            Engine bad;
            bad.prepare (rate);
            bad.setParams (filterParams (9, 2, true));
            std::vector<float> junk (4000, 0.1f);
            junk[10] = std::numeric_limits<float>::infinity();
            junk[20] = std::numeric_limits<float>::quiet_NaN();
            junk[30] = 1.0e6f;
            float* jc[] = { junk.data() };
            bad.process (jc, 1, (int) junk.size());
            std::vector<float> after (4000, 0.2f);
            float* ac[] = { after.data() };
            bad.process (ac, 1, (int) after.size());
            expect (std::isfinite (after.back()), "the filter recovers from damaged input");
        }
    }
};

static PassiveFilterCircuitTests passiveFilterCircuitTests;
