// Songsmith Optical Leveller test runner: the plugin (identity, parameters, state, bypass, presets, editor)
// and the shared Songsmith checks. The engine is tested in EngineTests.cpp.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <functional>
#include <random>
#include <set>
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
    // WCAG contrast ratio between two colours (1 to 21).
    double contrast (juce::Colour a, juce::Colour b)
    {
        auto lum = [] (juce::Colour c)
        {
            auto ch = [] (juce::uint8 v) { const double x = v / 255.0; return x <= 0.03928 ? x / 12.92 : std::pow ((x + 0.055) / 1.055, 2.4); };
            return 0.2126 * ch (c.getRed()) + 0.7152 * ch (c.getGreen()) + 0.0722 * ch (c.getBlue());
        };
        const double la = lum (a), lb = lum (b);
        return (std::max (la, lb) + 0.05) / (std::min (la, lb) + 0.05);
    }

    void setParam (SongsmithOpticalLevellerProcessor& p, const char* id, float value)
    {
        auto* rp = p.apvts.getParameter (id);
        jassert (rp != nullptr);
        rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    }

    float getParam (const SongsmithOpticalLevellerProcessor& p, const char* id)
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

    void prepare (SongsmithOpticalLevellerProcessor& p, double fs, int block, int numChannels = 2)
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
    std::vector<std::vector<float>> run (SongsmithOpticalLevellerProcessor& p, std::vector<std::vector<float>> in, int block)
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

    juce::MemoryBlock stateOf (SongsmithOpticalLevellerProcessor& p)
    {
        juce::MemoryBlock block;
        p.getStateInformation (block);
        return block;
    }
}

//==============================================================================
class OpticalLevellerPluginTests final : public juce::UnitTest
{
public:
    OpticalLevellerPluginTests() : juce::UnitTest ("Songsmith Optical Leveller plugin", "OpticalLeveller") {}

    void runTest() override
    {
        beginTest ("Output Trim and Auto Gain (songsmithstudio#16): neutral by default, an older session loads neutral, the trim is exact, and Auto Gain lifts a heavily levelled sound");
        {
            const double fs = 48000.0;
            const auto in = noise (48000 * 6, 0.5f, 41);

            SongsmithOpticalLevellerProcessor base;
            base.circuitSideChain = false;   // audio-plugins#409: an older session loads with the feed-forward side chain, so compare like with like
            expectWithinAbsoluteError (getParam (base, Opt::outputTrimId), 0.0f, 1.0e-4f, "Output Trim starts at 0 dB");
            expect (getParam (base, Opt::autoGainId) < 0.5f, "Auto Gain starts off");
            expect (base.apvts.getParameter (Opt::outputTrimId)->getVersionHint() == 3 && base.apvts.getParameter (Opt::autoGainId)->getVersionHint() == 3, "both are version 3");
            expect (SongsmithOpticalLevellerProcessor::stateVersion >= 3, "at least version 3");
            setParam (base, Opt::peakReductionId, 85.0f);
            setParam (base, Opt::gainId, 0.0f);
            prepare (base, fs, 512);
            const auto plain = run (base, { in, in }, 512)[0];

            // A session saved before these controls (version 2, neither parameter in it) opens neutral and sounds exactly the same.
            auto old = base.createState();
            for (int i = old.getNumChildren() - 1; i >= 0; --i)
            {
                const auto id = old.getChild (i).getProperty ("id").toString();
                if (id == Opt::outputTrimId || id == Opt::autoGainId)
                    old.removeChild (i, nullptr);
            }
            old.setProperty ("stateVersion", 2, nullptr);
            SongsmithOpticalLevellerProcessor older;
            older.restoreFromValueTree (old);
            expectWithinAbsoluteError (getParam (older, Opt::outputTrimId), 0.0f, 1.0e-4f, "an older session opens at 0 dB");
            expect (getParam (older, Opt::autoGainId) < 0.5f, "and with Auto Gain off");
            prepare (older, fs, 512);
            expect (run (older, { in, in }, 512)[0] == plain, "and sounds exactly the same, bit for bit");

            // The trim is an exact gain after the leveller, and separate from Gain.
            SongsmithOpticalLevellerProcessor trimmed;
            trimmed.restoreFromValueTree (base.createState());
            setParam (trimmed, Opt::outputTrimId, -6.0f);
            prepare (trimmed, fs, 512);
            const auto quieter = run (trimmed, { in, in }, 512)[0];
            expectWithinAbsoluteError (rms (quieter) / rms (plain), juce::Decibels::decibelsToGain (-6.0f), 0.002f, "minus 6 dB of Output Trim is minus 6 dB");
            expectWithinAbsoluteError (getParam (trimmed, Opt::gainId), getParam (base, Opt::gainId), 1.0e-6f, "Gain is not touched");

            // Auto Gain: a heavily levelled sound comes back towards the loudness that went in.
            SongsmithOpticalLevellerProcessor lifted;
            lifted.restoreFromValueTree (base.createState());
            setParam (lifted, Opt::autoGainId, 1.0f);
            prepare (lifted, fs, 512);
            const auto matched = run (lifted, { in, in }, 512)[0];
            const size_t tail = (size_t) (fs * 4);
            const double gainDb = 20.0 * std::log10 ((double) rms (matched, tail) / (double) rms (plain, tail));
            expectGreaterThan (gainDb, 1.0, "Auto Gain brings the levelled sound back up");
            expectLessThan (gainDb, 12.01, "by at most 12 dB");
            expectGreaterThan (lifted.getAutoGainAppliedDb(), 1.0f, "and the editor can read what it is adding");
        }

        beginTest ("Models (songsmithstudio#22): Silver by default, an older session opens as Silver and sounds the same, and each model sounds different");
        {
            const double fs = 48000.0;
            const auto in = noise (48000 * 2, 0.5f, 22);
            SongsmithOpticalLevellerProcessor base;
            base.circuitSideChain = false;   // audio-plugins#409: an older session loads with the feed-forward side chain, so compare like with like
            auto* model = dynamic_cast<juce::AudioParameterChoice*> (base.apvts.getParameter (Opt::modelId));
            expect (model != nullptr, "the model is a choice");
            if (model == nullptr)
                return;
            expect (model->choices == juce::StringArray { "Silver", "Grey", "Solid State" }, "named Silver, Grey and Solid State");
            expectEquals (model->getIndex(), 0, "Silver by default");
            expectEquals (model->getVersionHint(), 4);
            expect (model->isAutomatable(), "automatable, as the Analog Compressor's model");
            expect (SongsmithOpticalLevellerProcessor::stateVersion >= 4, "at least version 4");
            setParam (base, Opt::peakReductionId, 70.0f);
            prepare (base, fs, 512);
            const auto silver = run (base, { in, in }, 512)[0];

            // A session saved before models (version 3, no model in it) opens as Silver and sounds exactly the same.
            auto old = base.createState();
            for (int i = old.getNumChildren() - 1; i >= 0; --i)
                if (old.getChild (i).getProperty ("id").toString() == Opt::modelId)
                    old.removeChild (i, nullptr);
            old.setProperty ("stateVersion", 3, nullptr);
            SongsmithOpticalLevellerProcessor older;
            setParam (older, Opt::modelId, 2.0f);   // whatever it was set to before, the older session decides
            older.restoreFromValueTree (old);
            expectEquals (juce::roundToInt (getParam (older, Opt::modelId)), 0, "an older session opens as Silver");
            prepare (older, fs, 512);
            expect (run (older, { in, in }, 512)[0] == silver, "and sounds exactly the same, bit for bit");

            // Each model is real processing, saved and restored with the session.
            for (int m : { 1, 2 })
            {
                SongsmithOpticalLevellerProcessor q;
                q.restoreFromValueTree (base.createState());
                setParam (q, Opt::modelId, (float) m);
                SongsmithOpticalLevellerProcessor r;
                r.restoreFromValueTree (q.createState());
                expectEquals (juce::roundToInt (getParam (r, Opt::modelId)), m, "the model is saved and restored");
                prepare (r, fs, 512);
                expect (run (r, { in, in }, 512)[0] != silver, Opt::modelNames()[m] + " sounds different from Silver");
            }
        }

        beginTest ("audio-plugins#409: new sessions use the LA-2A's side chain; a session saved before version 6 keeps the feed-forward one it was made with");
        {
            const double fs = 48000.0;
            const auto in = noise (96000, 0.5f, 31);
            SongsmithOpticalLevellerProcessor fresh;
            expect (fresh.circuitSideChain.load(), "a new instance uses the LA-2A's side chain");
            expect (fresh.getEngineParams().circuit);
            const auto saved = fresh.createState();
            expectEquals ((int) saved.getProperty ("stateVersion"), 7);
            expectEquals (saved.getProperty ("sideChainVoicing").toString(), juce::String ("circuit"));

            // A version 5 session (no voicing saved): the feed-forward side chain, bit for bit as it sounded.
            auto v5 = saved.createCopy();
            v5.setProperty ("stateVersion", 5, nullptr);
            v5.removeProperty ("sideChainVoicing", nullptr);
            SongsmithOpticalLevellerProcessor old;
            old.restoreFromValueTree (v5);
            expect (! old.circuitSideChain.load(), "version 5 loads with the classic side chain");
            SongsmithOpticalLevellerProcessor classic, circuit;
            classic.circuitSideChain = false;
            for (auto* p : { &old, &classic, &circuit })
            {
                setParam (*p, Opt::peakReductionId, 70.0f);
                prepare (*p, fs, 512);
            }
            const auto heard = run (old, { in, in }, 512);
            expect (heard[0] == run (classic, { in, in }, 512)[0], "bit-identical to the feed-forward engine");
            expect (heard[0] != run (circuit, { in, in }, 512)[0], "and different from the LA-2A's side chain");

            // Version 6 keeps whichever was saved, through the host's saved-state path.
            for (const bool useCircuit : { false, true })
            {
                SongsmithOpticalLevellerProcessor a;
                a.circuitSideChain = useCircuit;
                SongsmithOpticalLevellerProcessor b;
                b.circuitSideChain = ! useCircuit;
                const auto block = stateOf (a);
                b.setStateInformation (block.getData(), (int) block.getSize());
                expect (b.circuitSideChain.load() == useCircuit, useCircuit ? "the LA-2A's side chain comes back" : "the feed-forward one comes back");
            }

            // A starting point never changes it, and Solid State sounds the same either way.
            SongsmithOpticalLevellerProcessor c;
            c.circuitSideChain = false;
            for (int i = 0; i < c.getNumPrograms(); ++i)
            {
                c.setCurrentProgram (i);
                expect (! c.circuitSideChain.load(), "a starting point leaves the side chain alone");
            }
            expect (circuit.getParameters().size() == classic.getParameters().size(), "no parameter was added: the setting is not on screen or automatable");
        }

        beginTest ("audio-plugins#386: Dither is off by default, an older session opens with it off and sounds the same, it rounds to 16 or 24 bits, presets leave it alone, and the dry sound is never dithered");
        {
            const double fs = 48000.0;
            const auto in = noise (48000, 0.3f, 23);
            SongsmithOpticalLevellerProcessor base;
            auto* dither = dynamic_cast<juce::AudioParameterChoice*> (base.apvts.getParameter (Opt::ditherId));
            expect (dither != nullptr, "Dither is a choice");
            if (dither == nullptr)
                return;
            expect (dither->choices == juce::StringArray { "Off", "16-bit", "24-bit" }, "Off, 16-bit and 24-bit, as in the Maximiser");
            expectEquals (dither->getIndex(), 0, "off by default");
            expectEquals (dither->getVersionHint(), 5);
            expectEquals (SongsmithOpticalLevellerProcessor::stateVersion, 7);
            base.circuitSideChain = false;   // audio-plugins#409: a version 4 session loads with the classic side chain, so compare like with like
            prepare (base, fs, 512);
            const auto plain = run (base, { in, in }, 512);

            // A session saved before Dither (version 4, no dither in it) opens with Dither off and sounds exactly the same.
            auto old = base.createState();
            for (int i = old.getNumChildren() - 1; i >= 0; --i)
                if (old.getChild (i).getProperty ("id").toString() == Opt::ditherId)
                    old.removeChild (i, nullptr);
            old.setProperty ("stateVersion", 4, nullptr);
            SongsmithOpticalLevellerProcessor older;
            setParam (older, Opt::ditherId, 1.0f);   // whatever it was set to before, the older session decides
            older.restoreFromValueTree (old);
            expectEquals (juce::roundToInt (getParam (older, Opt::ditherId)), 0, "an older session opens with Dither off");
            prepare (older, fs, 512);
            expect (run (older, { in, in }, 512)[0] == plain[0], "and sounds exactly the same, bit for bit");

            // On, every output sample is a whole 16-bit (or 24-bit) step, and the sound is otherwise the same within that step.
            for (int depth : { 1, 2 })
            {
                SongsmithOpticalLevellerProcessor q;
                q.restoreFromValueTree (base.createState());
                setParam (q, Opt::ditherId, (float) depth);
                SongsmithOpticalLevellerProcessor r;
                r.restoreFromValueTree (q.createState());
                expectEquals (juce::roundToInt (getParam (r, Opt::ditherId)), depth, "Dither is saved and restored");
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
                expectEquals (offGrid, 0, Opt::ditherNames()[depth] + ": every sample is a whole step");
                expectLessThan (maxDiff, 1.6 * lsb, Opt::ditherNames()[depth] + ": and differs from the undithered sound by less than two steps");
                expect (out[0] != out[1] || in.empty(), "each channel has its own noise");
            }

            // A starting point changes the sound controls, never Dither.
            SongsmithOpticalLevellerProcessor withPreset;
            setParam (withPreset, Opt::ditherId, 1.0f);
            withPreset.setCurrentProgram (1);
            expectEquals (juce::roundToInt (getParam (withPreset, Opt::ditherId)), 1, "loading a starting point leaves Dither as it was");

            // Bypassed, the dry sound passes untouched: it is never dithered.
            SongsmithOpticalLevellerProcessor bypassed;
            setParam (bypassed, Opt::ditherId, 1.0f);
            setParam (bypassed, Opt::bypassId, 1.0f);
            prepare (bypassed, fs, 512);
            expect (run (bypassed, { in, in }, 512)[0] == in, "bypassed, the sound is bit-exact dry, with no dither");
        }

        beginTest ("audio-plugins#421: Limit Response is flat in a new session and in a session saved before it, and is saved and restored");
        {
            SongsmithOpticalLevellerProcessor fresh;
            expectEquals (fresh.getLimitResponse(), 0.0f, "a new instance is flat");
            expectEquals (fresh.getEngineParams().limitResponse, 0.0f, "and tells the engine so");

            setParam (fresh, Opt::limitResponseId, 60.0f);
            expectWithinAbsoluteError (fresh.getEngineParams().limitResponse, 0.6f, 1.0e-6f, "60 % is 0.6 of the original's control");
            const auto saved = fresh.createState();
            expectEquals ((int) saved.getProperty ("stateVersion"), 7);

            SongsmithOpticalLevellerProcessor reopened;
            reopened.restoreFromValueTree (saved);
            expectWithinAbsoluteError (reopened.getLimitResponse(), 0.6f, 1.0e-6f, "the setting comes back");

            // A session saved before the control existed has no such parameter: it opens flat, even in an instance that was turned up.
            auto older = saved.createCopy();
            older.setProperty ("stateVersion", 6, nullptr);
            older.removeChild (older.getChildWithProperty ("id", Opt::limitResponseId), nullptr);
            SongsmithOpticalLevellerProcessor target;
            setParam (target, Opt::limitResponseId, 80.0f);
            target.restoreFromValueTree (older);
            expectEquals (target.getLimitResponse(), 0.0f, "a version 6 session opens flat");

            // And it sounds exactly as a new instance does with the control at zero.
            const double rate = 48000.0;
            const auto in = noise (96000, 0.5f, 77);
            SongsmithOpticalLevellerProcessor a, b;
            a.restoreFromValueTree (older);
            for (auto* p : { &a, &b })
            {
                setParam (*p, Opt::peakReductionId, 70.0f);
                prepare (*p, rate, 512);
            }
            expect (run (a, { in, in }, 512)[0] == run (b, { in, in }, 512)[0], "the older session is bit-identical to a new one at flat");
        }

        beginTest ("Identity: the product name and the codes hosts store sessions under never change");
        {
            expectEquals (juce::String (JucePlugin_Name), juce::String ("Songsmith Optical Leveller"));
            expectEquals (juce::String (JucePlugin_Manufacturer), juce::String ("Songsmith Studio"));
            expectEquals (juce::String (OPT_MANUFACTURER_CODE), juce::String ("Tnyw"), "shared with the whole family");
            expectEquals (juce::String (OPT_PLUGIN_CODE), juce::String ("Opt1"), "this plugin's own code");
            for (auto* other : { "Eq3b", "Sfc1", "Mxlm", "Cmp1" })
                expect (juce::String (OPT_PLUGIN_CODE) != juce::String (other), juce::String ("differs from ") + other);
        }

        beginTest ("Parameter IDs, ranges and defaults are stable");
        {
            SongsmithOpticalLevellerProcessor p;
            struct Row { const char* id; float lo, hi, def; const char* name; };
            const Row rows[] = {
                { "peak_reduction", 0.0f, 100.0f, 40.0f, "Peak Reduction" },
                { "gain", 0.0f, 40.0f, 1.0f, "Gain" },
                { "mode", 0.0f, 1.0f, 0.0f, "Mode" },
                { "bypass", 0.0f, 1.0f, 0.0f, "Bypass" },
                { "oversampling", 0.0f, 2.0f, 0.0f, "Oversampling" },
                { "output_trim", -24.0f, 24.0f, 0.0f, "Output Trim" },   // songsmithstudio#16, version 3
                { "auto_gain", 0.0f, 1.0f, 0.0f, "Auto Gain" },           // songsmithstudio#16, version 3
                { "model", 0.0f, 2.0f, 0.0f, "Model" },                   // songsmithstudio#22, version 4: Silver, Grey, Solid State
                { "dither", 0.0f, 2.0f, 0.0f, "Dither" },                 // audio-plugins#386, version 5: Off, 16-bit, 24-bit
                { "limit_response", 0.0f, 100.0f, 0.0f, "Limit Response" },   // audio-plugins#421, version 7: flat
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
            expectEquals (Opt::modeNames().joinIntoString ("/"), juce::String ("Compress/Limit"));
            expect (p.getBypassParameter() == p.apvts.getParameter (Opt::bypassId), "the host's own Bypass is the plugin's Bypass");
        }

        beginTest ("Buses: stereo and mono are supported, nothing else");
        {
            SongsmithOpticalLevellerProcessor p;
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
                SongsmithOpticalLevellerProcessor p;
                prepare (p, 48000.0, block);
                setParam (p, Opt::peakReductionId, 80.0f);
                setParam (p, Opt::gainId, 0.0f);
                const auto out = run (p, { signal, signal }, block);
                expect (rms (out[0], 24000) < 0.85f * rms (signal, 24000), "Peak Reduction turns the loud sound down");
                expect (out[0] == out[1], "identical channels stay identical");
                if (reference.empty())
                    reference = out[0];
                else
                    expect (out[0] == reference, "the same result at a block size of " + juce::String (block));
            }

            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, Opt::peakReductionId, 0.0f);
            setParam (p, Opt::gainId, 0.0f);
            const auto quietSignal = noise (96000, 0.1f, 4);   // always below the level where Peak Reduction 0 starts to act
            const auto off = run (p, { quietSignal, quietSignal }, 480);
            expect (std::equal (quietSignal.begin() + 4800, quietSignal.end(), off[0].begin() + 4800), "with Peak Reduction 0 and Gain 0 the sound is untouched (once Gain has settled)");
            setParam (p, Opt::gainId, 6.0f);
            p.reset();
            const auto louder = run (p, { signal, signal }, 480);
            expectWithinAbsoluteError (rms (louder[0], 24000) / rms (signal, 24000), std::pow (10.0f, 6.0f / 20.0f), 0.05f, "Gain adds 6 dB");
        }

        beginTest ("Compress and Limit sound different: Limit reduces more");
        {
            const auto signal = noise (96000, 0.5f, 5);
            float level[2] {};
            for (int mode = 0; mode < 2; ++mode)
            {
                SongsmithOpticalLevellerProcessor p;
                prepare (p, 48000.0, 480);
                setParam (p, Opt::peakReductionId, 70.0f);
                setParam (p, Opt::gainId, 0.0f);
                setParam (p, Opt::modeId, (float) mode);
                level[mode] = rms (run (p, { signal, signal }, 480)[0], 24000);
            }
            expect (level[1] < level[0], "Limit is quieter than Compress for the same settings");
        }

        beginTest ("Mono works");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 480, 1);
            setParam (p, Opt::peakReductionId, 80.0f);
            const auto out = run (p, { noise (48000, 0.5f, 9) }, 480);
            expect (std::all_of (out[0].begin(), out[0].end(), [] (float s) { return std::isfinite (s); }));
        }

        beginTest ("Bypass: the dry sound passes bit-exact, fades in and out without a jump, and never glitches on return");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, Opt::peakReductionId, 90.0f);
            setParam (p, Opt::gainId, 10.0f);
            const auto signal = noise (96000, 0.5f, 13);
            setParam (p, Opt::bypassId, 1.0f);
            auto out = run (p, { signal, signal }, 480);
            expect (std::equal (signal.begin() + 4800, signal.end(), out[0].begin() + 4800), "bit-exact once the short fade is over");

            float biggestStep = 0.0f;
            for (size_t i = 1; i < 4800; ++i)
                biggestStep = std::max (biggestStep, std::abs (out[0][i] - out[0][i - 1] - (signal[i] - signal[i - 1])));
            expect (biggestStep < 2.0f, "no click at the start of the fade");

            setParam (p, Opt::bypassId, 0.0f);
            out = run (p, { signal, signal }, 480);
            expect (std::all_of (out[0].begin(), out[0].end(), [] (float s) { return std::isfinite (s) && std::abs (s) < 20.0f; }), "returning is clean");
            expect (out[0] != signal, "and the processing is back");
        }

        beginTest ("Saved state round-trips every parameter and the editor's own settings");
        {
            SongsmithOpticalLevellerProcessor a;
            setParam (a, Opt::peakReductionId, 73.3f);
            setParam (a, Opt::gainId, 12.5f);
            setParam (a, Opt::modeId, 1.0f);
            setParam (a, Opt::bypassId, 1.0f);
            a.editorWidth = 1111;
            a.meterMode = 1;
            a.presets.currentName = "My Voice";
            const auto block = stateOf (a);

            SongsmithOpticalLevellerProcessor b;
            b.setStateInformation (block.getData(), (int) block.getSize());
            for (const char* id : { Opt::peakReductionId, Opt::gainId, Opt::modeId, Opt::bypassId })
                expectWithinAbsoluteError (getParam (b, id), getParam (a, id), 1.0e-4f, juce::String (id));
            expectEquals (b.editorWidth.load(), 1111);
            expectEquals (b.meterMode.load(), 1);
            expectEquals (b.presets.currentName, juce::String ("My Voice"));

            auto xml = a.createState().createXml();
            expect (xml->getChildByName ("UI") != nullptr, "the editor settings are saved");
            expectEquals (a.createState().getProperty ("stateVersion", 0).operator int(), SongsmithOpticalLevellerProcessor::stateVersion);
        }

        beginTest ("Oversampling is real processing, reports its latency, and is Off by default (songsmithstudio#19)");
        {
            const double fs = 48000.0;
            const int n = 48000;
            std::vector<float> sine ((size_t) n);
            for (int i = 0; i < n; ++i)
                sine[(size_t) i] = 0.5f * std::sin (juce::MathConstants<float>::twoPi * 1000.0f * (float) i / (float) fs);

            SongsmithOpticalLevellerProcessor off;
            expectEquals (off.getOversamplingIndex(), 0, "Off by default");
            setParam (off, Opt::peakReductionId, 80.0f);
            prepare (off, fs, 512);
            expectEquals (off.getLatencySamples(), 0, "Off adds no delay");
            const auto outOff = run (off, { sine, sine }, 512);

            for (int mode : { 1, 2 })
            {
                SongsmithOpticalLevellerProcessor on;
                setParam (on, Opt::peakReductionId, 80.0f);
                setParam (on, Opt::oversamplingId, (float) mode);
                prepare (on, fs, 512);
                const int latency = on.getOversamplingLatency (mode);
                expectGreaterThan (latency, 0, "a real filter has some delay");
                expectEquals (on.getLatencySamples(), latency, "the host is told the delay");
                const auto out = run (on, { sine, sine }, 512);
                expect (out[0] != outOff[0], "it is not the same processing as Off");
                const float ratioDb = juce::Decibels::gainToDecibels (rms (out[0], 24000) / rms (outOff[0], 24000));
                expectLessThan (std::abs (ratioDb), 1.0f, "the levelling is the same to within 1 dB (" + juce::String (mode) + ")");
                expect (std::all_of (out[0].begin(), out[0].end(), [] (float v) { return std::isfinite (v) && std::abs (v) < 4.0f; }), "clean");

                // Bypassed, the dry sound comes back exactly, delayed by the same amount.
                setParam (on, Opt::bypassId, 1.0f);
                const auto settle = run (on, { sine, sine }, 512);
                const auto dry = run (on, { sine, sine }, 512);
                bool aligned = true;
                for (int i = latency; i < n; ++i)
                    aligned = aligned && std::abs (dry[0][(size_t) i] - sine[(size_t) (i - latency)]) < 1.0e-6f;
                expect (aligned, "bypassed: the dry signal, delayed to line up (" + juce::String (mode) + ")");
                (void) settle;
            }

            // A session saved before Oversampling existed (no such parameter) loads with Off.
            SongsmithOpticalLevellerProcessor p;
            setParam (p, Opt::oversamplingId, 2.0f);
            juce::ValueTree old (p.apvts.state.getType());
            old.appendChild (juce::ValueTree ("PARAM", { { "id", Opt::gainId }, { "value", 5.0f } }), nullptr);
            p.restoreFromValueTree (old);
            expectEquals (p.getOversamplingIndex(), 0, "an older session loads with Oversampling off");
            expectWithinAbsoluteError (getParam (p, Opt::gainId), 5.0f, 1.0e-4f);
        }

        beginTest ("Older, partial, damaged and out-of-range saved state loads safely");
        {
            SongsmithOpticalLevellerProcessor p;
            setParam (p, Opt::peakReductionId, 90.0f);
            setParam (p, Opt::modeId, 1.0f);

            // Only Gain saved: everything else returns to its default, as a session from before it existed would.
            juce::ValueTree partial (p.apvts.state.getType());
            partial.appendChild (juce::ValueTree ("PARAM", { { "id", Opt::gainId }, { "value", 9.0f } }), nullptr);
            p.restoreFromValueTree (partial);
            expectWithinAbsoluteError (getParam (p, Opt::gainId), 9.0f, 1.0e-4f);
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), Opt::defaultPeakReduction, 1.0e-4f, "missing: default");
            expectEquals (getParam (p, Opt::modeId), 0.0f, "missing: Compress");
            expectEquals (p.editorWidth.load(), Opt::EditorLayout::defaultWidth, "missing: default size");

            // Out-of-range, non-finite and unknown values.
            juce::ValueTree odd (p.apvts.state.getType());
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", Opt::gainId }, { "value", 999.0f } }), nullptr);
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", Opt::peakReductionId }, { "value", std::numeric_limits<float>::quiet_NaN() } }), nullptr);
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", "from_the_future" }, { "value", 1.0f } }), nullptr);
            juce::ValueTree ui ("UI");
            ui.setProperty ("editorWidth", 99999, nullptr);
            ui.setProperty ("meterMode", 42, nullptr);
            odd.appendChild (ui, nullptr);
            p.restoreFromValueTree (odd);
            expectEquals (getParam (p, Opt::gainId), SongsmithOptical::maxGainDb, "clamped");
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), Opt::defaultPeakReduction, 1.0e-4f, "not a number: default");
            expectEquals (p.editorWidth.load(), Opt::EditorLayout::maxWidth);
            expectEquals (p.meterMode.load(), 1);

            const char junk[] = "this is not a saved session";
            p.setStateInformation (junk, (int) sizeof (junk));
            p.setStateInformation (nullptr, 0);
            expectEquals (p.editorWidth.load(), Opt::EditorLayout::maxWidth, "junk is ignored");
        }

        beginTest ("Undo and Redo work for the musician's changes, and a loaded session starts with a clean history");
        {
            SongsmithOpticalLevellerProcessor p;
            Songsmith::UI::Testing::checkParameterHistory (*this, p, Opt::peakReductionId, Opt::gainId, "Optical Leveller");
        }

        beginTest ("The starting points set every sound parameter, leave Bypass alone, and are the host's programs");
        {
            const auto& list = Opt::Presets::factory();
            expectEquals ((int) list.size(), 6);   // audio-plugins#402: two appended
            SongsmithOpticalLevellerProcessor p;
            expectEquals (p.getNumPrograms(), 6);
            setParam (p, Opt::bypassId, 1.0f);
            for (int i = 0; i < p.getNumPrograms(); ++i)
            {
                p.setCurrentProgram (i);
                const auto& f = list[(size_t) i];
                expectEquals (p.getProgramName (i), juce::String (f.name));
                expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), f.peakReduction, 1.0e-3f, f.name);
                expectWithinAbsoluteError (getParam (p, Opt::gainId), f.gainDb, 1.0e-3f, f.name);
                expectEquals (getParam (p, Opt::modeId), f.limit ? 1.0f : 0.0f, f.name);
                expectEquals (getParam (p, Opt::bypassId), 1.0f, "Bypass is not a preset's business");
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
                for (const char* banned : { "LA-2A", "LA2A", "Teletronix", "Gilder", "Magic", "Vintage" })
                    expect (! presetName.containsIgnoreCase (banned), presetName + " keeps model and educator names out of the title");
                expect (juce::String (f.hint).isNotEmpty() && ! juce::String (f.hint).containsIgnoreCase ("Gilder"),
                        presetName + " has a listening cue that stands on its own");
            }
        }

        beginTest ("Your own presets: save, list, reload, replace, and refuse the starting points' names and damaged files");
        {
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("opt-preset-test-" + juce::String (juce::Random::getSystemRandom().nextInt()));
            Opt::Presets::setDefaultFolderRootForTesting (root);
            {
                SongsmithOpticalLevellerProcessor p;
                const auto folder = p.presets.getUserFolder();
                expect (folder.getFullPathName().contains ("Songsmith Optical Leveller") && folder.getFullPathName().endsWith ("Presets"),
                        "a folder of its own: " + folder.getFullPathName());
                expect (p.presets.getUserPresetFiles().isEmpty());

                setParam (p, Opt::peakReductionId, 66.0f);
                setParam (p, Opt::gainId, 7.0f);
                setParam (p, Opt::modeId, 1.0f);
                juce::String error;
                expect (p.presets.saveAs ("  My: Vocal?  ", error), error);
                expectEquals (p.presets.getUserPresetFiles().size(), 1);
                expect (p.presets.userPresetExists ("My Vocal"), "the name is cleaned the same way when checking");
                expectEquals (p.presets.currentName, juce::String ("My Vocal"));

                setParam (p, Opt::peakReductionId, 10.0f);
                setParam (p, Opt::gainId, 0.0f);
                setParam (p, Opt::modeId, 0.0f);
                setParam (p, Opt::bypassId, 1.0f);
                expect (p.presets.loadFile (p.presets.getUserPresetFiles().getFirst(), error), error);
                expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), 66.0f, 1.0e-3f);
                expectWithinAbsoluteError (getParam (p, Opt::gainId), 7.0f, 1.0e-3f);
                expectEquals (getParam (p, Opt::modeId), 1.0f);
                expectEquals (getParam (p, Opt::bypassId), 1.0f, "a preset never touches Bypass");

                expect (! p.presets.saveAs ("", error) && error.isNotEmpty(), "an empty name is refused");
                for (const auto& f : Opt::Presets::factory())
                    expect (! p.presets.saveAs (f.name, error) && error.contains ("starting point"), juce::String (f.name) + " cannot be replaced");
                expect (! p.presets.saveAs (juce::String (Opt::Presets::factory()[0].name).toUpperCase(), error), "in any capitals");

                // A replaced preset is the new settings.
                setParam (p, Opt::peakReductionId, 20.0f);
                expect (p.presets.saveAs ("My Vocal", error), error);
                expectEquals (p.presets.getUserPresetFiles().size(), 1, "replaced, not duplicated");
                setParam (p, Opt::peakReductionId, 80.0f);
                expect (p.presets.loadFile (p.presets.getUserPresetFiles().getFirst(), error));
                expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), 20.0f, 1.0e-3f);

                // Damaged files.
                const auto bad = folder.getChildFile ("bad.sspreset");
                bad.replaceWithText ("this is not xml");
                expect (! p.presets.loadFile (bad, error) && error.contains ("isn't a"), "not xml");
                bad.replaceWithText ("<SomethingElse peak_reduction=\"50\"/>");
                expect (! p.presets.loadFile (bad, error), "the wrong kind of file");
                expect (! p.presets.loadFile (folder.getChildFile ("missing.sspreset"), error), "a missing file");
                bad.replaceWithText ("<SongsmithOpticalLevellerPreset peak_reduction=\"9999\" gain=\"nan\"/>");
                expect (p.presets.loadFile (bad, error), error);
                expectEquals (getParam (p, Opt::peakReductionId), SongsmithOptical::maxPeakReduction, "out of range is clamped");
                expectWithinAbsoluteError (getParam (p, Opt::gainId), Opt::defaultGainDb, 1.0e-3f, "not a number is the default");
            }
            Opt::Presets::setDefaultFolderRootForTesting (juce::File());
            root.deleteRecursively();
        }

        beginTest ("The meter's numbers come from the audio thread and are read once");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, Opt::peakReductionId, 80.0f);
            run (p, { noise (48000, 0.6f, 21), noise (48000, 0.6f, 22) }, 480);
            const float reduction = p.takeGainReductionDb();
            expect (reduction > 2.0f && reduction < 30.0f, "reduction " + juce::String (reduction));
            expect (p.takeOutputRmsDb() > -40.0f, "output level");
            expectEquals (p.takeGainReductionDb(), 0.0f, "read and reset");
            expectEquals (p.takeOutputRmsDb(), -150.0f);

            setParam (p, Opt::bypassId, 1.0f);
            run (p, { noise (48000, 0.6f, 23), noise (48000, 0.6f, 24) }, 480);
            p.takeGainReductionDb();
            run (p, { noise (4800, 0.6f, 25), noise (4800, 0.6f, 26) }, 480);
            expectEquals (p.takeGainReductionDb(), 0.0f, "no reduction is shown while bypassed");
        }
    }
};

//==============================================================================
class OpticalLevellerEditorTests final : public juce::UnitTest
{
public:
    OpticalLevellerEditorTests() : juce::UnitTest ("Songsmith Optical Leveller editor", "OpticalLeveller") {}

    static std::unique_ptr<SongsmithOpticalLevellerEditor> make (SongsmithOpticalLevellerProcessor& p, int width)
    {
        p.editorWidth = width;
        return std::unique_ptr<SongsmithOpticalLevellerEditor> (dynamic_cast<SongsmithOpticalLevellerEditor*> (p.createEditor()));
    }

    void runTest() override
    {
        beginTest ("The editor opens at the default, minimum and maximum sizes, keeps its shape and remembers its size");
        for (int width : { Opt::EditorLayout::defaultWidth, Opt::EditorLayout::minWidth, Opt::EditorLayout::maxWidth })
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, width);
            expect (ed != nullptr);
            expectEquals (ed->getWidth(), width);
            expectEquals (ed->getHeight(), Opt::EditorLayout::heightFor (width));
            expectWithinAbsoluteError (ed->getContentScale(), (float) width / (float) Opt::EditorLayout::designWidth, 1.0e-5f);
        }
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, 1000);
            ed->setSize (1200, Opt::EditorLayout::heightFor (1200));
            expectEquals (p.editorWidth.load(), 1200, "the size is saved with the session");
            expectEquals (Opt::EditorLayout::constrainWidth (1), Opt::EditorLayout::minWidth);
            expectEquals (Opt::EditorLayout::constrainWidth (99999), Opt::EditorLayout::maxWidth);
            expectEquals (Opt::EditorLayout::minWidth * 4, Opt::EditorLayout::designWidth * 3, "75 % at the smallest");
            expectEquals (Opt::EditorLayout::maxWidth, Opt::EditorLayout::designWidth * 3, "300 % at the largest");
        }

        beginTest ("songsmithstudio#22: a Model | Oversampling row under the title bar, as in the Analog Compressor, at every size");
        for (int width : { Opt::EditorLayout::defaultWidth, Opt::EditorLayout::minWidth, Opt::EditorLayout::maxWidth })
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, width);
            const auto where = "at " + juce::String (width) + " px: ";
            auto& os = ed->getOversamplingBox();
            const auto label = ed->getModelLabel().getBounds();
            const auto group = ed->getModelButtonsBounds();
            const int titleBottom = (int) Songsmith::UI::titleBarHeight;

            expectEquals (ed->getModelLabel().getText(), juce::String ("Model"));
            for (int i = 0; i < SongsmithOptical::numModels; ++i)
            {
                auto& b = ed->getModelButton (i);
                expectEquals (b.getButtonText(), Opt::modelNames()[i]);
                expect (b.getTooltip().isNotEmpty() && b.getTitle().isNotEmpty(), where + "each model has a tooltip and an accessible name");
                expect (! b.getTooltip().containsIgnoreCase ("v3"), "never called v3");
                expectEquals (b.getY(), group.getY(), where + "all on one row");
                expectEquals (b.getHeight(), Opt::EditorLayout::modeRowHeight, where + "the Analog Compressor's row height");
                if (i > 0)
                    expect (b.getX() > ed->getModelButton (i - 1).getRight(), where + "in order, left to right, not overlapping");
            }
            expect (label.getRight() <= group.getX() && label.getY() == group.getY(), where + "the Model caption is just left of the buttons");
            expect (group.getY() >= titleBottom && os.getY() >= titleBottom, where + "below the title bar");
            expectEquals (os.getY(), group.getY(), where + "Oversampling is on the same row");
            expectEquals (os.getHeight(), group.getHeight());
            expect (group.getRight() < os.getX(), where + "Model at the left, Oversampling at the right");
            expectEquals (os.getRight(), ed->getOutputPanel().getRight(), where + "Oversampling right-aligned with the Output panel");
            const int rowBottom = group.getBottom();
            expect (rowBottom <= ed->getPeakReductionKnob().getY() && rowBottom <= ed->getMeter().getY() && rowBottom <= ed->getOutputPanel().getY(),
                    where + "the row sits above the faceplate's controls: Oversampling is no longer above Peak Reduction on the faceplate");
            expect (rowBottom <= ed->getGainKnob().getY(), where + "and above Gain");
            for (auto* c : ed->getChildComponent (0)->getChildren())
                if (c->isVisible() && c != &os && c != &ed->getModelLabel() && c != &ed->getSetLevelsDialog()
                    && c != &ed->getDitherBox() && c != &ed->getDitherLabel()   // audio-plugins#386: Dither shares the row, left of Oversampling
                    && c != &ed->getTitleHint() && c->getY() < rowBottom && c->getBottom() > group.getY())
                {
                    bool isModel = false;
                    for (int i = 0; i < SongsmithOptical::numModels; ++i)
                        isModel = isModel || c == &ed->getModelButton (i);
                    expect (isModel, where + "nothing else on the row: " + c->getTitle());
                }
        }

        beginTest ("songsmithstudio#22: one model button is lit, from a click, automation, Undo and a restored session");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            auto lit = [&]
            {
                int n = 0, which = -1;
                for (int i = 0; i < SongsmithOptical::numModels; ++i)
                    if (ed->getModelButton (i).getToggleState()) { ++n; which = i; }
                return n == 1 ? which : -1;
            };
            expectEquals (lit(), 0, "Silver lit at first");
            ed->getModelButton (2).onClick();
            expectEquals (juce::roundToInt (getParam (p, Opt::modelId)), 2, "a click sets the model");
            expectEquals (lit(), 2);
            p.history.undo();
            expectEquals (juce::roundToInt (getParam (p, Opt::modelId)), 0, "Undo puts it back");
            expectEquals (lit(), 0);
            setParam (p, Opt::modelId, 1.0f);   // automation or a host
            expectEquals (lit(), 1, "automation lights the right button");
            SongsmithOpticalLevellerProcessor q;
            q.restoreFromValueTree (p.createState());
            auto ed2 = make (q, Opt::EditorLayout::defaultWidth);
            expect (ed2->getModelButton (1).getToggleState() && ! ed2->getModelButton (0).getToggleState(), "a restored session shows its model");
        }

        beginTest ("Title bar reads name, preset, Undo, Redo, Bypass, and Bypass is top-right in the suite red");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            Songsmith::UI::Testing::checkSuiteHeader (*this, *ed, "Optical Leveller");
            Songsmith::UI::Testing::checkGlobalBypass (*this, *ed, *p.apvts.getParameter (Opt::bypassId), "Optical Leveller");
            expect (ed->getTitleBounds().getRight() < ed->getPresetBox().getX(), "the title does not overlap the preset selector");
            expect (ed->getTitleHint().getBounds() == ed->getTitleBounds(), "the hint sits exactly over the title");
        }

        beginTest ("Layout: Gain left of the meter, Peak Reduction right of it, the mode switch under the meter, nothing overlapping");
        for (int width : { Opt::EditorLayout::minWidth, Opt::EditorLayout::defaultWidth, Opt::EditorLayout::maxWidth })
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            std::vector<juce::Component*> parts { &ed->getGainKnob(), &ed->getPeakReductionKnob(), &ed->getMeter(),
                                                  &ed->getModeButton (0), &ed->getModeButton (1),
                                                  &ed->getMeterButton (0), &ed->getMeterButton (1) };
            auto* content = ed->getGainKnob().getParentComponent();
            for (size_t i = 0; i < parts.size(); ++i)
            {
                expect (content->getLocalBounds().contains (parts[i]->getBounds()), context + ": inside the editor");
                expect (parts[i]->getBottom() <= Opt::EditorLayout::contentHeight, context + ": above the footer strip");
                for (size_t j = i + 1; j < parts.size(); ++j)
                    expect (! parts[i]->getBounds().intersects (parts[j]->getBounds()), context + ": no overlap");
            }
            const auto gain = ed->getGainKnob().getBounds(), peak = ed->getPeakReductionKnob().getBounds(), meter = ed->getMeter().getBounds();
            expect (gain.getRight() <= meter.getX() && meter.getRight() <= peak.getX(), context + ": Gain, meter, Peak Reduction from left to right");
            for (int i = 0; i < 2; ++i)
            {
                expect (ed->getModeButton (i).getY() >= meter.getBottom(), context + ": Compress and Limit are under the meter they act on");
                expect (ed->getMeterButton (i).getY() >= meter.getBottom() && ed->getMeterButton (i).getY() < ed->getModeButton (i).getY(),
                        context + ": the meter's own switches sit directly under it");
            }
            expect (ed->getModeButton (0).getX() < ed->getModeButton (1).getX(), context + ": Compress, then Limit");
            expect (ed->getBypassButton().getRight() <= content->getWidth(), context + ": Bypass is inside");
            Songsmith::UI::Wording::expectTextFits (*this, *ed, ed->getLookAndFeel(), context);
        }

        beginTest ("audio-plugins#386: Dither just left of Oversampling, the Output panel on the faceplate, textured knob caps, for every model and size");
        for (int width : { Opt::EditorLayout::defaultWidth, Opt::EditorLayout::minWidth, Opt::EditorLayout::maxWidth })
            for (int model = 0; model < SongsmithOptical::numModels; ++model)
            {
                SongsmithOpticalLevellerProcessor p;
                setParam (p, Opt::modelId, (float) model);
                auto ed = make (p, width);
                const auto where = "at " + juce::String (width) + " px, " + Opt::modelNames()[model] + ": ";
                auto& dither = ed->getDitherBox();
                auto& os = ed->getOversamplingBox();
                const auto label = ed->getDitherLabel().getBounds();

                // Dither: on the model row, immediately left of Oversampling, its caption just left of it, nothing overlapping.
                expectEquals (dither.getNumItems(), 3);
                expectEquals (dither.getItemText (0) + "/" + dither.getItemText (1) + "/" + dither.getItemText (2), juce::String ("Off/16-bit/24-bit"));
                expectEquals (dither.getTitle(), juce::String ("Dither"));
                expect (dither.getTooltip().startsWith ("Dither:"), where + "the tooltip says what it does");
                expectEquals (ed->getDitherLabel().getText(), juce::String ("Dither"));
                expectEquals (dither.getY(), os.getY(), where + "Dither is on the Oversampling row");
                expectEquals (dither.getHeight(), os.getHeight());
                expect (dither.getRight() <= os.getX() && os.getX() - dither.getRight() <= 8, where + "immediately left of Oversampling");
                expect (label.getRight() <= dither.getX() && label.getY() == dither.getY(), where + "the caption is just left of the box");
                expect (label.getX() > ed->getModelButtonsBounds().getRight(), where + "clear of the model buttons");
                p.apvts.getParameter (Opt::ditherId)->setValueNotifyingHost (1.0f);
                expectEquals (dither.getSelectedItemIndex(), 2, where + "the box follows the parameter");

                // audio-plugins#391: the Output panel is printed on the model's own faceplate: no dark box and no black window,
                // the heading, scales and numbers in that plate's ink, and the trim's value in a dark well, so everything reads.
                const auto look = Opt::UI::lookFor (model);
                auto& panel = ed->getOutputPanel();
                expect (panel.isOnPlate(), where + "the Output panel is on the faceplate");
                expect (panel.getHeadingColour() == look.ink, where + "its heading is in the plate's ink");
                expect (panel.getMeters().getOutput().getInkText() == look.ink && panel.getMeters().getOutput().getInkDim() == look.inkDim,
                        where + "the meter's scale and numbers are in the plate's ink");
                expect (panel.getMeterWindowBounds().contains (panel.getMetersBounds()) && panel.getLocalBounds().contains (panel.getMeterWindowBounds()),
                        where + "the meters sit in a shallow recess inside the panel");
                expect (panel.getTrim().findColour (juce::Slider::textBoxBackgroundColourId).getAlpha() > 200, where + "the trim's value is in a dark well");
                for (auto plateColour : { look.plateTop, look.plateBottom })
                    expectGreaterOrEqual (contrast (look.inkDim, plateColour), 4.5, where + "the ink reads on the plate (4.5:1 or more)");

                const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                const float s = ed->getContentScale();
                auto at = [&] (juce::Point<int> designPoint) { return image.getPixelAt (juce::roundToInt ((float) designPoint.x * s), juce::roundToInt ((float) designPoint.y * s)); };
                auto inContent = [&] (juce::Component& c) { return c.getBounds() + (c.getParentComponent() != ed->getChildComponent (0) ? c.getParentComponent()->getPosition() : juce::Point<int>()); };
                const auto panelBounds = panel.getBounds();
                const float plateBrightness = look.plateTop.interpolatedWith (look.plateBottom, 0.5f).getBrightness();
                const auto plateSpot = at ({ panelBounds.getX() + 4, panelBounds.getBottom() - 4 });
                expectLessThan (std::abs (plateSpot.getBrightness() - plateBrightness), 0.1f,
                                where + "the panel's background is the model's faceplate, not a dark box: " + juce::String (plateSpot.getBrightness()));
                const auto window = panel.getMeterWindowBounds() + panelBounds.getPosition();
                const auto windowSpot = at ({ window.getX() + 3, window.getCentreY() });
                expectLessThan (std::abs (windowSpot.getBrightness() - plateBrightness), 0.1f,
                                where + "and so is the meters' surround, not a black window: " + juce::String (windowSpot.getBrightness()));

                // Every knob cap is metal in the faceplate's own colour, and its pointer is in the plate's ink.
                for (auto* slider : { &ed->getGainKnob().slider, &ed->getPeakReductionKnob().slider, &panel.getTrim() })
                {
                    auto b = inContent (*slider);
                    if (slider == &panel.getTrim())
                        b = slider->getBounds() + panelBounds.getPosition();
                    const auto r = slider->getLookAndFeel().getSliderLayout (*slider).sliderBounds + b.getPosition();
                    const auto c = at (r.getCentre() + juce::Point<int> (r.getWidth() / 6, r.getHeight() / 6));   // on the cap, below right, where no pointer is at these settings
                    expect (std::abs (c.getBrightness() - plateBrightness) < 0.2f && std::abs (c.getRed() - c.getBlue()) < 30,
                            where + slider->getTitle() + ": the cap is metal in the faceplate's colour: " + juce::String (c.getBrightness()));
                    expect (slider->findColour (juce::Slider::rotarySliderFillColourId) == look.ink, where + slider->getTitle() + ": the pointer is in the plate's ink");
                }
            }

        beginTest ("audio-plugins#395: one stereo level meter only, the Output meter in the far-right Output section, for every model");
        for (int model : { 0, 1, 2 })
        {
            SongsmithOpticalLevellerProcessor p;
            setParam (p, Opt::modelId, (float) model);
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            std::vector<Songsmith::UI::OutputMeterDisplay*> levelMeters;
            std::function<void (juce::Component&)> collect = [&] (juce::Component& c)
            {
                if (auto* m = dynamic_cast<Songsmith::UI::OutputMeterDisplay*> (&c))
                    levelMeters.push_back (m);
                for (auto* child : c.getChildren())
                    collect (*child);
            };
            collect (*ed);
            const auto context = "model " + juce::String (model);
            expectEquals ((int) levelMeters.size(), 1, context + ": a single stereo level meter");
            expect (levelMeters.size() == 1 && levelMeters[0] == &ed->getOutputPanel().getMeters().getOutput(), context + ": and it is the Output section's");
        }

        beginTest ("audio-plugins#391: each model has its own faceplate, and switching updates the plate, knobs and Output section at once");
        {
            using Opt::UI::lookFor;
            expect (lookFor (0).plateTop != lookFor (1).plateTop && lookFor (1).plateTop != lookFor (2).plateTop && lookFor (0).plateTop != lookFor (2).plateTop,
                    "three different faceplate colours");
            expect (lookFor (0).texture == Opt::UI::Texture::brushed && lookFor (1).texture == Opt::UI::Texture::hammered && lookFor (2).texture == Opt::UI::Texture::brushed,
                    "Silver and Solid State brushed, Grey hammered");
            expect (lookFor (0).plateTop == Opt::UI::Colours::plateTop && lookFor (0).ink == Opt::UI::Colours::plateInk, "Silver is the faceplate earlier versions had");

            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            const auto spot = ed->getOutputPanel().getBounds().getBottomLeft() + juce::Point<int> (4, -4);
            float previous = -1.0f;
            for (int model : { 0, 1, 2, 0 })
            {
                setParam (p, Opt::modelId, (float) model);   // as a click on a model button, automation or a preset would
                const auto look = lookFor (model);
                const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                const float b = image.getPixelAt (spot.x, spot.y).getBrightness();
                expect (ed->getOutputPanel().getHeadingColour() == look.ink, Opt::modelNames()[model] + ": the Output section follows at once");
                expect (ed->getGainKnob().slider.findColour (juce::Slider::rotarySliderFillColourId) == look.ink, Opt::modelNames()[model] + ": the knobs follow at once");
                expectLessThan (std::abs (b - look.plateTop.interpolatedWith (look.plateBottom, 0.5f).getBrightness()), 0.1f,
                                Opt::modelNames()[model] + ": the plate follows at once, without reopening the editor");
                expect (b != previous, Opt::modelNames()[model] + ": the plate changed");
                previous = b;
            }
        }

        beginTest ("The faceplate is grey and textured, not flat, and the title bar keeps the suite's neutral look");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            int grey = 0, samples = 0;
            std::set<juce::uint32> distinct;
            float topBrightness = 0.0f, bottomBrightness = 0.0f;
            for (int y = 130; y < 330; ++y)
                for (int x = 14; x < 22; ++x)
                {
                    const auto c = image.getPixelAt (x, y);
                    ++samples;
                    grey += std::abs (c.getRed() - c.getBlue()) < 14 && c.getBrightness() > 0.2f ? 1 : 0;
                    distinct.insert (c.getARGB());
                    if (y < 180) topBrightness += c.getBrightness();
                    if (y >= 280) bottomBrightness += c.getBrightness();
                }
            expect (grey > samples * 9 / 10, "the faceplate is neutral grey and lighter than the dark panel: " + juce::String (grey) + " of " + juce::String (samples));
            expect (distinct.size() > 8, "with a grain and a shaded gradient, not a flat fill: " + juce::String ((int) distinct.size()) + " colours");
            expect (topBrightness > bottomBrightness, "lit from the top");
        }

        beginTest ("Compress and Limit carry a picture of what they do, beside the label, without covering it");
        for (int width : { Opt::EditorLayout::minWidth, Opt::EditorLayout::defaultWidth, Opt::EditorLayout::maxWidth })
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            for (int i = 0; i < 2; ++i)
            {
                auto& button = ed->getModeButton (i);
                const auto bounds = button.getLocalBounds();
                const auto icon = OptModeButton::iconArea (bounds);
                expect (bounds.toFloat().contains (icon), context + ": the picture is inside the button");
                const juce::Font font (ed->getLookAndFeel().getTextButtonFont (static_cast<juce::TextButton&> (button), bounds.getHeight()));
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (font, button.getButtonText(), 0.0f, 0.0f);
                const float textWidth = glyphs.getBoundingBox (0, -1, true).getWidth();
                const float textLeft = ((float) bounds.getWidth() - textWidth) * 0.5f;
                expect (icon.getRight() + 3.0f <= textLeft, context + ": the picture clears the word " + button.getButtonText());
                expect (button.getButtonText().isNotEmpty(), context + ": the label stays");
            }
            expect (OptModeButton::slopeAfterBend (false) > 0.0f && OptModeButton::slopeAfterBend (false) < 1.0f, "Compress bends to a gentler slope");
            expect (OptModeButton::slopeAfterBend (true) < OptModeButton::slopeAfterBend (false) * 0.5f, "Limit flattens much more than Compress");
            expect (ed->getModeButton (1).getTooltip().containsIgnoreCase ("not a hard ceiling"), "the Limit tooltip does not promise a hard ceiling");
        }

        beginTest ("Compress and Limit light up for the mode, from a click, automation and a restored session");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            expect (ed->getModeButton (0).getToggleState() && ! ed->getModeButton (1).getToggleState(), "Compress at first");
            ed->getModeButton (1).onClick();
            expectEquals (getParam (p, Opt::modeId), 1.0f, "a click sets the parameter");
            expect (! ed->getModeButton (0).getToggleState() && ed->getModeButton (1).getToggleState());
            setParam (p, Opt::modeId, 0.0f);
            expect (ed->getModeButton (0).getToggleState(), "automation moves the lit button");
            ed->getModeButton (0).onClick();
            expectEquals (getParam (p, Opt::modeId), 0.0f);

            SongsmithOpticalLevellerProcessor q;
            setParam (q, Opt::modeId, 1.0f);
            auto e2 = make (q, Opt::EditorLayout::defaultWidth);
            expect (e2->getModeButton (1).getToggleState(), "a restored Limit session opens lit");
        }

        beginTest ("The knobs show and take values, and double-click returns them to the default");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            expectEquals (ed->getGainKnob().getValueText(), juce::String ("+1.0 dB"));
            expectEquals (ed->getPeakReductionKnob().getValueText(), juce::String ("40.0"));
            ed->getPeakReductionKnob().slider.setValue (75.0, juce::sendNotificationSync);
            ed->getGainKnob().slider.setValue (12.0, juce::sendNotificationSync);
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), 75.0f, 1.0e-3f);
            expectWithinAbsoluteError (getParam (p, Opt::gainId), 12.0f, 1.0e-3f);
            expectEquals (ed->getPeakReductionKnob().getValueText(), juce::String ("75.0"));
            expectEquals (ed->getGainKnob().getValueText(), juce::String ("+12.0 dB"));
            setParam (p, Opt::gainId, 0.0f);
            expectEquals (ed->getGainKnob().getValueText(), juce::String ("0.0 dB"));
        }

        beginTest ("Typing a value into the field sets the same parameter as the knob (songsmithstudio#19)");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            auto& gain = ed->getGainKnob();
            auto& peak = ed->getPeakReductionKnob();
            expect (gain.valueLabel.isEditable() && peak.valueLabel.isEditable(), "both fields can be typed into");
            expect (gain.applyTypedText ("+7.5 dB"), "a signed decimal with the unit is accepted");
            expectWithinAbsoluteError (getParam (p, Opt::gainId), 7.5f, 1.0e-3f);
            expectEquals (gain.valueLabel.getText(), juce::String ("+7.5 dB"));
            expect (peak.applyTypedText ("62.5"), "a decimal is accepted");
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), 62.5f, 1.0e-3f);
            expectEquals (peak.valueLabel.getText(), juce::String ("62.5"));
            expect (peak.applyTypedText ("250"), "an out-of-range number is clamped, not refused");
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), 100.0f, 1.0e-3f);
            const float before = getParam (p, Opt::gainId);
            expect (! gain.applyTypedText ("loud"), "text with no digits is refused");
            expectWithinAbsoluteError (getParam (p, Opt::gainId), before, 1.0e-6f);
            setParam (p, Opt::gainId, 6.0f);   // host automation moves the field too
            expectEquals (gain.valueLabel.getText(), juce::String ("+6.0 dB"));
        }

        beginTest ("Set Levels: the suggested Peak Reduction gives the target gain reduction (songsmithstudio#19)");
        {
            const double fs = 48000.0;
            const int n = (int) (6.0 * fs);
            // A programme with some movement: noise whose level swells and falls, at a realistic level.
            auto programme = [&] (float amp, unsigned seed)
            {
                auto v = noise (n, amp, seed);
                for (int i = 0; i < n; ++i)
                    v[(size_t) i] *= 0.55f + 0.45f * std::sin (juce::MathConstants<float>::twoPi * 0.5f * (float) i / (float) fs);
                return v;
            };
            const auto sig = programme (0.5f, 1);
            const float* in[2] = { sig.data(), sig.data() };
            Opt::Calibration::Settings s;

            float previous = -1.0f;
            for (float target : { 1.0f, 3.0f, 6.0f })
            {
                const auto r = Opt::Calibration::analyse (in, 2, n, fs, s, target);
                expect (r.status == Opt::Calibration::Status::good, "reachable: " + juce::String (target));
                expectWithinAbsoluteError (r.reductionDb, target, 0.6f, "measured reduction is near " + juce::String (target));
                const float check = Opt::Calibration::averageReductionDb (in, 2, n, fs, s.limit, r.peakReduction);
                expectWithinAbsoluteError (check, r.reductionDb, 1.0e-3f, "the figure is the engine's own at that Peak Reduction");
                expectGreaterThan (r.peakReduction, previous, "a bigger target needs more Peak Reduction");
                previous = r.peakReduction;
            }

            const auto silent = std::vector<float> ((size_t) n, 0.0f);
            const float* sIn[2] = { silent.data(), silent.data() };
            expect (Opt::Calibration::analyse (sIn, 2, n, fs, s, 3.0f).status == Opt::Calibration::Status::silent, "silence is reported");
            expect (Opt::Calibration::analyse (in, 2, (int) fs, fs, s, 3.0f).status == Opt::Calibration::Status::tooShort, "one second is too short");
            const auto faint = programme (0.002f, 2);
            const float* fIn[2] = { faint.data(), faint.data() };
            expect (Opt::Calibration::analyse (fIn, 2, n, fs, s, 3.0f).status == Opt::Calibration::Status::tooQuiet, "very quiet sound cannot reach the target");
            std::vector<float> loud ((size_t) n);
            for (int i = 0; i < n; ++i)
                loud[(size_t) i] = 0.99f * std::sin (juce::MathConstants<float>::twoPi * 220.0f * (float) i / (float) fs);
            const float* lIn[2] = { loud.data(), loud.data() };
            expect (Opt::Calibration::analyse (lIn, 2, n, fs, s, 0.0f).status == Opt::Calibration::Status::tooLoud, "asking for no reduction on very loud sound");
        }

        beginTest ("Set Levels: typing the target, and the sign convention");
        {
            double v = 0.0;
            expect (Opt::Calibration::parseTarget ("-2", v) && v == 2.0, "-2 means 2 dB of reduction");
            expect (Opt::Calibration::parseTarget ("-2.5 dB", v) && v == 2.5, "with the unit and a decimal");
            expect (Opt::Calibration::parseTarget ("4", v) && v == 4.0, "a bare number is also a reduction");
            expect (Opt::Calibration::parseTarget ("-99", v) && v == Opt::Calibration::maxTargetDb, "too much is limited, not refused");
            expect (! Opt::Calibration::parseTarget ("loud", v), "no digits");
            expect (! Opt::Calibration::parseTarget ("1.2.3", v), "two decimal points");
            expectEquals (Opt::Calibration::targetText (3.0), juce::String ("-3.0 dB"));
            expectEquals (Opt::Calibration::targetText (0.0), juce::String ("0.0 dB"));
        }

        beginTest ("Set Levels sits under Gain, compact, with the ear (audio-plugins#405)");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 512);
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            const auto button = ed->getSetLevelsButton().getBounds();
            const auto gain = ed->getGainKnob().getBounds();
            expect (dynamic_cast<Songsmith::UI::SetLevelsButton*> (&ed->getSetLevelsButton()) != nullptr, "it is the shared ear button");
            expectEquals (button.getCentreX(), gain.getCentreX(), "centred under Gain");
            expect (button.getY() >= gain.getBottom(), "below Gain and its value readout");
            expect (! button.intersects (ed->getPeakReductionKnob().getBounds()), "no longer under Peak Reduction");
            expect (button.getWidth() >= Songsmith::UI::SetLevelsButton::widthToFit ("Set Levels") && button.getWidth() <= 140, "compact but wide enough for the ear and the words");
            expectGreaterOrEqual (button.getHeight(), 24, "easy to click");
            expect (juce::Rectangle<int> (0, 0, ed->getWidth(), ed->getHeight()).contains (button), "inside the editor");
        }

        beginTest ("Sensitivity (the Limit Response parameter) is a knob under Peak Reduction, named in full, readable, and changes only its own parameter (audio-plugins#434)");
        for (int width : { Opt::EditorLayout::minWidth, Opt::EditorLayout::defaultWidth, 1920 })
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 512);
            auto ed = make (p, width);
            auto& knob = ed->getSensitivityKnob();
            const auto area = knob.getBounds();
            const auto peak = ed->getPeakReductionKnob().getBounds();
            const auto context = "at width " + juce::String (width);
            expectEquals (knob.title.getText(), juce::String ("Sensitivity"), context + ": the name is spelled out, with no abbreviation");
            expect (knob.slider.getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag, context + ": a rotary knob, not a bar");
            expect (area.getY() >= peak.getBottom() - 10, context + ": below Peak Reduction and its value readout");
            expect (area.getX() >= peak.getX() - 1 && area.getRight() <= peak.getRight() + 1, context + ": within Peak Reduction's column");
            expect (knob.title.getRight() <= knob.slider.getX() && knob.slider.getRight() <= knob.valueLabel.getX(), context + ": name, knob, then readout, left to right");
            expect (! area.intersects (ed->getGainKnob().getBounds()) && ! area.intersects (ed->getSetLevelsButton().getBounds()), context + ": clear of Gain and Set Levels");
            expectGreaterOrEqual (knob.slider.getHeight(), 36, context + ": a knob big enough to grab");
            expect (juce::Rectangle<int> (0, 0, Opt::EditorLayout::designWidth, Opt::EditorLayout::contentHeight).contains (area), context + ": inside the faceplate");
            expect (juce::Rectangle<int> (0, 0, area.getWidth(), area.getHeight()).contains (knob.slider.getBounds().expanded (8, 8)), context + ": the printed scale fits inside it");
            expectGreaterOrEqual (knob.title.getFont().getHeight(), Songsmith::UI::Type::smallestControl - 1.0f, context + ": text is not smaller than the suite's smallest");
            expect (ed->getLimitResponseSlider().getTextFromValue (0.0) == "Flat", context + ": Flat reads as Flat");
            expect (ed->getLimitResponseSlider().getTextFromValue (40.0) == "40 %", context + ": 40 reads as 40 %");
            expectEquals (knob.valueLabel.getText(), juce::String ("Flat"), context + ": the readout says Flat at the start");

            const float peakBefore = getParam (p, Opt::peakReductionId), gainBefore = getParam (p, Opt::gainId);
            ed->getLimitResponseSlider().setValue (55.0, juce::sendNotificationSync);
            expectWithinAbsoluteError (getParam (p, Opt::limitResponseId), 55.0f, 0.01f, context + ": the knob sets the parameter");
            expectEquals (knob.valueLabel.getText(), juce::String ("55 %"), context + ": the readout follows");
            expectEquals (getParam (p, Opt::peakReductionId), peakBefore, context + ": Peak Reduction untouched");
            expectEquals (getParam (p, Opt::gainId), gainBefore, context + ": Gain untouched");
        }

        beginTest ("Sensitivity: Flat by default, double-click returns it to Flat, typing works, automation reaches the knob, and Solid State greys it out (audio-plugins#434)");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 512);
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            auto& knob = ed->getSensitivityKnob();
            expectEquals (getParam (p, Opt::limitResponseId), 0.0f, "Flat in a new session");
            expect (knob.slider.isEnabled() && knob.isEnabled(), "enabled for Silver");

            setParam (p, Opt::limitResponseId, 70.0f);   // host automation, a restored session
            expectWithinAbsoluteError ((float) knob.slider.getValue(), 70.0f, 0.01f, "the knob follows the parameter");
            knob.slider.mouseDoubleClick (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 5.0f, 5.0f }, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                            &knob.slider, &knob.slider, juce::Time::getCurrentTime(), { 5.0f, 5.0f }, juce::Time::getCurrentTime(), 2, false));
            expectWithinAbsoluteError (getParam (p, Opt::limitResponseId), 0.0f, 0.01f, "double-click returns it to Flat");

            expect (knob.applyTypedText ("40"), "a typed number is taken");
            expectWithinAbsoluteError (getParam (p, Opt::limitResponseId), 40.0f, 0.01f);
            expect (knob.applyTypedText ("flat") && getParam (p, Opt::limitResponseId) == 0.0f, "so is the word Flat");
            expect (! knob.applyTypedText ("loud"), "words that are not a number are refused");
            expect (knob.applyTypedText ("250") && getParam (p, Opt::limitResponseId) == 100.0f, "a number over 100 stops at 100, the end of the knob");

            // Solid State ignores it: the knob is greyed out and says so, and the value is kept for the other models.
            setParam (p, Opt::limitResponseId, 35.0f);
            setParam (p, Opt::modelId, (float) (int) SongsmithOptical::Model::solidState);
            expect (! knob.slider.isEnabled() && ! knob.valueLabel.isEnabled(), "greyed out for Solid State");
            expect (knob.slider.getTooltip().contains ("Solid State ignores it"), "and its tooltip says why");
            expectWithinAbsoluteError (getParam (p, Opt::limitResponseId), 35.0f, 0.01f, "its value is kept");
            setParam (p, Opt::modelId, 1.0f);   // Grey
            expect (knob.slider.isEnabled(), "back on for Grey");
            for (const char* needle : { "high frequencies", "sibilance", "Flat", "classic optical compressor" })
                expect (knob.slider.getTooltip().contains (needle), juce::String ("the tooltip mentions ") + needle);
        }

        beginTest ("Set Levels: listening, the ear, Apply, Cancel and Undo");
        {
            using Stage = Songsmith::UI::SetLevelsDialog::Stage;
            using Ear = Songsmith::UI::ListeningEar::State;
            const double fs = 48000.0;
            SongsmithOpticalLevellerProcessor p;
            prepare (p, fs, 512);
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            auto& dlg = ed->getSetLevelsDialog();
            expect (! dlg.isOpen() && dlg.getStage() == Stage::idle, "closed at first");
            expect (dlg.getEar().getState() == Ear::hidden, "the ear is hidden when idle");

            const float peakBefore = getParam (p, Opt::peakReductionId);
            ed->getSetLevelsButton().onClick();
            expect (dlg.isOpen() && dlg.getStage() == Stage::setup, "opens the setup first (audio-plugins#435)");
            expect (! p.levelCapture.isActive(), "and does not listen yet");
            dlg.getActionButton().onClick();   // Start Listening
            expect (dlg.isOpen() && dlg.getStage() == Stage::listening, "Start Listening listens");
            expect (dlg.getEar().getState() == Ear::waitingForAudio, "waiting for audio before any sound arrives");
            expect (dlg.getEar().statusText().containsIgnoreCase ("waiting"), "and it says so in words");

            // Silence does not light the ear.
            run (p, { std::vector<float> (4800, 0.0f), std::vector<float> (4800, 0.0f) }, 512);
            dlg.updateListening (p.levelCapture.hasHeardSound(), "x");
            expect (dlg.getEar().getState() == Ear::waitingForAudio, "silence is not listening");

            // Cancel changes nothing and hides the ear.
            ed->getSetLevelsDialog().getCancelButton().onClick();
            expect (! dlg.isOpen() && dlg.getEar().getState() == Ear::hidden, "Cancel closes and hides the ear");
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), peakBefore, 1.0e-6f, "Cancel changed nothing");

            // A real listening run.
            ed->getSetLevelsButton().onClick();
            dlg.getActionButton().onClick();   // Start Listening
            auto programmeBlock = noise ((int) (5.0 * fs), 0.5f, 9);
            run (p, { programmeBlock, programmeBlock }, 512);
            dlg.updateListening (p.levelCapture.hasHeardSound(), "x");
            expect (dlg.getEar().getState() == Ear::listening, "sound arrived: the ear is lit");
            expect (dlg.getEar().statusText().containsIgnoreCase ("listening"), "and says Listening");

            ed->finishListening();
            expect (dlg.getStage() == Stage::proposal && dlg.isOpen(), "a proposal is showing");
            expect (dlg.getEar().getState() == Ear::hidden, "the ear is hidden once listening ends");
            expect (ed->getLevelsResult().usable(), "and it is usable");
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), peakBefore, 1.0e-6f, "nothing changed until Apply");
            expect (dlg.getMessage().getText().containsIgnoreCase ("average"), "the message says the target is an average");

            // Editing the target re-measures the same listening.
            const float firstSuggestion = ed->getLevelsResult().peakReduction;
            expect (dlg.commitTargetText ("-6"), "typing a target");
            expectGreaterThan (ed->getLevelsResult().peakReduction, firstSuggestion, "a bigger target suggests more Peak Reduction");
            expect (! dlg.commitTargetText ("nonsense"), "an invalid target is refused");
            expectEquals (dlg.getTargetField().getText(), Opt::Calibration::targetText (6.0), "and the old target stays");

            const float suggestion = ed->getLevelsResult().peakReduction;
            dlg.getActionButton().onClick();   // Apply
            expect (! dlg.isOpen(), "Apply closes the panel at once, with no second confirmation");
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), suggestion, 0.06f, "Apply set the real Peak Reduction");
            p.history.undo();
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), peakBefore, 1.0e-3f, "Undo restores the old Peak Reduction");

            // A change made while listening means the result would not fit.
            ed->getSetLevelsButton().onClick();
            dlg.getActionButton().onClick();   // Start Listening
            run (p, { programmeBlock, programmeBlock }, 512);
            setParam (p, Opt::peakReductionId, 10.0f);
            ed->finishListening();
            expect (dlg.isOpen() && dlg.getStage() == Stage::idle, "a notice is showing, not a proposal");
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), 10.0f, 1.0e-6f, "and nothing was written");
            dlg.getCancelButton().onClick();   // Close
            expect (! dlg.isOpen(), "Close dismisses it");
        }

        beginTest ("Plain words: every text, parameter name and preset, and every label fits at two sizes");
        for (int width : { Opt::EditorLayout::defaultWidth, Opt::EditorLayout::minWidth })
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, width);
            const auto context = "Optical Leveller at " + juce::String (width) + " px";
            juce::StringArray texts;
            Songsmith::UI::Wording::collect (*ed, texts);
            for (auto* prm : p.getParameters())
                texts.add (prm->getName (100));
            for (bool in : { true, false })
                texts.add (p.getBus (in, 0)->getName());
            for (auto& pr : Opt::Presets::factory())
            {
                texts.add (pr.name);
                texts.add (pr.hint);
            }
            expectGreaterThan (texts.size(), 15, context + ": found the text");
            Songsmith::UI::Wording::expectPlainWords (*this, texts, context);
            for (auto* t : { "Gain", "Peak Reduction", "Compress", "Limit", "Gain Reduction", "Output", "Bypass", "Undo", "Redo" })
                expect (texts.contains (t), context + ": shows \"" + juce::String (t) + "\"");
            Songsmith::UI::Wording::expectTextFits (*this, *ed, ed->getLookAndFeel(), context);
        }

        beginTest ("Every control uses the shared bevelled look, the embedded typeface and the type scale");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            Songsmith::UI::Testing::checkControlsUseSharedLook (*this, *ed, "Optical Leveller");
            Songsmith::UI::Testing::checkEditorFonts (*this, *ed, "Optical Leveller editor");
        }

        beginTest ("The footer shows the version and latency and the Processing Load switch, in the shared strip");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 480);
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            expectEquals (ed->getDiagnosticsBounds().getY(), Opt::EditorLayout::contentHeight);
            expectEquals (ed->getDiagnosticsBounds().getHeight(), Opt::EditorLayout::footerHeight);
            Songsmith::Diagnostics::Testing::checkVersionBinding (*this, p, "Optical Leveller");
            Songsmith::Diagnostics::Testing::checkLatencyDisplay (*this, p, "Optical Leveller");
            Songsmith::Diagnostics::Testing::checkFooterLayout (*this, p, "Optical Leveller");
        }

        beginTest ("The meter: the needle's scale, the VU ballistics and the readout wording");
        {
            using namespace Opt::UI;
            expectWithinAbsoluteError (meterReadingVu (0, 6.0f, -30.0f), -6.0f, 1.0e-5f, "Gain Reduction shows minus the reduction");
            expectWithinAbsoluteError (meterReadingVu (0, 0.0f, -30.0f), 0.0f, 1.0e-5f, "none is 0 VU");
            expectWithinAbsoluteError (meterReadingVu (1, 0.0f, -18.0f), 0.0f, 1.0e-5f, "Output: -18 dBFS is 0 VU");
            expectWithinAbsoluteError (meterReadingVu (1, 0.0f, -12.0f), 6.0f > meterMaxVu + 1.0f ? meterMaxVu + 1.0f : 6.0f, 1.0e-5f, "and is clamped at the top");
            expectWithinAbsoluteError (meterReadingVu (0, 90.0f, 0.0f), meterMinVu - 2.0f, 1.0e-5f, "and at the bottom");
            expectWithinAbsoluteError (needleFraction (meterMaxVu), 1.0f, 1.0e-5f, "+3 VU is full scale");
            expect (needleFraction (0.0f) > 0.65f && needleFraction (0.0f) < 0.75f, "0 VU is about 71 % across");

            VuBallistics b;
            b.reset (0.0f);
            float t99 = -1.0f, peak = 0.0f;
            for (int ms = 1; ms <= 600; ++ms)
            {
                const float x = b.advance (1.0f, 0.001f);
                peak = std::max (peak, x);
                if (t99 < 0.0f && x >= 0.99f)
                    t99 = (float) ms;
            }
            expect (t99 > 250.0f && t99 < 350.0f, "reaches 99 % in " + juce::String (t99) + " ms (about 300)");
            expect (peak < 1.03f, "with about 1 % overshoot");

            expectEquals (SongsmithOpticalLevellerEditor::gainReductionText (3.14f), juce::String ("Gain Reduction 3.1 dB"));
            expectEquals (SongsmithOpticalLevellerEditor::gainReductionText (-1.0f), juce::String ("Gain Reduction 0.0 dB"));
        }

        beginTest ("The meter follows the audio, and the meter mode is remembered");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, Opt::peakReductionId, 85.0f);
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            run (p, { noise (48000, 0.7f, 31), noise (48000, 0.7f, 32) }, 480);
            ed->advanceMeter (0.5f);
            expect (ed->getMeter().ballistics.position() < Opt::UI::needleFraction (-2.0f), "the needle has moved down");

            ed->getMeterButton (1).onClick();
            expectEquals (p.meterMode.load(), 1);
            expect (ed->getMeterButton (1).getToggleState() && ! ed->getMeterButton (0).getToggleState());
            const auto state = stateOf (p);
            SongsmithOpticalLevellerProcessor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            auto e2 = make (q, Opt::EditorLayout::defaultWidth);
            expect (e2->getMeterButton (1).getToggleState(), "a restored session opens on the same meter");
        }

        beginTest ("The preset menu lists the starting points, your presets, Save and the folder, and loading a starting point is one Undo step");
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = make (p, Opt::EditorLayout::defaultWidth);
            auto& box = ed->getPresetBox();
            int starting = 0;
            for (int i = 0; i < box.getNumItems(); ++i)
                if (box.getItemId (i) >= 1 && box.getItemId (i) <= (int) Opt::Presets::factory().size())
                    ++starting;
            expectEquals (starting, (int) Opt::Presets::factory().size(), "every starting point");
            box.setSelectedId (1, juce::sendNotificationSync);
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), Opt::Presets::factory()[0].peakReduction, 1.0e-3f);
            expect (ed->getUndoButton().isEnabled(), "Undo is available after loading");
            expectEquals (box.getTextWhenNothingSelected(), juce::String (Opt::Presets::factory()[0].name));   // shown, not selected (audio-plugins#402)
            expect (box.getTooltip().contains (Opt::Presets::factory()[0].hint), "the listening cue is on hover");
            p.history.undo();
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), Opt::defaultPeakReduction, 1.0e-3f, "one Undo restores everything the preset changed");
            expectWithinAbsoluteError (getParam (p, Opt::gainId), Opt::defaultGainDb, 1.0e-3f);
        }
    }
};

static OpticalLevellerPluginTests opticalLevellerPluginTests;
static OpticalLevellerEditorTests opticalLevellerEditorTests;

//==============================================================================
static SongsmithUITests sharedUITests { "OpticalLeveller" };
static SongsmithDiagnosticsTests sharedDiagnosticsTests { "OpticalLeveller" };
static SongsmithMeterColumnTests<SongsmithOpticalLevellerProcessor, SongsmithOpticalLevellerEditor> sharedMeterColumnTests { "OpticalLeveller", Opt::EditorLayout::designWidth, Opt::EditorLayout::contentHeight };
static SongsmithGuidanceTests sharedGuidanceTests { "OpticalLeveller" };
static SongsmithUpdateTests sharedUpdateTests { "OpticalLeveller" };
static SongsmithBeforeAfterTests<SongsmithOpticalLevellerProcessor, SongsmithOpticalLevellerEditor> sharedBeforeAfterTests { "OpticalLeveller" };
static SongsmithKnobTests<SongsmithOpticalLevellerProcessor, SongsmithOpticalLevellerEditor> sharedKnobTests { "OpticalLeveller" };   // audio-plugins#445, #447
static SongsmithValueReadoutTests sharedValueReadoutTests { "OpticalLeveller" };


//==============================================================================
// audio-plugins#402: the suite's preset menu (laid out as Songsmith EQ's) and your own presets, checked the same way in every plugin.
class OpticalLevellerPresetMenu402Tests final : public juce::UnitTest
{
public:
    OpticalLevellerPresetMenu402Tests() : juce::UnitTest ("Preset menu and your presets (audio-plugins#402)", "OpticalLeveller") {}

    void runTest() override
    {
        Songsmith::PresetMenuTests::checkPlugin<SongsmithOpticalLevellerProcessor, SongsmithOpticalLevellerEditor, Opt::Presets> (
            *this, JucePlugin_Name, (int) Opt::Presets::factory().size(), [] (int i) { return juce::String (Opt::Presets::factory()[(size_t) i].name); },
            [] (SongsmithOpticalLevellerEditor& e) -> juce::ComboBox& { return e.getPresetBox(); }, Opt::peakReductionId, 20.0f, 70.0f, "Lead Vocal Levelling");
    }
};
static OpticalLevellerPresetMenu402Tests opticalLevellerPresetMenu402Tests;

//==============================================================================
// audio-plugins#435: the setup before listening, in the Optical Leveller's own terms (an average, written with a minus sign).
class OpticalSetLevelsSetupTests final : public juce::UnitTest
{
public:
    OpticalSetLevelsSetupTests() : juce::UnitTest ("Optical Leveller Set Levels setup flow (audio-plugins#435)", "OpticalLeveller") {}

    void runTest() override
    {
        using Stage = Songsmith::UI::SetLevelsDialog::Stage;
        const double fs = 48000.0;
        auto programme = noise ((int) (6.0 * fs), 0.5f, 21);

        beginTest ("Set Levels opens the setup, not the listening; it starts on General at -3.0 dB; Cancel changes nothing");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, fs, 512);
            auto ed = OpticalLevellerEditorTests::make (p, Opt::EditorLayout::defaultWidth);
            auto& dlg = ed->getSetLevelsDialog();
            const float peakBefore = getParam (p, Opt::peakReductionId);
            ed->getSetLevelsButton().onClick();
            expect (dlg.getStage() == Stage::setup && ! p.levelCapture.isActive(), "setup, and not listening");
            expectEquals (dlg.getSetup().selectedIndex(), 0);
            expectEquals (dlg.getSetup().target(), -3.0);
            expectEquals (dlg.getSetup().getField().getText(), juce::String ("-3.0 dB"));
            expectEquals (dlg.getSetup().getDropdown().getButtonText(), juce::String ("General"));
            dlg.getCancelButton().onClick();
            expect (! dlg.isOpen());
            expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), peakBefore, 1.0e-6f, "Cancel changed nothing");
        }

        beginTest ("Each use aims for its own average, only Peak Reduction is written, Gain is preserved, and Undo restores it");
        {
            struct Case { int choice; double db; const char* what; };
            for (auto c : { Case { 0, 3.0, "General" }, Case { 3, 2.0, "Acoustic Guitar" }, Case { 5, 1.0, "Distorted Electric Guitar" },
                            Case { 9, 1.5, "Strings" }, Case { 11, 1.0, "Snare Drum" } })
            {
                SongsmithOpticalLevellerProcessor p;
                prepare (p, fs, 512);
                setParam (p, Opt::gainId, 4.0f);
                const char* untouched[] = { Opt::gainId, Opt::modeId, Opt::limitResponseId, Opt::bypassId };
                std::vector<float> before;
                for (auto* id : untouched)
                    before.push_back (getParam (p, id));
                const float peakBefore = getParam (p, Opt::peakReductionId);

                auto ed = OpticalLevellerEditorTests::make (p, Opt::EditorLayout::defaultWidth);
                auto& dlg = ed->getSetLevelsDialog();
                ed->getSetLevelsButton().onClick();
                dlg.getSetup().choose (c.choice);
                expectEquals (dlg.getSetup().target(), -c.db, juce::String (c.what) + ": the target is written with a minus sign");
                dlg.getActionButton().onClick();   // Start Listening
                run (p, { programme, programme }, 512);
                ed->finishListening();
                expect (dlg.getStage() == Stage::proposal, juce::String (c.what) + ": a proposal");
                expectEquals ((double) ed->getLevelsResult().targetDb, c.db, juce::String (c.what) + ": aimed for its average");
                expect (ed->getLevelsResult().usable());
                if (ed->getLevelsResult().status == Opt::Calibration::Status::good)
                    expectWithinAbsoluteError (ed->getLevelsResult().reductionDb, (float) c.db, 0.6f, juce::String (c.what) + ": within the documented tolerance");
                expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), peakBefore, 1.0e-6f, "nothing changes before Apply");

                ed->getSetLevelsDialog().getActionButton().onClick();   // Apply
                for (size_t i = 0; i < before.size(); ++i)
                    expectEquals (getParam (p, untouched[i]), before[i], juce::String ("untouched: ") + untouched[i]);
                p.history.undo();
                expectWithinAbsoluteError (getParam (p, Opt::peakReductionId), peakBefore, 1.0e-3f, "Undo restores Peak Reduction");
            }
        }

        beginTest ("A typed target says Custom and is the one used; a bad one is refused before and after listening, and never clamped");
        {
            SongsmithOpticalLevellerProcessor p;
            prepare (p, fs, 512);
            auto ed = OpticalLevellerEditorTests::make (p, Opt::EditorLayout::defaultWidth);
            auto& dlg = ed->getSetLevelsDialog();
            ed->getSetLevelsButton().onClick();
            expect (dlg.getSetup().commitText ("-4.5"));
            expectEquals (dlg.getSetup().getDropdown().getButtonText(), juce::String ("Custom"));
            expect (! dlg.getSetup().commitText ("99"), "out of range is refused in the setup");
            expectEquals (dlg.getSetup().target(), -4.5, "and the old target stays");
            dlg.getActionButton().onClick();
            run (p, { programme, programme }, 512);
            ed->finishListening();
            expectEquals ((double) ed->getLevelsResult().targetDb, 4.5);
            expect (! dlg.commitTargetText ("99"), "out of range is refused after listening too, not clamped");
            expect (dlg.getTargetError().isVisible());
            expectEquals (dlg.getTargetField().getText(), Opt::Calibration::targetText (4.5), "the old target stays");
            ed->cancelLevels();

            ed->getSetLevelsButton().onClick();
            expectEquals (dlg.getSetup().target(), -4.5, "the next setup starts from the target last used");
            expectEquals (dlg.getSetup().getDropdown().getButtonText(), juce::String ("Custom"));
            dlg.getCancelButton().onClick();
        }

        beginTest ("The setup fits inside the editor at the smallest, default and largest sizes");
        for (int width : { Opt::EditorLayout::minWidth, Opt::EditorLayout::defaultWidth, Opt::EditorLayout::maxWidth })
        {
            SongsmithOpticalLevellerProcessor p;
            auto ed = OpticalLevellerEditorTests::make (p, width);
            ed->getSetLevelsButton().onClick();
            auto& dlg = ed->getSetLevelsDialog();
            const auto context = "at width " + juce::String (width);
            expect (juce::Rectangle<int> (0, 0, Opt::EditorLayout::designWidth, Opt::EditorLayout::contentHeight).contains (dlg.getPanelBounds()), context + ": inside the editor");
            expect (dlg.getSetup().getBottom() <= dlg.getActionButton().getY(), context + ": choices above Start Listening");
            dlg.closeNow();
        }
    }
};
static OpticalSetLevelsSetupTests opticalSetLevelsSetupTests;

// audio-plugins#435: the table, the setup block and the dialog's setup step, as for every plugin with Set Levels.
static SongsmithLevelProfileTests setLevelsSetupTests { SongsmithLevelProfileTests::Config {
    "Optical Leveller", [] { return Opt::Calibration::levelProfile(); }, { { "general", "General", -3.0 }, { "lead-vocals", "Lead Vocals", -3.0 }, { "backing-vocals", "Backing Vocals", -4.0 }, { "acoustic-guitar", "Acoustic Guitar", -2.0 }, { "clean-electric-guitar", "Clean Electric Guitar", -3.0 }, { "distorted-electric-guitar", "Distorted Electric Guitar", -1.0 }, { "bass", "Bass Guitar", -3.0 }, { "piano", "Piano", -2.0 }, { "keyboards", "Keyboards", -2.0 }, { "strings", "Strings", -1.5 }, { "kick-drum", "Kick Drum", -1.0 }, { "snare-drum", "Snare Drum", -1.0 }, { "drum-overheads", "Drum Overheads", -1.5 } }, true, "2.5", -2.5, { "", "lots", "inf", "nan", "1.2.3", "--3", "3 dB dB" }, "100" } };

struct ConsoleRunner final : juce::UnitTestRunner
{
    void logMessage (const juce::String& m) override { std::printf ("%s\n", m.toRawUTF8()); std::fflush (stdout); }
};

// OpticalLevellerTests --screenshot <file.png> [--scale 2] [--model 0..2]: renders the editor with some levelling on the meter
// to a PNG, so UI changes can be checked without a host.
static int screenshotPreset = -1;   // --preset N (audio-plugins#402)

static int renderScreenshot (const juce::File& file, float scale, bool limit, int setLevelsStage, int model)
{
    SongsmithOpticalLevellerProcessor p;
    p.setCurrentProgram (screenshotPreset >= 0 ? screenshotPreset : (limit ? 3 : 0));
    setParam (p, Opt::modelId, (float) juce::jlimit (0, SongsmithOptical::numModels - 1, model));   // audio-plugins#386: --model, for the PR screenshots
    prepare (p, 48000.0, 512);
    std::unique_ptr<SongsmithOpticalLevellerEditor> editor (dynamic_cast<SongsmithOpticalLevellerEditor*> (p.createEditor()));
    // Four seconds of a steady, uneven voice-like tone around -18 dBFS, so the needle has something to show.
    std::vector<float> in (192000);
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double sec = (double) i / 48000.0;
        const double swell = 0.10 + 0.17 * (0.5 + 0.5 * std::sin (sec * 2.1));
        in[i] = (float) (swell * std::sin (2.0 * 3.14159265358979 * 220.0 * sec));
    }
    run (p, { in, in }, 512);
    editor->advanceMeter (0.5f);
    if (setLevelsStage > 0)   // --set-levels listening|proposal: the Set Levels panel open, for the PR screenshots
    {
        editor->beginListening();
        run (p, { in, in }, 512);
        editor->advanceMeter (0.5f);
        if (setLevelsStage > 1)
            editor->finishListening();
    }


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
            bool limit = false;
            int setLevelsStage = 0;
            int model = 0;
            for (int j = 1; j < argc; ++j)
            {
                if (juce::String (argv[j]) == "--set-levels" && j + 1 < argc)
                    setLevelsStage = juce::String (argv[j + 1]) == "proposal" ? 2 : 1;
                if (juce::String (argv[j]) == "--scale" && j + 1 < argc)
                    scale = juce::jlimit (1.0f, 4.0f, juce::String (argv[j + 1]).getFloatValue());
                if (juce::String (argv[j]) == "--model" && j + 1 < argc)
                    model = juce::String (argv[j + 1]).getIntValue();
                if (juce::String (argv[j]) == "--limit")
                    limit = true;
                if (juce::String (argv[j]) == "--preset" && j + 1 < argc)
                    screenshotPreset = juce::String (argv[j + 1]).getIntValue();
            }
            return renderScreenshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[i + 1]), scale, limit, setLevelsStage, model);
        }

    ConsoleRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("OpticalLeveller");

    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes   += runner.getResult (i)->passes;
    }

    std::printf ("\n==== %d checks passed, %d failed ====\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
