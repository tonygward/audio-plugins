// Songsmith Bus Compressor test runner: the plugin (identity, parameters, state, bypass, presets, editor)
// and the shared Songsmith checks. The engine is tested in EngineTests.cpp.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <functional>
#include <random>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../../shared/Tests/SongsmithPresetMenuTests.h"
#include "../../shared/Tests/SongsmithControlSheet.h"
#include "../../shared/Tests/SongsmithUITests.h"
#include "../../shared/Tests/SongsmithLevelProfileTests.h"
#include "../../shared/Tests/SongsmithHeaderTests.h"
#include "../../shared/Tests/SongsmithDiagnosticsTests.h"
#include "../../shared/Tests/SongsmithMeterColumnTests.h"
#include "../../shared/Tests/SongsmithGuidanceTests.h"
#include "../../shared/Tests/SongsmithUpdateTests.h"
#include "../../shared/Tests/SongsmithBeforeAfterTests.h"
#include "../../shared/Tests/SongsmithKnobTests.h"
#include "SongsmithWording.h"

namespace
{
    void setParam (SongsmithBusCompressorProcessor& p, const char* id, float value)
    {
        auto* rp = p.apvts.getParameter (id);
        jassert (rp != nullptr);
        rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    }

    float getParam (const SongsmithBusCompressorProcessor& p, const char* id)
    {
        return p.apvts.getRawParameterValue (id)->load();
    }

    std::vector<float> noise (int n, float amp, unsigned seed)
    {
        std::mt19937 rng (seed);
        std::uniform_real_distribution<float> dist (-amp, amp);
        std::vector<float> v ((size_t) n);
        for (auto& s : v)
            s = dist (rng);
        return v;
    }

    void prepare (SongsmithBusCompressorProcessor& p, double fs, int block, int numChannels = 2)
    {
        const auto set = numChannels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (set);
        layout.outputBuses.add (set);
        p.setBusesLayout (layout);
        p.setRateAndBufferSizeDetails (fs, block);
        p.prepareToPlay (fs, block);
    }

    // Runs 'in' (one vector per channel) through the processor in blocks of 'block' samples.
    std::vector<std::vector<float>> run (SongsmithBusCompressorProcessor& p, std::vector<std::vector<float>> in, int block)
    {
        const int channels = (int) in.size(), total = (int) in[0].size();
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = std::min (block, total - pos);
            juce::AudioBuffer<float> buffer (channels, n);
            for (int c = 0; c < channels; ++c)
                buffer.copyFrom (c, 0, in[(size_t) c].data() + pos, n);
            p.processBlock (buffer, midi);
            for (int c = 0; c < channels; ++c)
                std::copy (buffer.getReadPointer (c), buffer.getReadPointer (c) + n, in[(size_t) c].begin() + pos);
        }
        return in;
    }

    float rms (const std::vector<float>& v, size_t from = 0)
    {
        double sum = 0.0;
        for (size_t i = from; i < v.size(); ++i)
            sum += (double) v[i] * v[i];
        return (float) std::sqrt (sum / (double) (v.size() - from));
    }

    juce::MemoryBlock stateOf (SongsmithBusCompressorProcessor& p)
    {
        juce::MemoryBlock block;
        p.getStateInformation (block);
        return block;
    }
}

//==============================================================================
class BusCompressorPluginTests final : public juce::UnitTest
{
public:
    BusCompressorPluginTests() : juce::UnitTest ("Songsmith Bus Compressor plugin", "BusCompressor") {}

    void runTest() override
    {
        beginTest ("Output Trim and Auto Gain (songsmithstudio#16): neutral by default, an older session loads neutral, the trim is exact, and Auto Gain lifts a heavily compressed sound");
        {
            const double fs = 48000.0;
            const auto in = noise (48000 * 6, 0.5f, 31);
            auto rms = [] (const std::vector<float>& v, size_t from)
            {
                double sum = 0.0;
                for (size_t i = from; i < v.size(); ++i)
                    sum += (double) v[i] * v[i];
                return std::sqrt (sum / (double) (v.size() - from));
            };

            SongsmithBusCompressorProcessor base;
            expectWithinAbsoluteError (getParam (base, BusComp::outputTrimId), 0.0f, 1.0e-4f, "Output Trim starts at 0 dB");
            expect (getParam (base, BusComp::autoGainId) < 0.5f, "Auto Gain starts off");
            expect (base.apvts.getParameter (BusComp::outputTrimId)->getVersionHint() == 2 && base.apvts.getParameter (BusComp::autoGainId)->getVersionHint() == 2, "both are version 2");
            expectGreaterOrEqual (SongsmithBusCompressorProcessor::stateVersion, 2);   // 3 since audio-plugins#393 (Dither and Oversampling)
            setParam (base, BusComp::thresholdId, -10.0f);
            setParam (base, BusComp::ratioId, 2.0f);
            base.circuitAutoRelease = false;   // audio-plugins#410: an older session keeps the earlier Auto release, so compare like with like
            prepare (base, fs, 512);
            const auto plain = run (base, { in, in }, 512)[0];

            // A session saved before these controls (version 1, neither parameter in it) opens neutral and sounds exactly the same.
            auto old = base.createState();
            for (int i = old.getNumChildren() - 1; i >= 0; --i)
            {
                const auto id = old.getChild (i).getProperty ("id").toString();
                if (id == BusComp::outputTrimId || id == BusComp::autoGainId)
                    old.removeChild (i, nullptr);
            }
            old.setProperty ("stateVersion", 1, nullptr);
            SongsmithBusCompressorProcessor older;
            older.restoreFromValueTree (old);
            expectWithinAbsoluteError (getParam (older, BusComp::outputTrimId), 0.0f, 1.0e-4f, "an older session opens at 0 dB");
            expect (getParam (older, BusComp::autoGainId) < 0.5f, "and with Auto Gain off");
            prepare (older, fs, 512);
            expect (run (older, { in, in }, 512)[0] == plain, "and sounds exactly the same, bit for bit");

            // The trim is an exact gain after the compressor, and separate from Make-up Gain.
            SongsmithBusCompressorProcessor trimmed;
            trimmed.restoreFromValueTree (base.createState());
            setParam (trimmed, BusComp::outputTrimId, -6.0f);
            prepare (trimmed, fs, 512);
            const auto quieter = run (trimmed, { in, in }, 512)[0];
            expectWithinAbsoluteError ((float) (rms (quieter, 0) / rms (plain, 0)), juce::Decibels::decibelsToGain (-6.0f), 0.002f, "minus 6 dB of Output Trim is minus 6 dB");
            expectWithinAbsoluteError (getParam (trimmed, BusComp::makeupId), getParam (base, BusComp::makeupId), 1.0e-6f, "Make-up Gain is not touched");

            // Auto Gain: a heavily compressed sound comes back towards the loudness that went in.
            SongsmithBusCompressorProcessor lifted;
            lifted.restoreFromValueTree (base.createState());
            setParam (lifted, BusComp::autoGainId, 1.0f);
            prepare (lifted, fs, 512);
            const auto matched = run (lifted, { in, in }, 512)[0];
            const size_t tail = (size_t) (fs * 4);
            const double gainDb = 20.0 * std::log10 (rms (matched, tail) / rms (plain, tail));
            expectGreaterThan (gainDb, 1.0, "Auto Gain brings the compressed sound back up");
            expectLessThan (gainDb, 12.01, "by at most 12 dB");
            expectGreaterThan (lifted.getAutoGainAppliedDb(), 1.0f, "and the editor can read what it is adding");
        }

        beginTest ("audio-plugins#410: new sessions use the console's Auto release network; sessions saved before version 4 keep the earlier Auto release they were mixed with");
        {
            const double fs = 48000.0;
            const auto in = noise (96000, 0.4f, 41);
            SongsmithBusCompressorProcessor fresh;
            expect (fresh.circuitAutoRelease.load(), "a new instance uses the network");
            expect (fresh.getEngineParams().autoCircuit);
            const auto saved = fresh.createState();
            expectEquals ((int) saved.getProperty ("stateVersion"), 4);
            expectEquals (saved.getProperty ("autoReleaseVoicing").toString(), juce::String ("circuit"));

            // A version 3 session (no voicing saved): the earlier Auto release, bit for bit as it sounded.
            auto v3 = saved.createCopy();
            v3.setProperty ("stateVersion", 3, nullptr);
            v3.removeProperty ("autoReleaseVoicing", nullptr);
            SongsmithBusCompressorProcessor old, classic, circuit;
            old.restoreFromValueTree (v3);
            expect (! old.circuitAutoRelease.load(), "version 3 loads with the earlier Auto release");
            classic.circuitAutoRelease = false;
            for (auto* p : { &old, &classic, &circuit })
            {
                setParam (*p, BusComp::thresholdId, -6.0f);
                setParam (*p, BusComp::releaseId, 4.0f);   // Auto
                prepare (*p, fs, 512);
            }
            const auto heard = run (old, { in, in }, 512)[0];
            expect (heard == run (classic, { in, in }, 512)[0], "bit-identical to the earlier Auto release");
            expect (heard != run (circuit, { in, in }, 512)[0], "and different from the network");

            // A fixed release is the same in both voicings.
            for (auto* p : { &classic, &circuit })
            {
                setParam (*p, BusComp::releaseId, 2.0f);
                prepare (*p, fs, 512);
            }
            expect (run (classic, { in, in }, 512)[0] == run (circuit, { in, in }, 512)[0], "a fixed release does not depend on the voicing");

            // Version 4 keeps whichever was saved, through the host's saved-state path.
            for (const bool useCircuit : { false, true })
            {
                SongsmithBusCompressorProcessor a;
                a.circuitAutoRelease = useCircuit;
                juce::MemoryBlock block;
                a.getStateInformation (block);
                SongsmithBusCompressorProcessor b;
                b.circuitAutoRelease = ! useCircuit;
                b.setStateInformation (block.getData(), (int) block.getSize());
                expect (b.circuitAutoRelease.load() == useCircuit, useCircuit ? "the network comes back" : "the earlier Auto comes back");
            }
            expectEquals (old.createState().getProperty ("autoReleaseVoicing").toString(), juce::String ("classic"), "an old session saved again keeps the earlier Auto release");
        }

        beginTest ("Identity: the product name and the codes hosts store sessions under never change");
        {
            expectEquals (juce::String (JucePlugin_Name), juce::String ("Songsmith Bus Compressor"));
            expectEquals (juce::String (JucePlugin_Manufacturer), juce::String ("Songsmith Studio"));
            expectEquals (juce::String (BUS_MANUFACTURER_CODE), juce::String ("Tnyw"), "shared with the whole family");
            expectEquals (juce::String (BUS_PLUGIN_CODE), juce::String ("Bus1"), "this plugin's own code");
            for (auto* other : { "Eq3b", "Sfc1", "Mxlm", "Cmp1", "Opt1", "Peq1" })
                expect (juce::String (BUS_PLUGIN_CODE) != juce::String (other), juce::String ("differs from ") + other);
        }

        beginTest ("Parameter IDs, ranges and defaults are stable");
        {
            SongsmithBusCompressorProcessor p;
            struct Row { const char* id; float lo, hi, def; const char* name; };
            const Row rows[] = {
                { "threshold", -15.0f, 15.0f, 4.0f, "Threshold" },   // audio-plugins#397: to +15, as published
                { "ratio", 0.0f, 2.0f, 0.0f, "Ratio" },
                { "attack", 0.0f, 5.0f, 4.0f, "Attack" },
                { "release", 0.0f, 4.0f, 4.0f, "Release" },
                { "makeup_gain", 0.0f, 15.0f, 0.0f, "Make-up Gain" },
                { "bypass", 0.0f, 1.0f, 0.0f, "Bypass" },
                { "output_trim", -24.0f, 24.0f, 0.0f, "Output Trim" },   // songsmithstudio#16, version 2
                { "auto_gain", 0.0f, 1.0f, 0.0f, "Auto Gain" },           // songsmithstudio#16, version 2
                { "dither", 0.0f, 2.0f, 0.0f, "Dither" },                 // audio-plugins#393, version 3: Off by default
                { "oversampling", 0.0f, 2.0f, 0.0f, "Oversampling" },     // audio-plugins#393, version 3: Off by default
            };
            expectEquals (p.getParameters().size(), (int) std::size (rows), "ten parameters, no more");
            for (const auto& r : rows)
            {
                auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p.apvts.getParameter (r.id));
                expect (rp != nullptr, juce::String (r.id) + " exists");
                if (rp == nullptr)
                    continue;
                expectEquals (rp->getName (100), juce::String (r.name));
                expectWithinAbsoluteError (rp->getNormalisableRange().start, r.lo, 1.0e-6f);
                expectWithinAbsoluteError (rp->getNormalisableRange().end, r.hi, 1.0e-6f);
                expectWithinAbsoluteError (rp->convertFrom0to1 (rp->getDefaultValue()), r.def, 1.0e-4f);
            }
            expectEquals (BusComp::ratioNames().joinIntoString ("/"), juce::String ("2:1/4:1/10:1"));
            expectEquals (BusComp::attackNames().joinIntoString ("/"), juce::String ("0.1 ms/0.3 ms/1 ms/3 ms/10 ms/30 ms"));
            expectEquals (BusComp::releaseNames().joinIntoString ("/"), juce::String ("0.1 s/0.3 s/0.6 s/1.2 s/Auto"));
            expect (p.getBypassParameter() == p.apvts.getParameter (BusComp::bypassId), "the host's own Bypass is the plugin's Bypass");
        }

        beginTest ("Buses: stereo and mono are supported, nothing else");
        {
            SongsmithBusCompressorProcessor p;
            auto layout = [] (const juce::AudioChannelSet& in, const juce::AudioChannelSet& out)
            {
                juce::AudioProcessor::BusesLayout l;
                l.inputBuses.add (in);
                l.outputBuses.add (out);
                return l;
            };
            expect (p.isBusesLayoutSupported (layout (juce::AudioChannelSet::stereo(), juce::AudioChannelSet::stereo())));
            expect (p.isBusesLayoutSupported (layout (juce::AudioChannelSet::mono(), juce::AudioChannelSet::mono())));
            expect (! p.isBusesLayoutSupported (layout (juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo())));
            expect (! p.isBusesLayoutSupported (layout (juce::AudioChannelSet::create5point1(), juce::AudioChannelSet::create5point1())));
            expectEquals (p.getLatencySamples(), 0, "no latency");
            expectEquals (p.getTailLengthSeconds(), 0.0);
        }

        beginTest ("The sound follows the parameters, including host automation, at any block size");
        {
            const auto signal = noise (96000, 0.5f, 3);
            std::vector<float> reference;
            for (int block : { 64, 480, 4096 })
            {
                SongsmithBusCompressorProcessor p;
                prepare (p, 48000.0, block);
                setParam (p, BusComp::thresholdId, -10.0f);
                setParam (p, BusComp::ratioId, 1.0f);
                setParam (p, BusComp::makeupId, 0.0f);
                const auto out = run (p, { signal, signal }, block);
                expect (rms (out[0], 24000) < 0.85f * rms (signal, 24000), "a low Threshold turns the loud sound down");
                expect (out[0] == out[1], "identical channels stay identical");
                if (reference.empty())
                    reference = out[0];
                else
                    expect (out[0] == reference, "the same result at a block size of " + juce::String (block));
            }

            SongsmithBusCompressorProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, BusComp::thresholdId, 10.0f);
            setParam (p, BusComp::makeupId, 0.0f);
            const auto quietSignal = noise (96000, 0.1f, 4);   // always below the highest Threshold
            const auto off = run (p, { quietSignal, quietSignal }, 480);
            expect (quietSignal == off[0], "below the Threshold, with no Make-up Gain, the sound is untouched");
            setParam (p, BusComp::makeupId, 6.0f);
            p.reset();
            const auto louder = run (p, { quietSignal, quietSignal }, 480);
            expectWithinAbsoluteError (rms (louder[0], 24000) / rms (quietSignal, 24000), std::pow (10.0f, 6.0f / 20.0f), 0.05f, "Make-up Gain adds 6 dB");
        }

        beginTest ("A higher ratio reduces more, and a slower attack lets more of a sudden hit through");
        {
            const auto signal = noise (96000, 0.5f, 5);
            float level[3] {};
            for (int ratio = 0; ratio < 3; ++ratio)
            {
                SongsmithBusCompressorProcessor p;
                prepare (p, 48000.0, 480);
                setParam (p, BusComp::thresholdId, -5.0f);
                setParam (p, BusComp::makeupId, 0.0f);
                setParam (p, BusComp::ratioId, (float) ratio);
                level[ratio] = rms (run (p, { signal, signal }, 480)[0], 24000);
            }
            expect (level[1] < level[0] && level[2] < level[1], "2:1, then 4:1, then 10:1 each turn the sound down more");

            std::vector<float> hit ((size_t) 4800, 0.01f);
            for (size_t i = 2400; i < 2880; ++i)
                hit[i] = 0.9f;
            float peak[2] {};
            int index = 0;
            for (int attack : { 1, 5 })
            {
                SongsmithBusCompressorProcessor p;
                prepare (p, 48000.0, 4800);
                setParam (p, BusComp::thresholdId, -10.0f);
                setParam (p, BusComp::ratioId, 2.0f);
                setParam (p, BusComp::attackId, (float) attack);
                setParam (p, BusComp::makeupId, 0.0f);
                const auto out = run (p, { hit, hit }, 4800);
                peak[index++] = *std::max_element (out[0].begin() + 2400, out[0].begin() + 2880);
            }
            expect (peak[1] > peak[0], "the 30 ms Attack lets more of the first hit through than 1 ms");
        }

        beginTest ("Mono works");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, 48000.0, 480, 1);
            setParam (p, BusComp::thresholdId, -12.0f);
            const auto out = run (p, { noise (48000, 0.5f, 9) }, 480);
            expect (std::all_of (out[0].begin(), out[0].end(), [] (float s) { return std::isfinite (s); }));
        }

        beginTest ("Bypass: the dry sound passes bit-exact, fades in and out without a jump, and never glitches on return");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, BusComp::thresholdId, -12.0f);
            setParam (p, BusComp::makeupId, 10.0f);
            const auto signal = noise (96000, 0.5f, 13);
            setParam (p, BusComp::bypassId, 1.0f);
            auto out = run (p, { signal, signal }, 480);
            expect (std::equal (signal.begin() + 4800, signal.end(), out[0].begin() + 4800), "bit-exact once the short fade is over");

            float biggestStep = 0.0f;
            for (size_t i = 1; i < 4800; ++i)
                biggestStep = std::max (biggestStep, std::abs (out[0][i] - out[0][i - 1] - (signal[i] - signal[i - 1])));
            expect (biggestStep < 2.0f, "no click at the start of the fade");

            setParam (p, BusComp::bypassId, 0.0f);
            out = run (p, { signal, signal }, 480);
            expect (std::all_of (out[0].begin(), out[0].end(), [] (float s) { return std::isfinite (s) && std::abs (s) < 20.0f; }), "returning is clean");
            expect (out[0] != signal, "and the processing is back");
        }

        beginTest ("audio-plugins#393: Dither and Oversampling are Off by default, an older session opens with them off and sounds the same, Dither rounds to 16 or 24 bits");
        {
            const double fs = 48000.0;
            const auto in = noise (48000, 0.3f, 23);
            SongsmithBusCompressorProcessor base;
            expectEquals (SongsmithBusCompressorProcessor::stateVersion, 4);   // 4: audio-plugins#410, the Auto release voicing
            base.circuitAutoRelease = false;   // audio-plugins#410: an older session keeps the earlier Auto release
            for (auto* id : { BusComp::ditherId, BusComp::oversamplingId })
            {
                auto* choice = dynamic_cast<juce::AudioParameterChoice*> (base.apvts.getParameter (id));
                expect (choice != nullptr && choice->getIndex() == 0 && choice->getVersionHint() == 3, juce::String (id) + ": a choice, Off by default, version 3");
            }
            expect (dynamic_cast<juce::AudioParameterChoice*> (base.apvts.getParameter (BusComp::ditherId))->choices == juce::StringArray { "Off", "16-bit", "24-bit" },
                    "Off, 16-bit and 24-bit, as in the Maximiser and Optical Leveller");
            setParam (base, BusComp::thresholdId, -8.0f);
            prepare (base, fs, 512);
            expectEquals (base.getLatencySamples(), 0, "Off adds no delay");
            const auto plain = run (base, { in, in }, 512);

            // A session saved before them (version 2) opens with both off and sounds exactly the same.
            auto old = base.createState();
            for (int i = old.getNumChildren() - 1; i >= 0; --i)
            {
                const auto id = old.getChild (i).getProperty ("id").toString();
                if (id == BusComp::ditherId || id == BusComp::oversamplingId)
                    old.removeChild (i, nullptr);
            }
            old.setProperty ("stateVersion", 2, nullptr);
            SongsmithBusCompressorProcessor older;
            setParam (older, BusComp::ditherId, 1.0f);
            setParam (older, BusComp::oversamplingId, 2.0f);
            older.restoreFromValueTree (old);
            expectEquals (juce::roundToInt (getParam (older, BusComp::ditherId)), 0, "an older session opens with Dither off");
            expectEquals (juce::roundToInt (getParam (older, BusComp::oversamplingId)), 0, "and Oversampling off");
            prepare (older, fs, 512);
            expect (run (older, { in, in }, 512)[0] == plain[0], "and sounds exactly the same, bit for bit");

            for (int depth : { 1, 2 })
            {
                SongsmithBusCompressorProcessor q;
                q.restoreFromValueTree (base.createState());
                setParam (q, BusComp::ditherId, (float) depth);
                SongsmithBusCompressorProcessor r;
                r.restoreFromValueTree (q.createState());
                expectEquals (juce::roundToInt (getParam (r, BusComp::ditherId)), depth, "Dither is saved and restored");
                prepare (r, fs, 512);
                const auto out = run (r, { in, in }, 512);
                const double lsb = std::ldexp (1.0, 1 - (depth == 1 ? 16 : 24));
                int offGrid = 0;
                double maxDiff = 0.0;
                for (size_t i = 0; i < out[0].size(); ++i)
                    for (size_t c = 0; c < 2; ++c)
                    {
                        const double steps = (double) out[c][i] / lsb;
                        offGrid += std::abs (steps - std::round (steps)) > 1.0e-3 ? 1 : 0;
                        maxDiff = std::max (maxDiff, std::abs ((double) out[c][i] - (double) plain[c][i]));
                    }
                expectEquals (offGrid, 0, BusComp::ditherNames()[depth] + ": every sample is a whole step");
                expectLessThan (maxDiff, 1.6 * lsb, BusComp::ditherNames()[depth] + ": and differs from the undithered sound by less than two steps");
            }

            // Starting points never change them; bypassed, the dry sound is never dithered.
            SongsmithBusCompressorProcessor withPreset;
            setParam (withPreset, BusComp::ditherId, 1.0f);
            setParam (withPreset, BusComp::oversamplingId, 1.0f);
            withPreset.setCurrentProgram (1);
            expectEquals (juce::roundToInt (getParam (withPreset, BusComp::ditherId)), 1, "a starting point leaves Dither as it was");
            expectEquals (juce::roundToInt (getParam (withPreset, BusComp::oversamplingId)), 1, "and Oversampling");
            SongsmithBusCompressorProcessor bypassed;
            setParam (bypassed, BusComp::ditherId, 1.0f);
            setParam (bypassed, BusComp::bypassId, 1.0f);
            prepare (bypassed, fs, 512);
            expect (run (bypassed, { in, in }, 512)[0] == in, "bypassed, the sound is bit-exact dry, with no dither");
        }

        beginTest ("audio-plugins#393: Oversampling is real processing, reports its latency, keeps the compression, lines Bypass up and switches without a click");
        {
            const double fs = 48000.0;
            const int n = 48000;
            std::vector<float> tone ((size_t) n);
            for (int i = 0; i < n; ++i)
                tone[(size_t) i] = 0.5f * std::sin (juce::MathConstants<float>::twoPi * 1000.0f * (float) i / (float) fs);

            SongsmithBusCompressorProcessor off;
            setParam (off, BusComp::thresholdId, -10.0f);
            prepare (off, fs, 512);
            const auto outOff = run (off, { tone, tone }, 512);
            for (int mode : { 1, 2 })
            {
                const auto context = juce::String (1 << mode) + "x";
                SongsmithBusCompressorProcessor on;
                setParam (on, BusComp::thresholdId, -10.0f);
                setParam (on, BusComp::oversamplingId, (float) mode);
                prepare (on, fs, 512);
                const int latency = on.getOversamplingLatency (mode);
                expectGreaterThan (latency, 0, context + ": a real filter has some delay");
                expectEquals (on.getLatencySamples(), latency, context + ": the host is told the delay");
                expectEquals (on.getActiveOversamplingIndex(), mode, context + ": the compressor runs at the chosen rate");
                const auto out = run (on, { tone, tone }, 512);
                expect (out[0] != outOff[0], context + ": it is not the same processing as Off");
                const float ratioDb = juce::Decibels::gainToDecibels (rms (out[0], 24000) / rms (outOff[0], 24000));
                expectLessThan (std::abs (ratioDb), 0.5f, context + ": the compression is the same to within 0.5 dB");

                setParam (on, BusComp::bypassId, 1.0f);
                run (on, { tone, tone }, 512);   // let the fade finish
                const auto dry = run (on, { tone, tone }, 512);
                bool aligned = true;
                for (int i = latency; i < n; ++i)
                    aligned = aligned && std::abs (dry[0][(size_t) i] - tone[(size_t) (i - latency)]) < 1.0e-6f;
                expect (aligned, context + ": bypassed, the dry signal, delayed to line up");
            }

            SongsmithBusCompressorProcessor p;
            prepare (p, fs, 256);
            run (p, { tone, tone }, 256);
            setParam (p, BusComp::oversamplingId, 2.0f);
            const auto during = run (p, { tone, tone }, 256);
            expectEquals (p.getActiveOversamplingIndex(), 2, "the switch happens while playing");
            float biggestStep = 0.0f;
            for (size_t i = 1; i < during[0].size(); ++i)
                biggestStep = std::max (biggestStep, std::abs (during[0][i] - during[0][i - 1]));
            expectLessThan (biggestStep, 0.3f, "no click as it switches");
        }

        beginTest ("audio-plugins#393: Set Levels finds the Threshold for the target average gain reduction, and the target is saved (2 dB by default)");
        {
            const double fs = 48000.0;
            // A mix-like programme: noise whose level moves between loud and quieter passages, 6 seconds.
            std::vector<float> l ((size_t) (6.0 * fs)), r (l.size());
            const auto base = noise ((int) l.size(), 1.0f, 31), base2 = noise ((int) l.size(), 1.0f, 32);
            for (size_t i = 0; i < l.size(); ++i)
            {
                const float level = 0.18f * (1.0f + 0.6f * std::sin ((float) i / (float) fs * 2.1f));
                l[i] = base[i] * level;
                r[i] = base2[i] * level;
            }
            const float* in[2] = { l.data(), r.data() };
            BusComp::Calibration::Settings s;   // the defaults: 2:1, 10 ms, Auto
            for (float target : { 1.0f, 2.0f, 4.0f })
            {
                const auto result = BusComp::Calibration::analyse (in, 2, (int) l.size(), fs, s, target);
                expect (result.status == BusComp::Calibration::Status::good, "a usable answer for " + juce::String (target) + " dB");
                expectWithinAbsoluteError (result.reductionDb, target, 0.6f, "the suggested Threshold gives about the target on average");
                expectWithinAbsoluteError (std::fmod (result.thresholdDial + 100.0f, 0.5f), 0.0f, 1.0e-4f, "on the Threshold knob's own 0.5 step");
                expectWithinAbsoluteError (BusComp::Calibration::averageReductionDb (in, 2, (int) l.size(), fs, s, result.thresholdDial), result.reductionDb, 1.0e-4f,
                                           "the figure is the engine's own, measured again");
            }
            const auto deeper = BusComp::Calibration::analyse (in, 2, (int) l.size(), fs, s, 4.0f), lighter = BusComp::Calibration::analyse (in, 2, (int) l.size(), fs, s, 1.0f);
            expect (deeper.thresholdDial < lighter.thresholdDial, "more reduction means a lower Threshold");

            std::vector<float> silence (l.size(), 0.0f);
            const float* quiet[2] = { silence.data(), silence.data() };
            expect (BusComp::Calibration::analyse (quiet, 2, (int) silence.size(), fs, s, 2.0f).status == BusComp::Calibration::Status::silent, "silence: nothing to apply");
            expect (BusComp::Calibration::analyse (in, 2, (int) (1.0 * fs), fs, s, 2.0f).status == BusComp::Calibration::Status::tooShort, "a second is too short to judge");

            double v = 0.0;
            expect (BusComp::Calibration::parseTarget ("-2.5 dB", v) && std::abs (v - 2.5) < 1.0e-9, "-2.5 dB means 2.5 dB of reduction");
            expect (BusComp::Calibration::parseTarget ("3", v) && std::abs (v - 3.0) < 1.0e-9, "3 means 3 dB of reduction");
            expect (! BusComp::Calibration::parseTarget ("lots", v), "words are not a number");
            expectEquals (BusComp::Calibration::targetText (2.0), juce::String ("-2.0 dB"));

            SongsmithBusCompressorProcessor p;
            expectWithinAbsoluteError (p.setLevelsTargetDb.load(), 2.0f, 1.0e-6f, "2 dB by default");
            p.setLevelsTargetDb.store (3.5f);
            SongsmithBusCompressorProcessor q;
            const auto block = stateOf (p);
            q.setStateInformation (block.getData(), (int) block.getSize());
            expectWithinAbsoluteError (q.setLevelsTargetDb.load(), 3.5f, 1.0e-6f, "saved with the session");
            auto damaged = p.createState();
            damaged.getChildWithName ("UI").setProperty ("setLevelsTarget", "nonsense", nullptr);
            q.restoreFromValueTree (damaged);
            expect (q.setLevelsTargetDb.load() >= 0.0f && q.setLevelsTargetDb.load() <= 20.0f, "damaged: a target in range");
            juce::ValueTree none (p.apvts.state.getType());
            q.restoreFromValueTree (none);
            expectWithinAbsoluteError (q.setLevelsTargetDb.load(), 2.0f, 1.0e-6f, "an older session: 2 dB");
        }

        beginTest ("Saved state round-trips every parameter and the editor's own settings");
        {
            SongsmithBusCompressorProcessor a;
            setParam (a, BusComp::thresholdId, -7.5f);
            setParam (a, BusComp::ratioId, 2.0f);
            setParam (a, BusComp::attackId, 1.0f);
            setParam (a, BusComp::releaseId, 3.0f);
            setParam (a, BusComp::makeupId, 12.5f);
            setParam (a, BusComp::bypassId, 1.0f);
            a.editorWidth = 1111;
            a.presets.currentName = "My Drums";
            const auto block = stateOf (a);

            SongsmithBusCompressorProcessor b;
            b.setStateInformation (block.getData(), (int) block.getSize());
            for (const char* id : { BusComp::thresholdId, BusComp::ratioId, BusComp::attackId, BusComp::releaseId, BusComp::makeupId, BusComp::bypassId })
                expectWithinAbsoluteError (getParam (b, id), getParam (a, id), 1.0e-4f, juce::String (id));
            expectEquals (b.editorWidth.load(), 1111);
            expectEquals (b.presets.currentName, juce::String ("My Drums"));

            auto xml = a.createState().createXml();
            expect (xml->getChildByName ("UI") != nullptr, "the editor settings are saved");
            expectEquals (a.createState().getProperty ("stateVersion", 0).operator int(), SongsmithBusCompressorProcessor::stateVersion);
        }

        beginTest ("Older, partial, damaged and out-of-range saved state loads safely");
        {
            SongsmithBusCompressorProcessor p;
            setParam (p, BusComp::thresholdId, -12.0f);
            setParam (p, BusComp::ratioId, 2.0f);

            // Only Make-up Gain saved: everything else returns to its default, as a session from before it existed would.
            juce::ValueTree partial (p.apvts.state.getType());
            partial.appendChild (juce::ValueTree ("PARAM", { { "id", BusComp::makeupId }, { "value", 9.0f } }), nullptr);
            p.restoreFromValueTree (partial);
            expectWithinAbsoluteError (getParam (p, BusComp::makeupId), 9.0f, 1.0e-4f);
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), BusComp::defaultThreshold, 1.0e-4f, "missing: default");
            expectEquals (getParam (p, BusComp::ratioId), 0.0f, "missing: 2:1");
            expectEquals (p.editorWidth.load(), BusComp::EditorLayout::defaultWidth, "missing: default size");

            // Out-of-range, non-finite and unknown values.
            juce::ValueTree odd (p.apvts.state.getType());
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", BusComp::makeupId }, { "value", 999.0f } }), nullptr);
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", BusComp::thresholdId }, { "value", std::numeric_limits<float>::quiet_NaN() } }), nullptr);
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", BusComp::ratioId }, { "value", 77.0f } }), nullptr);
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", "from_the_future" }, { "value", 1.0f } }), nullptr);
            juce::ValueTree ui ("UI");
            ui.setProperty ("editorWidth", 99999, nullptr);
            odd.appendChild (ui, nullptr);
            p.restoreFromValueTree (odd);
            expectEquals (getParam (p, BusComp::makeupId), SongsmithBus::maxMakeupDb, "clamped");
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), BusComp::defaultThreshold, 1.0e-4f, "not a number: default");
            expectEquals (getParam (p, BusComp::ratioId), 2.0f, "a step past the end is the last step");
            expectEquals (p.editorWidth.load(), BusComp::EditorLayout::maxWidth);

            const char junk[] = "this is not a saved session";
            p.setStateInformation (junk, (int) sizeof (junk));
            p.setStateInformation (nullptr, 0);
            expectEquals (p.editorWidth.load(), BusComp::EditorLayout::maxWidth, "junk is ignored");
        }

        beginTest ("Undo and Redo work for the musician's changes, and a loaded session starts with a clean history");
        {
            SongsmithBusCompressorProcessor p;
            Songsmith::UI::Testing::checkParameterHistory (*this, p, BusComp::thresholdId, BusComp::makeupId, "Bus Compressor");
        }

        beginTest ("The starting points set every sound parameter, leave Bypass alone, and are the host's programs");
        {
            const auto& list = BusComp::Presets::factory();
            expectEquals ((int) list.size(), 5);
            SongsmithBusCompressorProcessor p;
            expectEquals (p.getNumPrograms(), 5);
            setParam (p, BusComp::bypassId, 1.0f);
            for (int i = 0; i < p.getNumPrograms(); ++i)
            {
                p.setCurrentProgram (i);
                const auto& f = list[(size_t) i];
                expectEquals (p.getProgramName (i), juce::String (f.name));
                expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), f.threshold, 1.0e-3f, f.name);
                expectEquals (getParam (p, BusComp::ratioId), (float) f.ratio, f.name);
                expectEquals (getParam (p, BusComp::attackId), (float) f.attack, f.name);
                expectEquals (getParam (p, BusComp::releaseId), (float) f.release, f.name);
                expectWithinAbsoluteError (getParam (p, BusComp::makeupId), f.makeupDb, 1.0e-3f, f.name);
                expectEquals (getParam (p, BusComp::bypassId), 1.0f, "Bypass is not a preset's business");
                expectEquals (p.getCurrentProgram(), i);
                expectEquals (p.presets.currentName, juce::String (f.name));
            }
            expectEquals (p.getProgramName (99), juce::String());

            // Names say what they are for: Title Case, no model names, no tutorial titles, no playful names.
            for (const auto& f : list)
            {
                const juce::String presetName (f.name);
                expect (presetName.length() >= 8 && presetName.length() <= 30, presetName + " is short and clear");
                for (const auto& word : juce::StringArray::fromTokens (presetName, " ", ""))
                    expect (juce::CharacterFunctions::isUpperCase (word[0]), presetName + " is Title Case");
                for (const char* banned : { "SSL", "G Series", "Solid State", "Gilder", "Magic", "Vintage", "Legendary" })
                    expect (! presetName.containsIgnoreCase (banned), presetName + " keeps model and educator names out of the title");
                expect (juce::String (f.hint).isNotEmpty() && ! juce::String (f.hint).containsIgnoreCase ("Gilder"),
                        presetName + " has a listening cue that stands on its own");
            }
        }

        beginTest ("Your own presets: save, list, reload, replace, and refuse the starting points' names and damaged files");
        {
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("bus-preset-test-" + juce::String (juce::Random::getSystemRandom().nextInt()));
            BusComp::Presets::setDefaultFolderRootForTesting (root);
            {
                SongsmithBusCompressorProcessor p;
                const auto folder = p.presets.getUserFolder();
                expect (folder.getFullPathName().contains ("Songsmith Bus Compressor") && folder.getFullPathName().endsWith ("Presets"),
                        "a folder of its own: " + folder.getFullPathName());
                expect (p.presets.getUserPresetFiles().isEmpty());

                setParam (p, BusComp::thresholdId, -6.0f);
                setParam (p, BusComp::ratioId, 2.0f);
                setParam (p, BusComp::attackId, 1.0f);
                setParam (p, BusComp::releaseId, 2.0f);
                setParam (p, BusComp::makeupId, 7.0f);
                juce::String error;
                expect (p.presets.saveAs ("  My: Drums?  ", error), error);
                expectEquals (p.presets.getUserPresetFiles().size(), 1);
                expect (p.presets.userPresetExists ("My Drums"), "the name is cleaned the same way when checking");
                expectEquals (p.presets.currentName, juce::String ("My Drums"));

                setParam (p, BusComp::thresholdId, 8.0f);
                setParam (p, BusComp::ratioId, 0.0f);
                setParam (p, BusComp::attackId, 5.0f);
                setParam (p, BusComp::releaseId, 4.0f);
                setParam (p, BusComp::makeupId, 0.0f);
                setParam (p, BusComp::bypassId, 1.0f);
                expect (p.presets.loadFile (p.presets.getUserPresetFiles().getFirst(), error), error);
                expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), -6.0f, 1.0e-3f);
                expectEquals (getParam (p, BusComp::ratioId), 2.0f);
                expectEquals (getParam (p, BusComp::attackId), 1.0f);
                expectEquals (getParam (p, BusComp::releaseId), 2.0f);
                expectWithinAbsoluteError (getParam (p, BusComp::makeupId), 7.0f, 1.0e-3f);
                expectEquals (getParam (p, BusComp::bypassId), 1.0f, "a preset never touches Bypass");

                expect (! p.presets.saveAs ("", error) && error.isNotEmpty(), "an empty name is refused");
                for (const auto& f : BusComp::Presets::factory())
                    expect (! p.presets.saveAs (f.name, error) && error.contains ("starting point"), juce::String (f.name) + " cannot be replaced");
                expect (! p.presets.saveAs (juce::String (BusComp::Presets::factory()[0].name).toUpperCase(), error), "in any capitals");

                // A replaced preset is the new settings.
                setParam (p, BusComp::thresholdId, 3.0f);
                expect (p.presets.saveAs ("My Drums", error), error);
                expectEquals (p.presets.getUserPresetFiles().size(), 1, "replaced, not duplicated");
                setParam (p, BusComp::thresholdId, -12.0f);
                expect (p.presets.loadFile (p.presets.getUserPresetFiles().getFirst(), error));
                expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), 3.0f, 1.0e-3f);

                // Damaged files.
                const auto bad = folder.getChildFile ("bad.sspreset");
                bad.replaceWithText ("this is not xml");
                expect (! p.presets.loadFile (bad, error) && error.contains ("isn't a"), "not xml");
                bad.replaceWithText ("<SomethingElse threshold=\"5\"/>");
                expect (! p.presets.loadFile (bad, error), "the wrong kind of file");
                expect (! p.presets.loadFile (folder.getChildFile ("missing.sspreset"), error), "a missing file");
                bad.replaceWithText ("<SongsmithBusCompressorPreset threshold=\"9999\" makeup_gain=\"nan\"/>");
                expect (p.presets.loadFile (bad, error), error);
                expectEquals (getParam (p, BusComp::thresholdId), SongsmithBus::maxThresholdDial, "out of range is clamped");
                expectWithinAbsoluteError (getParam (p, BusComp::makeupId), BusComp::defaultMakeupDb, 1.0e-3f, "not a number is the default");
            }
            BusComp::Presets::setDefaultFolderRootForTesting (juce::File());
            root.deleteRecursively();
        }

        beginTest ("The meter's number comes from the audio thread and is read once");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, BusComp::thresholdId, -12.0f);
            run (p, { noise (48000, 0.6f, 21), noise (48000, 0.6f, 22) }, 480);
            const float reduction = p.takeGainReductionDb();
            expect (reduction > 2.0f && reduction < 20.0f, "reduction " + juce::String (reduction));
            expectEquals (p.takeGainReductionDb(), 0.0f, "read and reset");

            setParam (p, BusComp::bypassId, 1.0f);
            run (p, { noise (48000, 0.6f, 23), noise (48000, 0.6f, 24) }, 480);
            p.takeGainReductionDb();
            run (p, { noise (4800, 0.6f, 25), noise (4800, 0.6f, 26) }, 480);
            expectEquals (p.takeGainReductionDb(), 0.0f, "no reduction is shown while bypassed");
        }
    }
};

//==============================================================================
class BusCompressorEditorTests final : public juce::UnitTest
{
public:
    BusCompressorEditorTests() : juce::UnitTest ("Songsmith Bus Compressor editor", "BusCompressor") {}

    static std::unique_ptr<SongsmithBusCompressorEditor> make (SongsmithBusCompressorProcessor& p, int width)
    {
        p.editorWidth = width;
        return std::unique_ptr<SongsmithBusCompressorEditor> (dynamic_cast<SongsmithBusCompressorEditor*> (p.createEditor()));
    }

    void runTest() override
    {
        beginTest ("The editor opens at the default, minimum and maximum sizes, keeps its shape and remembers its size");
        for (int width : { BusComp::EditorLayout::defaultWidth, BusComp::EditorLayout::minWidth, BusComp::EditorLayout::maxWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, width);
            expect (ed != nullptr);
            expectEquals (ed->getWidth(), width);
            expectEquals (ed->getHeight(), BusComp::EditorLayout::heightFor (width));
            expectWithinAbsoluteError (ed->getContentScale(), (float) width / (float) BusComp::EditorLayout::designWidth, 1.0e-5f);
        }
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, 1000);
            ed->setSize (1200, BusComp::EditorLayout::heightFor (1200));
            expectEquals (p.editorWidth.load(), 1200, "the size is saved with the session");
            expectEquals (BusComp::EditorLayout::constrainWidth (1), BusComp::EditorLayout::minWidth);
            expectEquals (BusComp::EditorLayout::constrainWidth (99999), BusComp::EditorLayout::maxWidth);
            expectEquals (BusComp::EditorLayout::minWidth * 4, BusComp::EditorLayout::designWidth * 3, "75 % at the smallest");
            expectEquals (BusComp::EditorLayout::maxWidth, BusComp::EditorLayout::designWidth * 3, "300 % at the largest");
        }

        beginTest ("Title bar reads name, preset, Undo, Redo, Bypass, and Bypass is top-right in the suite red");
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            Songsmith::UI::Testing::checkSuiteHeader (*this, *ed, "Bus Compressor");
            Songsmith::UI::Testing::checkGlobalBypass (*this, *ed, *p.apvts.getParameter (BusComp::bypassId), "Bus Compressor");
            expect (ed->getTitleBounds().getRight() < ed->getPresetBox().getX(), "the title does not overlap the preset selector");
            expect (ed->getTitleHint().getBounds() == ed->getTitleBounds(), "the hint sits exactly over the title");
        }

        beginTest ("songsmithstudio#10 layout: a control panel at the left holding the five controls in a grid, the metering zone at the right, nothing overlapping");
        for (int width : { BusComp::EditorLayout::minWidth, BusComp::EditorLayout::defaultWidth, BusComp::EditorLayout::maxWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            const auto panel = ed->getControlPanelBounds(), zone = ed->getMeteringZoneBounds();
            auto* content = ed->getOutputPanel().getParentComponent();
            expect (panel.getRight() < zone.getX(), context + ": the control panel is left of the metering zone");
            expect (content->getLocalBounds().contains (panel) && content->getLocalBounds().contains (zone), context + ": both zones are inside the editor");
            expect (panel.getBottom() <= BusComp::EditorLayout::contentHeight && zone.getBottom() <= BusComp::EditorLayout::contentHeight, context + ": above the footer strip");

            std::vector<juce::Component*> knobs { &ed->getThresholdKnob(), &ed->getMakeupKnob(), &ed->getAttackKnob(), &ed->getReleaseKnob(), &ed->getRatioKnob() };
            for (auto* k : knobs)
                expect (panel.contains (k->getBounds()), context + ": every control is in the control panel");
            // The grid: Threshold and Make-up Gain on top, Attack, Release and Ratio below, each row from left to right.
            expect (ed->getThresholdKnob().getRight() <= ed->getMakeupKnob().getX() && ed->getThresholdKnob().getY() == ed->getMakeupKnob().getY(), context + ": Threshold then Make-up Gain on the top row");
            expect (ed->getAttackKnob().getRight() <= ed->getReleaseKnob().getX() && ed->getReleaseKnob().getRight() <= ed->getRatioKnob().getX(), context + ": Attack, Release, Ratio from left to right");
            expect (ed->getAttackKnob().getY() >= ed->getThresholdKnob().getBottom() && ed->getAttackKnob().getY() == ed->getRatioKnob().getY(), context + ": the second row is below the first");
            for (size_t i = 0; i < knobs.size(); ++i)
                for (size_t j = i + 1; j < knobs.size(); ++j)
                    expect (! knobs[i]->getBounds().intersects (knobs[j]->getBounds()), context + ": no two controls overlap");

            // The suite's meters stay, in the right-hand zone: the needle meter, then the Gain Reduction and Output column at the far edge.
            expect (zone.contains (ed->getMeter().getBounds()), context + ": the gain reduction needle meter is in the metering zone");
            expect (zone.contains (ed->getOutputPanel().getBounds()), context + ": and so is the Gain Reduction and Output column");
            expect (ed->getMeter().getRight() < ed->getOutputPanel().getX(), context + ": needle meter, then the Gain Reduction and Output column, left to right");
            std::vector<juce::Component*> parts { &ed->getMeter(), &ed->getOutputPanel() };
            for (auto* k : knobs) parts.push_back (k);
            for (size_t i = 0; i < parts.size(); ++i)
                for (size_t j = i + 1; j < parts.size(); ++j)
                    expect (! parts[i]->getBounds().intersects (parts[j]->getBounds()), context + ": nothing overlaps");
            expect (ed->getBypassButton().getRight() <= content->getWidth(), context + ": Bypass is inside");
            Songsmith::UI::Wording::expectTextFits (*this, *ed, ed->getLookAndFeel(), context);
        }

        beginTest ("audio-plugins#395: one stereo level meter only, the Output meter in the far-right Output section, with the needle meter centred in the space left");
        for (int width : { BusComp::EditorLayout::minWidth, BusComp::EditorLayout::defaultWidth, BusComp::EditorLayout::maxWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            std::vector<Songsmith::UI::OutputMeterDisplay*> levelMeters;
            std::function<void (juce::Component&)> collect = [&] (juce::Component& c)
            {
                if (auto* m = dynamic_cast<Songsmith::UI::OutputMeterDisplay*> (&c))
                    levelMeters.push_back (m);
                for (auto* child : c.getChildren())
                    collect (*child);
            };
            collect (*ed);
            expectEquals ((int) levelMeters.size(), 1, context + ": a single stereo level meter");
            expect (levelMeters.size() == 1 && levelMeters[0] == &ed->getOutputPanel().getMeters().getOutput(), context + ": and it is the Output section's");
            expect (ed->getOutputPanel().getRight() > ed->getMeter().getRight(), context + ": the Output section is at the far right");
            const auto zone = ed->getMeteringZoneBounds(), meter = ed->getMeter().getBounds(), out = ed->getOutputPanel().getBounds();
            expect (std::abs ((meter.getX() - zone.getX()) - (out.getX() - meter.getRight())) <= 2, context + ": the needle meter is centred between the zone's edge and the Output section");
            expect (ed->getSetLevelsButton().isVisible() && ed->getMeteringZoneBounds().contains (ed->getSetLevelsButton().getBounds()), context + ": Set Levels stays");
        }

        beginTest ("audio-plugins#393: a plain configuration row under the title bar: Oversampling under Bypass, Dither just left of it, at every size");
        for (int width : { BusComp::EditorLayout::minWidth, BusComp::EditorLayout::defaultWidth, BusComp::EditorLayout::maxWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            auto& os = ed->getOversamplingBox();
            auto& dither = ed->getDitherBox();
            const auto bypass = ed->getBypassButton().getBounds(), label = ed->getDitherLabel().getBounds();
            const auto panel = ed->getControlPanelBounds(), zone = ed->getMeteringZoneBounds();
            expectEquals (os.getRight(), bypass.getRight(), context + ": Oversampling right-aligned with Bypass");
            expect (os.getY() >= bypass.getBottom(), context + ": below Bypass, which keeps its title-bar place");
            expectEquals (os.getY(), BusComp::EditorLayout::configRowY, context + ": on the configuration row");
            expectEquals (dither.getY(), os.getY(), context + ": Dither on the same row");
            expect (dither.getRight() <= os.getX() && os.getX() - dither.getRight() <= 8, context + ": immediately left of Oversampling");
            expect (label.getRight() <= dither.getX() && label.getY() == dither.getY(), context + ": the Dither caption just left of its box");
            for (auto r : { os.getBounds(), dither.getBounds(), label })
                expect (! r.intersects (panel) && ! r.intersects (zone) && r.getBottom() <= panel.getY() && r.getBottom() <= zone.getY(),
                        context + ": the row is outside the textured panels, above them");
            expectEquals (os.getNumItems(), 3);
            expectEquals (dither.getNumItems(), 3);
            expect (os.getTitle() == "Oversampling" && os.getTooltip().startsWith ("Oversampling:"), context + ": Oversampling is named and explained");
            expect (dither.getTitle() == "Dither" && dither.getTooltip().startsWith ("Dither:"), context + ": Dither is named and explained");
            setParam (p, BusComp::oversamplingId, 2.0f);
            setParam (p, BusComp::ditherId, 1.0f);
            expect (os.getSelectedItemIndex() == 2 && dither.getSelectedItemIndex() == 1, context + ": the boxes follow the parameters");
        }

        beginTest ("audio-plugins#393: Set Levels and its Target sit under the needle meter; the Target starts at 2 dB and takes a typed value");
        for (int width : { BusComp::EditorLayout::minWidth, BusComp::EditorLayout::defaultWidth, BusComp::EditorLayout::maxWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            const auto meter = ed->getMeter().getBounds(), readout = ed->getReadoutBounds();
            const auto button = ed->getSetLevelsButton().getBounds(), field = ed->getTargetField().getBounds(), caption = ed->getTargetCaption().getBounds();
            expect (button.getY() >= readout.getBottom() && field.getY() >= readout.getBottom(), context + ": under the meter and its readout");
            expect (button.getX() >= meter.getX() && field.getRight() <= meter.getRight(), context + ": within the meter's width");
            expect (button.getRight() <= caption.getX() && caption.getRight() <= field.getX(), context + ": Set Levels, then Target, then its value");
            expect (ed->getMeteringZoneBounds().contains (button.getUnion (field)), context + ": in the metering zone");
            expectEquals (ed->getTargetField().getText(), juce::String ("-2.0 dB"), context + ": 2 dB of reduction by default");
            expect (ed->getTargetField().getTitle() == "Target Gain Reduction" && ed->getTargetField().getTooltip().isNotEmpty(), context + ": named and explained");
            expect (ed->getSetLevelsButton().getTooltip().startsWith ("Set Levels:"), context + ": Set Levels is explained");
            for (auto* other : { (juce::Component*) &ed->getMeter(), (juce::Component*) &ed->getOutputPanel() })
                expect (! other->getBounds().intersects (button) && ! other->getBounds().intersects (field), context + ": nothing overlaps them");
        }
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            ed->getTargetField().setText ("3", juce::sendNotificationSync);
            expectWithinAbsoluteError (p.setLevelsTargetDb.load(), 3.0f, 1.0e-6f, "a typed value becomes the target");
            expectEquals (ed->getTargetField().getText(), juce::String ("-3.0 dB"), "and is shown in the convention");
            expectWithinAbsoluteError (ed->getSetLevelsDialog().getTargetValue(), 3.0, 1.0e-6, "the panel uses the same target");
            ed->getTargetField().setText ("lots", juce::sendNotificationSync);
            expectWithinAbsoluteError (p.setLevelsTargetDb.load(), 3.0f, 1.0e-6f, "not a number: the old value stays");
            expectEquals (ed->getTargetField().getText(), juce::String ("-3.0 dB"));
            ed->getTargetField().setText ("-40", juce::sendNotificationSync);
            expectWithinAbsoluteError (p.setLevelsTargetDb.load(), 20.0f, 1.0e-6f, "kept within what the meter shows");
        }

        beginTest ("audio-plugins#393: Set Levels listens, proposes a Threshold for the target, and Apply sets it as one Undo step");
        {
            const double fs = 48000.0;
            SongsmithBusCompressorProcessor p;
            prepare (p, fs, 480);
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            const auto thresholdBefore = getParam (p, BusComp::thresholdId);
            ed->getSetLevelsButton().onClick();   // as a click does
            expect (ed->getSetLevelsDialog().getStage() == Songsmith::UI::SetLevelsDialog::Stage::setup, "the setup first (audio-plugins#435)");
            ed->getSetLevelsDialog().getActionButton().onClick();   // Start Listening
            expect (ed->getSetLevelsDialog().getStage() == Songsmith::UI::SetLevelsDialog::Stage::listening, "listening");

            const auto music = noise ((int) (4.0 * fs), 0.25f, 77);
            run (p, { music, music }, 480);
            ed->finishListening();
            expect (ed->getSetLevelsDialog().getStage() == Songsmith::UI::SetLevelsDialog::Stage::proposal, "a proposal");
            expect (ed->getLevelsResult().usable(), "that can be applied");
            const float suggested = ed->getLevelsResult().thresholdDial;
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), thresholdBefore, 1.0e-4f, "nothing changes before Apply");
            ed->applyProposal();
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), suggested, 0.01f, "Apply sets Threshold to the suggestion");
            expect (! ed->getSetLevelsDialog().isOpen(), "and closes the panel");
            p.history.undo();
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), thresholdBefore, 1.0e-4f, "Undo restores the old Threshold");

            ed->getSetLevelsButton().onClick();   // as a click does
            ed->getSetLevelsDialog().getActionButton().onClick();   // Start Listening
            run (p, { music, music }, 480);
            ed->cancelLevels();
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), thresholdBefore, 1.0e-4f, "Cancel changes nothing");
        }

        beginTest ("audio-plugins#393: the metering zone and the Output section are the control panel's brushed graphite, not black, and their print reads on it");
        for (int width : { BusComp::EditorLayout::minWidth, BusComp::EditorLayout::defaultWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            const float s = ed->getContentScale();
            auto at = [&] (int x, int y) { return image.getPixelAt (juce::roundToInt ((float) x * s), juce::roundToInt ((float) y * s)); };
            auto average = [&] (juce::Rectangle<int> r)
            {
                float sum = 0.0f;
                int count = 0;
                for (int y = r.getY(); y < r.getBottom(); y += 2)
                    for (int x = r.getX(); x < r.getRight(); x += 2)
                    {
                        sum += at (x, y).getBrightness();
                        ++count;
                    }
                return sum / (float) juce::jmax (1, count);
            };
            const auto panel = ed->getControlPanelBounds(), zone = ed->getMeteringZoneBounds(), out = ed->getOutputPanel().getBounds();
            const float panelLevel = average ({ panel.getX() + 20, panel.getBottom() - 40, 40, 24 });
            const float zoneLevel  = average ({ zone.getX() + 8, zone.getBottom() - 40, 8, 24 });
            const float outLevel   = average ({ out.getX() + 6, out.getBottom() - 70, 10, 24 });
            expectGreaterThan (panelLevel, 0.15f, context + ": the control panel is graphite: " + juce::String (panelLevel));
            expectLessThan (std::abs (zoneLevel - panelLevel), 0.06f, context + ": the metering zone matches it, not near-black: " + juce::String (zoneLevel) + " / " + juce::String (panelLevel));
            expectLessThan (std::abs (outLevel - panelLevel), 0.06f, context + ": and so does the Output section: " + juce::String (outLevel));
            expect (ed->getOutputPanel().isOnPlate(), context + ": the Output panel is printed on the graphite");
            expect (ed->getOutputPanel().getMeters().getOutput().getInkDim() == BusComp::UI::Colours::plateInkDim, context + ": the meter scale is in the light ink");
        }
        {
            auto lum = [] (juce::Colour c)
            {
                auto ch = [] (juce::uint8 v) { const double x = v / 255.0; return x <= 0.03928 ? x / 12.92 : std::pow ((x + 0.055) / 1.055, 2.4); };
                return 0.2126 * ch (c.getRed()) + 0.7152 * ch (c.getGreen()) + 0.0722 * ch (c.getBlue());
            };
            const double ink = lum (BusComp::UI::Colours::plateInkDim), plate = lum (BusComp::UI::Colours::consoleTop);
            expectGreaterOrEqual ((ink + 0.05) / (plate + 0.05), 4.5, "the light ink reads on the lightest graphite (4.5:1 or more)");
        }

        beginTest ("The knobs show and take values, name their steps, and double-click returns them to the default");
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            expectEquals (ed->getThresholdKnob().getValueText(), juce::String ("+4.0 dB"));
            expectEquals (ed->getRatioKnob().getValueText(), juce::String ("2:1"));
            expectEquals (ed->getAttackKnob().getValueText(), juce::String ("10 ms"));
            expectEquals (ed->getReleaseKnob().getValueText(), juce::String ("Auto"));
            expectEquals (ed->getMakeupKnob().getValueText(), juce::String ("0.0 dB"));

            ed->getThresholdKnob().slider.setValue (-7.5, juce::sendNotificationSync);
            ed->getRatioKnob().slider.setValue (2.0, juce::sendNotificationSync);
            ed->getAttackKnob().slider.setValue (0.0, juce::sendNotificationSync);
            ed->getReleaseKnob().slider.setValue (2.0, juce::sendNotificationSync);
            ed->getMakeupKnob().slider.setValue (12.0, juce::sendNotificationSync);
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), -7.5f, 1.0e-3f);
            expectEquals (getParam (p, BusComp::ratioId), 2.0f);
            expectEquals (getParam (p, BusComp::attackId), 0.0f);
            expectEquals (getParam (p, BusComp::releaseId), 2.0f);
            expectWithinAbsoluteError (getParam (p, BusComp::makeupId), 12.0f, 1.0e-3f);
            expectEquals (ed->getThresholdKnob().getValueText(), juce::String ("-7.5 dB"));
            expectEquals (ed->getRatioKnob().getValueText(), juce::String ("10:1"));
            expectEquals (ed->getAttackKnob().getValueText(), juce::String ("0.1 ms"));
            expectEquals (ed->getReleaseKnob().getValueText(), juce::String ("0.6 s"));
            expectEquals (ed->getMakeupKnob().getValueText(), juce::String ("+12.0 dB"));

            setParam (p, BusComp::releaseId, 3.0f);
            expectEquals (ed->getReleaseKnob().getValueText(), juce::String ("1.2 s"), "automation moves the knob");
            setParam (p, BusComp::thresholdId, 0.0f);
            expectEquals (ed->getThresholdKnob().getValueText(), juce::String ("0.0 dB"));

            // Every step of every stepped knob can be reached, and a knob has exactly as many steps as the control has.
            struct Stepped { BusKnob& knob; int steps; };
            for (auto& s : { Stepped { ed->getRatioKnob(), 3 }, Stepped { ed->getAttackKnob(), 6 }, Stepped { ed->getReleaseKnob(), 5 } })
            {
                expectEquals (s.knob.slider.getMinimum(), 0.0);
                expectEquals (s.knob.slider.getMaximum(), (double) (s.steps - 1));
                expectEquals (s.knob.slider.getInterval(), 1.0);
            }
        }

        beginTest ("Plain words: every text, parameter name and preset, and every label fits at two sizes");
        for (int width : { BusComp::EditorLayout::defaultWidth, BusComp::EditorLayout::minWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, width);
            const auto context = "Bus Compressor at " + juce::String (width) + " px";
            juce::StringArray texts;
            Songsmith::UI::Wording::collect (*ed, texts);
            for (auto* prm : p.getParameters())
                texts.add (prm->getName (100));
            for (const auto& names : { BusComp::ratioNames(), BusComp::attackNames(), BusComp::releaseNames() })
                texts.addArray (names);
            for (bool in : { true, false })
                texts.add (p.getBus (in, 0)->getName());
            for (auto& pr : BusComp::Presets::factory())
            {
                texts.add (pr.name);
                texts.add (pr.hint);
            }
            expectGreaterThan (texts.size(), 15, context + ": found the text");
            Songsmith::UI::Wording::expectPlainWords (*this, texts, context);
            for (auto* t : { "Threshold", "Ratio", "Attack", "Release", "Make-up Gain", "Gain Reduction", "Bypass", "Undo", "Redo" })
                expect (texts.contains (t), context + ": shows \"" + juce::String (t) + "\"");
            Songsmith::UI::Wording::expectTextFits (*this, *ed, ed->getLookAndFeel(), context);
        }

        beginTest ("Every control uses the shared bevelled look, the embedded typeface and the type scale");
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            Songsmith::UI::Testing::checkControlsUseSharedLook (*this, *ed, "Bus Compressor");
            Songsmith::UI::Testing::checkEditorFonts (*this, *ed, "Bus Compressor editor");
        }

        beginTest ("The footer shows the version and latency and the Processing Load switch, in the shared strip");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, 48000.0, 480);
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            expectEquals (ed->getDiagnosticsBounds().getY(), BusComp::EditorLayout::contentHeight);
            expectEquals (ed->getDiagnosticsBounds().getHeight(), BusComp::EditorLayout::footerHeight);
            Songsmith::Diagnostics::Testing::checkVersionBinding (*this, p, "Bus Compressor");
            Songsmith::Diagnostics::Testing::checkLatencyDisplay (*this, p, "Bus Compressor");
            Songsmith::Diagnostics::Testing::checkFooterLayout (*this, p, "Bus Compressor");
        }

        beginTest ("audio-plugins#371: the needle meter reads gain reduction in dB, 0 at rest on the right, with a quick rise, a smooth fall and the readout wording");
        {
            using namespace BusComp::UI;
            expectEquals (needleFraction (0.0f), 0.0f, "0 dB is no reduction: the needle's rest position");
            expectEquals (needleAngle (0.0f), needleSwing, "which is the right-hand end of the scale");
            expectEquals (needleAngle (BusComp::meterMaxDb), -needleSwing, "20 dB is the left-hand end");
            expectEquals (needleFraction (-4.0f), 0.0f, "nothing below 0");
            expectEquals (needleFraction (35.0f), 1.0f, "and the needle stops at 20");
            float previous = needleAngle (0.0f);
            for (float db = 0.25f; db <= BusComp::meterMaxDb; db += 0.25f)
            {
                expect (needleAngle (db) < previous, "more reduction always moves the needle further left");
                previous = needleAngle (db);
            }
            // Accuracy: the needle and the printed numbers use the same function, so the needle points at the number it
            // reads, and the first few decibels get more room than the last (where a bus compressor rarely goes).
            for (int mark : meterScaleMarks)
                expectWithinAbsoluteError (needleFraction ((float) mark), std::sqrt ((float) mark / BusComp::meterMaxDb), 1.0e-6f);
            expect (needleFraction (4.0f) - needleFraction (0.0f) > 2.0f * (needleFraction (20.0f) - needleFraction (16.0f)),
                    "0 to 4 dB takes more than twice the room of 16 to 20 dB");
            expect (meterScaleMarks.front() == 0 && meterScaleMarks.back() == (int) BusComp::meterMaxDb, "the scale is numbered from 0 to 20");

            NeedleMeter m;
            m.setSize (240, 190);
            const auto pivot = m.getPivot();
            expect (m.getNeedleTip().getY() < pivot.getY(), "the needle points up from its pivot");
            expect (m.getNeedleTip().getX() > pivot.getX(), "at rest it leans right, at 0");
            m.setReading (20.0f, 0.01f);
            expect (m.getNeedleTip().getX() < pivot.getX(), "at 20 dB it leans left");
            expect (m.getFace().contains (m.getNeedleTip()) && m.getFace().contains (pivot), "the needle stays on the face");
            expectEquals (m.getTitle(), juce::String ("Gain Reduction"), "named for screen readers");

            Ballistics b;
            b.reset();
            expectEquals (b.advance (8.0f, 0.001f), 8.0f, "it rises at once");
            const float fallen = b.advance (0.0f, Ballistics::fallSeconds);
            expectWithinAbsoluteError (fallen, 8.0f * std::exp (-1.0f), 1.0e-4f, "and falls smoothly");
            expectEquals (b.advance (99.0f, 0.01f), BusComp::meterMaxDb, "and is held at the end of the scale");

            expectEquals (SongsmithBusCompressorEditor::gainReductionText (3.14f), juce::String ("Gain Reduction 3.1 dB"));
            expectEquals (SongsmithBusCompressorEditor::gainReductionText (-1.0f), juce::String ("Gain Reduction 0.0 dB"));
        }

        beginTest ("The meter follows the audio");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, BusComp::thresholdId, -12.0f);
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            run (p, { noise (48000, 0.7f, 31), noise (48000, 0.7f, 32) }, 480);
            ed->advanceMeter (0.5f);
            expect (ed->getMeter().ballistics.position() > 2.0f, "the needle has moved");
            ed->advanceMeter (2.0f);
            expect (ed->getMeter().ballistics.position() < 0.1f, "and returns to 0 when nothing is happening");
        }

        beginTest ("songsmithstudio#10: the processor measures what arrives, before the compressor, per channel (audio-plugins#395: no longer shown)");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, BusComp::thresholdId, -12.0f);
            setParam (p, BusComp::ratioId, 2.0f);
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            const auto left = noise (48000, 0.6f, 41), right = noise (48000, 0.3f, 42);
            float peakLeft = 0.0f, peakRight = 0.0f;
            for (size_t i = 0; i < left.size(); ++i)
            {
                peakLeft = std::max (peakLeft, std::abs (left[i]));
                peakRight = std::max (peakRight, std::abs (right[i]));
            }
            run (p, { left, right }, 480);
            auto& in = p.inputMeter;
            in.readAndReset();
            // read what the audio thread published: the peaks since the last read are the input's, not the compressed output's
            run (p, { left, right }, 480);
            expectWithinAbsoluteError (in.readAndResetChannel (0), peakLeft, 0.001f, "left arrives at its own peak, before compression");
            expectWithinAbsoluteError (in.readAndResetChannel (1), peakRight, 0.001f, "right arrives at its own peak");
            expectEquals (in.channels.load(), 2);
            expectLessThan (p.outputMeter.readAndResetChannel (0), peakLeft - 0.02f, "while the compressed output is lower");
            ed->advanceMeter (0.1f);   // the editor reads the same state without error
        }

        beginTest ("The preset menu lists the starting points, your presets, Save and the folder, and loading a starting point is one Undo step");
        {
            SongsmithBusCompressorProcessor p;
            auto ed = make (p, BusComp::EditorLayout::defaultWidth);
            auto& box = ed->getPresetBox();
            int starting = 0;
            for (int i = 0; i < box.getNumItems(); ++i)
                if (box.getItemId (i) >= 1 && box.getItemId (i) <= 5)
                    ++starting;
            expectEquals (starting, 5, "five starting points");
            box.setSelectedId (3, juce::sendNotificationSync);
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), BusComp::Presets::factory()[2].threshold, 1.0e-3f);
            expectEquals (getParam (p, BusComp::attackId), (float) BusComp::Presets::factory()[2].attack);
            expect (ed->getUndoButton().isEnabled(), "Undo is available after loading");
            expectEquals (box.getTextWhenNothingSelected(), juce::String (BusComp::Presets::factory()[2].name));   // shown, not selected (audio-plugins#402)
            expect (box.getTooltip().contains (BusComp::Presets::factory()[2].hint), "the listening cue is on hover");
            p.history.undo();
            expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), BusComp::defaultThreshold, 1.0e-3f, "one Undo restores everything the preset changed");
            expectEquals (getParam (p, BusComp::attackId), (float) BusComp::defaultAttack);
            expectEquals (getParam (p, BusComp::releaseId), (float) BusComp::defaultRelease);
            expectWithinAbsoluteError (getParam (p, BusComp::makeupId), BusComp::defaultMakeupDb, 1.0e-3f);
        }
    }
};

static BusCompressorPluginTests busCompressorPluginTests;
static BusCompressorEditorTests busCompressorEditorTests;

//==============================================================================
static SongsmithUITests sharedUITests { "BusCompressor" };
static SongsmithDiagnosticsTests sharedDiagnosticsTests { "BusCompressor" };
static SongsmithMeterColumnTests<SongsmithBusCompressorProcessor, SongsmithBusCompressorEditor> sharedMeterColumnTests { "BusCompressor", BusComp::EditorLayout::designWidth, BusComp::EditorLayout::contentHeight };
static SongsmithGuidanceTests sharedGuidanceTests { "BusCompressor" };
static SongsmithUpdateTests sharedUpdateTests { "BusCompressor" };
static SongsmithBeforeAfterTests<SongsmithBusCompressorProcessor, SongsmithBusCompressorEditor> sharedBeforeAfterTests { "BusCompressor" };
static SongsmithKnobTests<SongsmithBusCompressorProcessor, SongsmithBusCompressorEditor> sharedKnobTests { "BusCompressor" };   // audio-plugins#445, #447
static SongsmithValueReadoutTests sharedValueReadoutTests { "BusCompressor" };


//==============================================================================
// audio-plugins#402: the suite's preset menu (laid out as Songsmith EQ's) and your own presets, checked the same way in every plugin.
class BusCompressorPresetMenu402Tests final : public juce::UnitTest
{
public:
    BusCompressorPresetMenu402Tests() : juce::UnitTest ("Preset menu and your presets (audio-plugins#402)", "BusCompressor") {}

    void runTest() override
    {
        Songsmith::PresetMenuTests::checkPlugin<SongsmithBusCompressorProcessor, SongsmithBusCompressorEditor, BusComp::Presets> (
            *this, JucePlugin_Name, (int) BusComp::Presets::factory().size(), [] (int i) { return juce::String (BusComp::Presets::factory()[(size_t) i].name); },
            [] (SongsmithBusCompressorEditor& e) -> juce::ComboBox& { return e.getPresetBox(); }, BusComp::thresholdId, 2.0f, -6.0f, "Mix Bus Glue");
    }
};
static BusCompressorPresetMenu402Tests busCompressorPresetMenu402Tests;

//==============================================================================
// audio-plugins#435: the setup before listening, in the Bus Compressor's own terms (an average, saved with the session).
class BusSetLevelsSetupTests final : public juce::UnitTest
{
public:
    BusSetLevelsSetupTests() : juce::UnitTest ("Bus Compressor Set Levels setup flow (audio-plugins#435)", "BusCompressor") {}

    void runTest() override
    {
        using Stage = Songsmith::UI::SetLevelsDialog::Stage;
        const double fs = 48000.0;
        const auto programme = noise ((int) (5.0 * fs), 0.25f, 31);

        beginTest ("Set Levels opens the setup, not the listening; it starts on the saved target, General at 2.0 dB by default");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, fs, 480);
            auto ed = BusCompressorEditorTests::make (p, BusComp::EditorLayout::defaultWidth);
            auto& dlg = ed->getSetLevelsDialog();
            ed->getSetLevelsButton().onClick();
            expect (dlg.getStage() == Stage::setup && ! p.levelCapture.isActive(), "setup, and not listening");
            expectEquals (dlg.getSetup().target(), 2.0);
            expectEquals (dlg.getSetup().getField().getText(), juce::String ("-2.0 dB"));
            expectEquals (dlg.getSetup().getDropdown().getButtonText(), juce::String ("General"));
            dlg.getCancelButton().onClick();
            expect (! dlg.isOpen());

            p.setLevelsTargetDb.store (3.5f);   // a target saved with an older session, or typed beside the button
            ed->getSetLevelsButton().onClick();
            expectEquals (dlg.getSetup().target(), 3.5, "it starts from the saved target");
            expectEquals (dlg.getSetup().getDropdown().getButtonText(), juce::String ("Custom"));
            dlg.getCancelButton().onClick();
        }

        beginTest ("Each bus aims for its own average, only Threshold is written, the target is saved, and Undo restores it");
        {
            struct Case { int choice; double db; const char* what; };
            for (auto c : { Case { 0, 2.0, "General" }, Case { 1, 1.0, "Master Bus" }, Case { 3, 2.0, "Drum Bus" }, Case { 5, 1.5, "Guitar Bus" }, Case { 7, 6.0, "Parallel Drum Compression" } })
            {
                SongsmithBusCompressorProcessor p;
                prepare (p, fs, 480);
                setParam (p, BusComp::makeupId, 2.0f);
                const char* untouched[] = { BusComp::ratioId, BusComp::attackId, BusComp::releaseId, BusComp::makeupId, BusComp::bypassId };
                std::vector<float> before;
                for (auto* id : untouched)
                    before.push_back (getParam (p, id));
                const float thresholdBefore = getParam (p, BusComp::thresholdId);

                auto ed = BusCompressorEditorTests::make (p, BusComp::EditorLayout::defaultWidth);
                auto& dlg = ed->getSetLevelsDialog();
                ed->getSetLevelsButton().onClick();
                dlg.getSetup().choose (c.choice);
                expectEquals (dlg.getSetup().target(), c.db, juce::String (c.what) + ": the bus's own average");
                dlg.getActionButton().onClick();   // Start Listening
                expectEquals ((double) p.setLevelsTargetDb.load(), c.db, juce::String (c.what) + ": saved with the session");
                expectEquals (ed->getTargetField().getText(), BusComp::Calibration::targetText (c.db), "and shown beside the button");
                run (p, { programme, programme }, 480);
                ed->finishListening();
                expect (dlg.getStage() == Stage::proposal, juce::String (c.what) + ": a proposal");
                expectEquals ((double) ed->getLevelsResult().targetDb, c.db, juce::String (c.what) + ": aimed for its average");
                expect (ed->getLevelsResult().usable());
                if (ed->getLevelsResult().status == BusComp::Calibration::Status::good)
                    expectWithinAbsoluteError (ed->getLevelsResult().reductionDb, (float) c.db, 0.6f, juce::String (c.what) + ": within the documented tolerance");
                expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), thresholdBefore, 1.0e-4f, "nothing changes before Apply");

                ed->applyProposal();
                for (size_t i = 0; i < before.size(); ++i)
                    expectEquals (getParam (p, untouched[i]), before[i], juce::String ("untouched: ") + untouched[i]);
                p.history.undo();
                expectWithinAbsoluteError (getParam (p, BusComp::thresholdId), thresholdBefore, 1.0e-4f, "Undo restores Threshold");
            }
        }

        beginTest ("A typed target says Custom, is refused when out of range before and after listening, and the old target stays");
        {
            SongsmithBusCompressorProcessor p;
            prepare (p, fs, 480);
            auto ed = BusCompressorEditorTests::make (p, BusComp::EditorLayout::defaultWidth);
            auto& dlg = ed->getSetLevelsDialog();
            ed->getSetLevelsButton().onClick();
            expect (dlg.getSetup().commitText ("-2.5"));
            expectEquals (dlg.getSetup().target(), 2.5);
            expectEquals (dlg.getSetup().getDropdown().getButtonText(), juce::String ("Custom"));
            expect (! dlg.getSetup().commitText ("99"));
            expectEquals (dlg.getSetup().target(), 2.5);
            dlg.getActionButton().onClick();
            run (p, { programme, programme }, 480);
            ed->finishListening();
            expect (! dlg.commitTargetText ("99"), "out of range is refused after listening too, not clamped");
            expect (dlg.getTargetError().isVisible());
            expectEquals ((double) p.setLevelsTargetDb.load(), 2.5, "the old target stays");
            ed->cancelLevels();
        }

        beginTest ("The setup fits inside the editor at the smallest, default and largest sizes");
        for (int width : { BusComp::EditorLayout::minWidth, BusComp::EditorLayout::defaultWidth, BusComp::EditorLayout::maxWidth })
        {
            SongsmithBusCompressorProcessor p;
            auto ed = BusCompressorEditorTests::make (p, width);
            ed->getSetLevelsButton().onClick();
            auto& dlg = ed->getSetLevelsDialog();
            const auto context = "at width " + juce::String (width);
            expect (juce::Rectangle<int> (0, 0, BusComp::EditorLayout::designWidth, BusComp::EditorLayout::contentHeight).contains (dlg.getPanelBounds()), context + ": inside the editor");
            expect (dlg.getSetup().getBottom() <= dlg.getActionButton().getY(), context + ": choices above Start Listening");
            dlg.closeNow();
        }
    }
};
static BusSetLevelsSetupTests busSetLevelsSetupTests;

// audio-plugins#435: the table, the setup block and the dialog's setup step, as for every plugin with Set Levels.
static SongsmithLevelProfileTests setLevelsSetupTests { SongsmithLevelProfileTests::Config {
    "Bus Compressor", [] { return BusComp::Calibration::levelProfile(); }, { { "general", "General", 2.0 }, { "master-bus", "Master Bus", 1.0 }, { "mix-bus", "Mix Bus", 1.5 }, { "drum-bus", "Drum Bus", 2.0 }, { "vocal-bus", "Vocal Bus", 2.0 }, { "guitar-bus", "Guitar Bus", 1.5 }, { "keyboard-bus", "Keyboard Bus", 1.0 }, { "parallel-drums", "Parallel Drum Compression", 6.0 } }, true, "3.5", 3.5, { "", "lots", "inf", "nan", "1.2.3", "--3", "3 dB dB" }, "100" } };

struct ConsoleRunner final : juce::UnitTestRunner
{
    void logMessage (const juce::String& m) override { std::printf ("%s\n", m.toRawUTF8()); std::fflush (stdout); }
};

// BusCompressorTests --screenshot <file.png> [--scale 2] [--preset N]: renders the editor with some compression on
// the meter to a PNG, so UI changes can be checked without a host.
static int renderScreenshot (const juce::File& file, float scale, int preset)
{
    SongsmithBusCompressorProcessor p;
    p.setCurrentProgram (juce::jlimit (0, p.getNumPrograms() - 1, preset));
    prepare (p, 48000.0, 512);
    std::unique_ptr<SongsmithBusCompressorEditor> editor (dynamic_cast<SongsmithBusCompressorEditor*> (p.createEditor()));
    // Four seconds of a steady, uneven tone peaking around -8 dBFS, so the needle has something to show.
    std::vector<float> in (192000);
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double sec = (double) i / 48000.0;
        const double swell = 0.22 + 0.17 * (0.5 + 0.5 * std::sin (sec * 2.1));
        in[i] = (float) (swell * std::sin (2.0 * 3.14159265358979 * 220.0 * sec));
    }
    run (p, { in, in }, 512);
    editor->advanceMeter (0.5f);


    {   // audio-plugins#435: the Set Levels setup, beside the main screenshot (General, then Custom typed in).
        editor->getSetLevelsButton().onClick();
        const auto setupImage = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
        const auto setupFile = file.getSiblingFile (file.getFileNameWithoutExtension() + "-set-levels-setup.png");
        setupFile.deleteFile();
        juce::FileOutputStream setupOut (setupFile);
        if (setupOut.openedOk() && juce::PNGImageFormat().writeImageToStream (setupImage, setupOut))
            std::printf ("Wrote %s\n", setupFile.getFullPathName().toRawUTF8());
        editor->getSetLevelsDialog().closeNow();
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, out))
        return 1;
    std::printf ("Wrote %s\n", file.getFullPathName().toRawUTF8());
    return 0;
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    for (int i = 1; i + 1 < argc; ++i)
        if (juce::String (argv[i]) == "--screenshot")
        {
            float scale = 1.0f;
            int preset = 0;
            for (int j = 1; j < argc; ++j)
            {
                if (juce::String (argv[j]) == "--scale" && j + 1 < argc)
                    scale = juce::jlimit (1.0f, 4.0f, juce::String (argv[j + 1]).getFloatValue());
                if (juce::String (argv[j]) == "--preset" && j + 1 < argc)
                    preset = juce::String (argv[j + 1]).getIntValue();
            }
            return renderScreenshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[i + 1]), scale, preset);
        }

    ConsoleRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("BusCompressor");

    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes   += runner.getResult (i)->passes;
    }

    std::printf ("\n==== %d checks passed, %d failed ====\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
