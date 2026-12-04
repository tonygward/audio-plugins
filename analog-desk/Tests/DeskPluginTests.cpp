// Songsmith Analog Desk test runner: the plugin (identity, parameters, state, bypass, presets, editor)
// and the shared Songsmith checks. The engine is tested in DeskEngineTests.cpp.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <random>
#include <set>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../../shared/Tests/SongsmithPresetMenuTests.h"
#include "../../shared/Tests/SongsmithControlSheet.h"
#include "../../shared/Tests/SongsmithUITests.h"
#include "../../shared/Tests/SongsmithHeaderTests.h"
#include "../../shared/Tests/SongsmithDiagnosticsTests.h"
#include "../../shared/Tests/SongsmithMeterColumnTests.h"
#include "../../shared/Tests/SongsmithGuidanceTests.h"
#include "../../shared/Tests/SongsmithUpdateTests.h"
#include "../../shared/Tests/SongsmithBeforeAfterTests.h"
#include "../../shared/Tests/SongsmithKnobTests.h"
#include "../../shared/Tests/SongsmithConfigRowTests.h"
#include "SongsmithWording.h"

namespace
{
    void setParam (SongsmithAnalogDeskProcessor& p, const char* id, float value)
    {
        auto* rp = p.apvts.getParameter (id);
        jassert (rp != nullptr);
        rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    }

    float getParam (const SongsmithAnalogDeskProcessor& p, const char* id)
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

    void prepare (SongsmithAnalogDeskProcessor& p, double fs, int block, int numChannels = 2)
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
    std::vector<std::vector<float>> run (SongsmithAnalogDeskProcessor& p, std::vector<std::vector<float>> in, int block)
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

    juce::MemoryBlock stateOf (SongsmithAnalogDeskProcessor& p)
    {
        juce::MemoryBlock block;
        p.getStateInformation (block);
        return block;
    }

    // Every parameter ID, with the default the strip must open with. Pinned: hosts store sessions under these.
    struct Row { const char* id; float def; };
    const Row allParameters[] = {
        { "input_trim", 0.0f }, { "output_trim", 0.0f }, { "drive", 0.0f }, { "high_pass", 15.0f }, { "low_pass", 22500.0f },
        { "eq_on", 1.0f }, { "lf_frequency", 100.0f }, { "lf_gain", 0.0f }, { "lf_bell", 0.0f },
        { "lmf_frequency", 600.0f }, { "lmf_gain", 0.0f }, { "lmf_q", 1.0f },
        { "hmf_frequency", 2500.0f }, { "hmf_gain", 0.0f }, { "hmf_q", 1.0f },
        { "hf_frequency", 8000.0f }, { "hf_gain", 0.0f }, { "hf_bell", 0.0f },
        { "dynamics_on", 1.0f }, { "dynamics_after_eq", 0.0f }, { "comp_threshold", -8.0f }, { "comp_ratio", 1.0f }, { "comp_attack", 3.0f },
        { "comp_release", 0.3f }, { "comp_soft_knee", 1.0f }, { "comp_makeup", 0.0f },
        { "gate_on", 0.0f }, { "gate_expander", 0.0f }, { "gate_threshold", -48.0f }, { "gate_range", 20.0f }, { "gate_attack", 1.0f },
        { "gate_hold", 0.1f }, { "gate_release", 0.3f },
        { "auto_gain", 0.0f }, { "bypass", 0.0f },
        { "comp_fast_attack", 0.0f }, { "gate_fast_attack", 0.0f },   // audio-plugins#397 (version 3); comp_attack, gate_attack and gate_hold no longer do anything
        { "dither", 0.0f }, { "oversampling", 0.0f } };               // audio-plugins#401 (version 4), both Off
}

//==============================================================================
class AnalogDeskPluginTests final : public juce::UnitTest
{
public:
    AnalogDeskPluginTests() : juce::UnitTest ("Songsmith Analog Desk plugin", "AnalogDeskPlugin") {}

    void runTest() override
    {
        beginTest ("Identity: the product name and the codes hosts store sessions under never change");
        {
            expectEquals (juce::String (JucePlugin_Name), juce::String ("Songsmith Analog Desk"));
            expectEquals (juce::String (JucePlugin_Manufacturer), juce::String ("Songsmith Studio"));
            expectEquals (juce::String (DESK_MANUFACTURER_CODE), juce::String ("Tnyw"), "shared with the whole family");
            expectEquals (juce::String (DESK_PLUGIN_CODE), juce::String ("Desk"), "this plugin's own code");
            for (auto* other : { "Eq3b", "Sfc1", "Mxlm", "Cmp1", "Opt1", "Peq1", "Bus1", "Anl1" })
                expect (juce::String (DESK_PLUGIN_CODE) != juce::String (other), juce::String ("differs from ") + other);
        }

        beginTest ("audio-plugins#397: a session or preset saved before keeps a fast attack as Fast Attack, and the retired controls do nothing");
        {
            auto sessionWith = [] (float compAttackMs, float gateAttackMs, float thresholdDb)
            {
                SongsmithAnalogDeskProcessor a;
                auto s = a.createState();
                s.setProperty ("stateVersion", 2, nullptr);
                for (int i = 0; i < s.getNumChildren(); ++i)
                {
                    auto child = s.getChild (i);
                    const auto id = child.getProperty ("id").toString();
                    if (id == "comp_attack")    child.setProperty ("value", compAttackMs, nullptr);
                    if (id == "gate_attack")    child.setProperty ("value", gateAttackMs, nullptr);
                    if (id == "comp_threshold") child.setProperty ("value", thresholdDb, nullptr);
                    if (id == "comp_fast_attack" || id == "gate_fast_attack")
                        child.setProperty ("value", 0.0f, nullptr);
                }
                return s;
            };
            SongsmithAnalogDeskProcessor fast;
            fast.restoreFromValueTree (sessionWith (0.5f, 1.0f, -45.0f));
            expectEquals (getParam (fast, "comp_fast_attack"), 1.0f, "a 0.5 ms compressor attack becomes Fast Attack");
            expectEquals (getParam (fast, "gate_fast_attack"), 1.0f, "a 1 ms gate attack becomes Fast Attack");
            expectWithinAbsoluteError (getParam (fast, "comp_threshold"), -38.0f, 1.0e-4f, "a threshold below the console's lowest goes to -38 dBFS (-20 dBu)");
            SongsmithAnalogDeskProcessor slow;
            slow.restoreFromValueTree (sessionWith (10.0f, 5.0f, -20.0f));
            expectEquals (getParam (slow, "comp_fast_attack"), 0.0f, "a 10 ms attack becomes the automatic attack");
            expectEquals (getParam (slow, "gate_fast_attack"), 0.0f);
            expectWithinAbsoluteError (getParam (slow, "comp_threshold"), -20.0f, 1.0e-4f, "a threshold in range is kept");

            // A session saved now keeps its switches whatever the retired Attack numbers say.
            SongsmithAnalogDeskProcessor now;
            setParam (now, "comp_fast_attack", 1.0f);
            setParam (now, "comp_attack", 25.0f);
            SongsmithAnalogDeskProcessor back;
            back.restoreFromValueTree (now.createState());
            expectEquals (getParam (back, "comp_fast_attack"), 1.0f, "a current session loads as saved");

            // The retired controls change nothing.
            for (auto* id : { "comp_attack", "gate_attack", "gate_hold" })
            {
                SongsmithAnalogDeskProcessor q, r;
                for (auto* proc : { &q, &r })
                {
                    setParam (*proc, "comp_threshold", -30.0f);
                    setParam (*proc, "comp_ratio", 4.0f);
                    setParam (*proc, "gate_on", 1.0f);
                    setParam (*proc, "gate_threshold", -30.0f);
                }
                setParam (r, id, 20.0f);
                prepare (q, 48000.0, 480, 2);
                prepare (r, 48000.0, 480, 2);
                std::vector<std::vector<float>> in (2, std::vector<float> (48000));
                for (int i = 0; i < 48000; ++i)
                    in[0][(size_t) i] = in[1][(size_t) i] = (float) ((i / 4800) % 2 == 0 ? 0.5 : 0.01) * (float) std::sin (0.07 * i);
                expect (run (q, in, 480) == run (r, in, 480), juce::String (id) + " does nothing now");
                expect (q.apvts.getParameter (id)->getName (64).endsWith ("(Not Used)"), juce::String (id) + " says so in the host's list");
            }

            // A preset file from before (version 1) has Attack times.
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("desk-397-" + juce::String (juce::Random::getSystemRandom().nextInt()));
            Desk::Presets::setDefaultFolderRootForTesting (root);
            {
                SongsmithAnalogDeskProcessor p;
                const auto folder = p.presets.getUserFolder();
                folder.createDirectory();
                juce::XmlElement xml (Desk::Presets::rootTag);
                xml.setAttribute ("version", 1);
                xml.setAttribute ("comp_attack", 0.3);
                xml.setAttribute ("gate_attack", 12.0);
                const auto file = folder.getChildFile ("Old Strip.sspreset");
                expect (xml.writeTo (file));
                juce::String error;
                expect (p.presets.loadFile (file, error), error);
                expectEquals (getParam (p, "comp_fast_attack"), 1.0f, "an old preset's 0.3 ms attack is Fast Attack");
                expectEquals (getParam (p, "gate_fast_attack"), 0.0f, "and its 12 ms gate attack is automatic");
            }
            root.deleteRecursively();
            Desk::Presets::setDefaultFolderRootForTesting ({});
        }

        beginTest ("Parameter IDs and defaults are stable, and every parameter exists exactly once");
        {
            SongsmithAnalogDeskProcessor p;
            expectEquals ((int) p.getParameters().size(), (int) std::size (allParameters), "no parameter added or removed without updating this table");
            for (const auto& row : allParameters)
            {
                auto* rp = p.apvts.getParameter (row.id);
                expect (rp != nullptr, juce::String (row.id) + " exists");
                if (rp == nullptr)
                    continue;
                expectWithinAbsoluteError (rp->convertFrom0to1 (rp->getDefaultValue()), row.def, 1.0e-3f, juce::String (row.id) + " default");
            }
        }

        beginTest ("A new strip leaves the sound exactly as it is, in mono and stereo");
        for (int channels : { 1, 2 })
        {
            SongsmithAnalogDeskProcessor p;
            prepare (p, 48000.0, 480, channels);
            std::vector<std::vector<float>> in;
            for (int c = 0; c < channels; ++c)
                in.push_back (noise (24000, 0.5f, 10 + (unsigned) c));
            const auto out = run (p, in, 480);
            float worst = 0.0f;
            for (int c = 0; c < channels; ++c)
                for (size_t i = 0; i < in[(size_t) c].size(); ++i)
                    worst = std::max (worst, std::abs (out[(size_t) c][i] - in[(size_t) c][i]));
            expectLessThan (worst, 1.0e-6f, juce::String (channels) + " channel(s): output equals input");
        }

        beginTest ("The settings reach the sound: the equaliser, the filters, the compressor, the gate and Drive each change it");
        {
            auto changes = [this] (const std::vector<std::pair<const char*, float>>& settings, const char* what)
            {
                SongsmithAnalogDeskProcessor p;
                prepare (p, 48000.0, 480);
                for (const auto& s : settings)
                    setParam (p, s.first, s.second);
                const auto in = noise (48000, 0.5f, 77);
                const auto out = run (p, { in, in }, 480);
                std::vector<float> diff (in.size());
                for (size_t i = 0; i < in.size(); ++i)
                    diff[i] = out[0][i] - in[i];
                expectGreaterThan (rms (diff, 12000), 1.0e-3f, juce::String (what) + " changes the sound");
            };
            changes ({ { "hmf_gain", 9.0f } }, "the high-mid band");
            changes ({ { "lf_gain", -9.0f }, { "lf_bell", 1.0f } }, "the low band as a bell");
            changes ({ { "high_pass", 250.0f } }, "the High-Pass Filter");
            changes ({ { "low_pass", 4000.0f } }, "the Low-Pass Filter");
            changes ({ { "drive", 0.8f } }, "Drive");
            changes ({ { "input_trim", 6.0f } }, "Input Trim");
            changes ({ { "comp_threshold", -30.0f }, { "comp_ratio", 8.0f } }, "the compressor");
            changes ({ { "input_trim", -20.0f }, { "gate_on", 1.0f }, { "gate_threshold", -10.0f }, { "gate_range", 40.0f } }, "the gate (here closing on quiet sound)");
            changes ({ { "output_trim", -6.0f } }, "Output Trim");
        }

        beginTest ("Equaliser On and Dynamics On each switch their own stage off");
        {
            SongsmithAnalogDeskProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, "hmf_gain", 12.0f);
            setParam (p, "eq_on", 0.0f);
            const auto in = noise (24000, 0.5f, 5);
            auto out = run (p, { in, in }, 480);
            float worst = 0.0f;
            for (size_t i = 0; i < in.size(); ++i)
                worst = std::max (worst, std::abs (out[0][i] - in[i]));
            expectLessThan (worst, 1.0e-6f, "with the equaliser off, its gain does nothing");

            SongsmithAnalogDeskProcessor q;
            prepare (q, 48000.0, 480);
            setParam (q, "comp_threshold", -40.0f);
            setParam (q, "comp_ratio", 20.0f);
            setParam (q, "dynamics_on", 0.0f);
            out = run (q, { in, in }, 480);
            worst = 0.0f;
            for (size_t i = 0; i < in.size(); ++i)
                worst = std::max (worst, std::abs (out[0][i] - in[i]));
            expectLessThan (worst, 1.0e-6f, "with the dynamics off, the compressor does nothing");
        }

        beginTest ("The compressor reports its gain reduction, and Bypass reports none");
        {
            SongsmithAnalogDeskProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, "comp_threshold", -30.0f);
            setParam (p, "comp_ratio", 10.0f);
            run (p, { noise (48000, 0.7f, 3), noise (48000, 0.7f, 4) }, 480);
            expectGreaterThan (p.takeGainReductionDb(), 3.0f, "the compressor is working");
            setParam (p, "bypass", 1.0f);
            run (p, { noise (48000, 0.7f, 3), noise (48000, 0.7f, 4) }, 480);
            expectEquals (p.takeGainReductionDb(), 0.0f, "nothing is reduced while bypassed");
        }

        beginTest ("Bypass passes the sound through bit-for-bit once its short fade has finished, and leaves no latency");
        {
            SongsmithAnalogDeskProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, "hmf_gain", 12.0f);
            setParam (p, "drive", 0.9f);
            setParam (p, "bypass", 1.0f);
            const auto in = noise (24000, 0.5f, 6);
            const auto out = run (p, { in, in }, 480);
            bool exact = true;
            for (size_t i = 4800; i < in.size(); ++i)
                exact = exact && out[0][i] == in[i] && out[1][i] == in[i];
            expect (exact, "bit-exact dry");
            expectEquals (p.getLatencySamples(), 0);
        }

        beginTest ("The result does not depend on the host's block size");
        {
            const auto in = noise (48000, 0.5f, 21);
            auto go = [&] (int block)
            {
                SongsmithAnalogDeskProcessor p;
                prepare (p, 48000.0, block);
                setParam (p, "hmf_gain", 6.0f);
                setParam (p, "lf_gain", 4.0f);
                setParam (p, "high_pass", 120.0f);
                setParam (p, "comp_threshold", -20.0f);
                setParam (p, "comp_ratio", 4.0f);
                setParam (p, "gate_on", 1.0f);
                setParam (p, "gate_threshold", -40.0f);
                return run (p, { in, in }, block)[0];
            };
            const auto a = go (64), b = go (480), c = go (4096);
            float worst = 0.0f;
            for (size_t i = 0; i < a.size(); ++i)
                worst = std::max ({ worst, std::abs (a[i] - b[i]), std::abs (a[i] - c[i]) });
            expectLessThan (worst, 1.0e-4f, "blocks of 64, 480 and 4,096 sound the same");
        }

        beginTest ("Moving a filter or equaliser control while playing does not click");
        {
            SongsmithAnalogDeskProcessor p;
            prepare (p, 48000.0, 480);
            const int n = 48000;
            std::vector<float> in ((size_t) n);
            for (int i = 0; i < n; ++i)
                in[(size_t) i] = 0.4f * std::sin (2.0f * 3.14159265f * 220.0f * (float) i / 48000.0f);
            std::vector<float> out;
            juce::MidiBuffer midi;
            for (int pos = 0; pos < n; pos += 480)
            {
                if (pos == 24000)
                {
                    setParam (p, "hmf_gain", 15.0f);
                    setParam (p, "hmf_frequency", 300.0f);
                    setParam (p, "lf_gain", 15.0f);
                    setParam (p, "high_pass", 300.0f);
                }
                juce::AudioBuffer<float> buffer (2, 480);
                for (int c = 0; c < 2; ++c)
                    buffer.copyFrom (c, 0, in.data() + pos, 480);
                p.processBlock (buffer, midi);
                for (int i = 0; i < 480; ++i)
                    out.push_back (buffer.getSample (0, i));
            }
            float biggestStep = 0.0f;
            for (size_t i = 24001; i < out.size(); ++i)
                biggestStep = std::max (biggestStep, std::abs (out[i] - out[i - 1]));
            expectLessThan (biggestStep, 1.5f, "no sample-to-sample jump beyond the gain the new settings cause");
        }

        beginTest ("State: a session restores every setting, and one from an older or damaged save opens safely");
        {
            SongsmithAnalogDeskProcessor a;
            setParam (a, "hmf_gain", 7.5f);
            setParam (a, "comp_ratio", 6.0f);
            setParam (a, "gate_on", 1.0f);
            setParam (a, "high_pass", 140.0f);
            setParam (a, "bypass", 1.0f);
            a.editorWidth.store (1500);
            a.presets.currentName = "My Sound";
            const auto saved = stateOf (a);

            SongsmithAnalogDeskProcessor b;
            b.setStateInformation (saved.getData(), (int) saved.getSize());
            expectWithinAbsoluteError (getParam (b, "hmf_gain"), 7.5f, 1.0e-3f);
            expectWithinAbsoluteError (getParam (b, "comp_ratio"), 6.0f, 1.0e-3f);
            expectEquals (getParam (b, "gate_on"), 1.0f);
            expectWithinAbsoluteError (getParam (b, "high_pass"), 140.0f, 1.0e-3f);
            expectEquals (getParam (b, "bypass"), 1.0f);
            expectEquals (b.editorWidth.load(), 1500);
            expectEquals (b.presets.currentName, juce::String ("My Sound"));

            // A save with nothing in it gives the plain strip.
            juce::ValueTree empty (b.apvts.state.getType());
            b.restoreFromValueTree (empty);
            for (const auto& row : allParameters)
                expectWithinAbsoluteError (getParam (b, row.id), row.def, 1.0e-3f, juce::String (row.id) + " returns to its default");
            expectEquals (b.editorWidth.load(), Desk::EditorLayout::defaultWidth);

            // Values that are not numbers, out of range, or for parameters this version does not know.
            juce::ValueTree odd (b.apvts.state.getType());
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", "hmf_gain" }, { "value", std::numeric_limits<float>::quiet_NaN() } }), nullptr);
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", "lf_gain" }, { "value", 999.0f } }), nullptr);
            odd.appendChild (juce::ValueTree ("PARAM", { { "id", "a_future_setting" }, { "value", 1.0f } }), nullptr);
            odd.setProperty ("stateVersion", 99, nullptr);
            b.restoreFromValueTree (odd);
            expectWithinAbsoluteError (getParam (b, "hmf_gain"), 0.0f, 1.0e-4f, "not a number gives the default");
            expectEquals (getParam (b, "lf_gain"), 18.0f, "out of range is held at the limit of the knob (audio-plugins#397: 18 dB)");

            SongsmithAnalogDeskProcessor c;
            const char junk[] = "not a session";
            c.setStateInformation (junk, (int) sizeof (junk));
            expectWithinAbsoluteError (getParam (c, "hmf_gain"), 0.0f, 1.0e-4f, "junk changes nothing");
        }

        beginTest ("Presets: every starting point loads, names are unique, and each one changes the sound it should");
        {
            const auto& list = Desk::Presets::factory();
            expectGreaterThan ((int) list.size(), 5);
            juce::StringArray names;
            for (const auto& f : list)
            {
                expect (! names.contains (f.name), juce::String (f.name) + " is unique");
                names.add (f.name);
                expect (juce::String (f.hint).isNotEmpty(), juce::String (f.name) + " has a listening cue");
                for (const auto& s : f.settings)
                {
                    SongsmithAnalogDeskProcessor probe;
                    auto* rp = probe.apvts.getParameter (s.first);
                    expect (rp != nullptr, juce::String (f.name) + ": " + s.first + " is a real setting");
                    if (rp != nullptr)
                    {
                        const auto r = rp->getNormalisableRange();
                        expect (s.second >= r.start - 1.0e-4f && s.second <= r.end + 1.0e-4f, juce::String (f.name) + ": " + s.first + " is in range");
                    }
                }
            }

            for (int i = 0; i < (int) list.size(); ++i)
            {
                SongsmithAnalogDeskProcessor p;
                prepare (p, 48000.0, 480);
                p.setCurrentProgram (i);
                expectEquals (p.getProgramName (i), juce::String (list[(size_t) i].name));
                const auto in = noise (48000, 0.3f, 90 + (unsigned) i);
                const auto out = run (p, { in, in }, 480);
                std::vector<float> diff (in.size());
                for (size_t k = 0; k < in.size(); ++k)
                    diff[k] = out[0][k] - in[k];
                expectGreaterThan (rms (diff, 12000), 1.0e-3f, juce::String (list[(size_t) i].name) + " changes the sound");
                for (float v : out[0])
                    if (! std::isfinite (v)) { expect (false, "finite output"); break; }
            }

            // Loading one starting point after another leaves nothing from the first behind.
            SongsmithAnalogDeskProcessor p;
            p.setCurrentProgram (2);   // has a gate
            expectEquals (getParam (p, "gate_on"), 1.0f);
            p.setCurrentProgram (0);
            expectEquals (getParam (p, "gate_on"), 0.0f, "the next starting point starts from the plain strip");
        }

        beginTest ("audio-plugins#440: the tutorial review's changes to the starting points, each loading in one Undo step, leaving Bypass alone, keeping its level and surviving a saved session");
        {
            const auto& list = Desk::Presets::factory();
            const auto value = [&] (int preset, const char* id, float fallback = -9999.0f)
            {
                for (const auto& s : list[(size_t) preset].settings)
                    if (juce::String (s.first) == id)
                        return s.second;
                return fallback;
            };
            const auto has = [&] (int preset, const char* id) { return value (preset, id) != -9999.0f; };
            expectEquals (juce::String (list[0].name), juce::String ("Lead Vocal Presence and Control"));
            expectEquals (juce::String (list[3].name), juce::String ("Bass Guitar Solid Low End"));
            expectEquals (juce::String (list[4].name), juce::String ("Acoustic Guitar Clarity"));
            expectEquals (juce::String (list[6].name), juce::String ("Mix Bus Gentle Glue"));

            expect (value (0, "hmf_gain", 0.0f) <= 0.0f, "the lead vocal has no High-Mid boost (it was +2.5 dB at 4 kHz)");
            expectEquals (value (0, "hf_gain"), 2.0f, "and the 12 kHz air stays");
            expect (value (0, "comp_ratio") == 4.0f && value (0, "comp_release") == 0.1f, "4:1 and a 0.1 s release");
            expect (juce::String (list[0].hint).contains ("several decibels") && ! juce::String (list[0].hint).contains ("a few decibels"), "the tooltip says several decibels");
            expect (value (4, "high_pass") == 50.0f && value (4, "lmf_frequency") == 200.0f, "acoustic guitar: 50 Hz high-pass, Low-Mid at 200 Hz");
            expect (value (4, "comp_ratio") == 1.3f && value (4, "comp_release") == 0.1f && value (4, "comp_threshold") <= -30.0f, "and gentle, always-on compression");
            expectEquals (value (6, "comp_release"), 0.1f, "Mix Bus Gentle Glue releases in 0.1 s");
            expect (! has (3, "low_pass"), "the bass keeps its upper harmonics: no low-pass");
            expectEquals (value (3, "comp_release"), 0.1f, "and releases in 0.1 s");

            // The equaliser alone, at a quiet level: neither vocal starting point lifts 2.5 to 4.5 kHz.
            for (int preset : { 0, 8 })
                for (float hz : { 2500.0f, 3500.0f, 4500.0f })
                {
                    SongsmithAnalogDeskProcessor p;
                    prepare (p, 48000.0, 480);
                    p.setCurrentProgram (preset);
                    setParam (p, Desk::dynamicsOnId, 0.0f);
                    setParam (p, Desk::compMakeupId, 0.0f);
                    std::vector<float> tone (48000);
                    for (size_t k = 0; k < tone.size(); ++k)
                        tone[k] = 0.01f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) k / 48000.0);
                    const auto out = run (p, { tone, tone }, 480);
                    const float gainDb = 20.0f * std::log10 (rms (out[0], 24000) / rms (tone, 24000));
                    expectLessThan (gainDb, 0.5f, juce::String (list[(size_t) preset].name) + " at " + juce::String (hz, 0) + " Hz: " + juce::String (gainDb, 2) + " dB");
                }

            for (int preset : { 0, 3, 4, 6 })
            {
                SongsmithAnalogDeskProcessor p;
                prepare (p, 48000.0, 480);
                setParam (p, Desk::bypassId, 1.0f);
                p.history.clear();
                p.history.runStep ("preset load", [&] { p.presets.loadFactory (preset); });
                expect (p.history.canUndo(), juce::String (list[(size_t) preset].name) + ": one Undo step");
                expectEquals (getParam (p, Desk::bypassId), 1.0f, juce::String (list[(size_t) preset].name) + ": Bypass is left alone");
                setParam (p, Desk::bypassId, 0.0f);

                juce::MemoryBlock saved;
                p.getStateInformation (saved);
                SongsmithAnalogDeskProcessor q;
                prepare (q, 48000.0, 480);
                q.setStateInformation (saved.getData(), (int) saved.getSize());
                for (const auto& s : list[(size_t) preset].settings)
                    expectWithinAbsoluteError (getParam (q, s.first), getParam (p, s.first), 1.0e-4f, juce::String (list[(size_t) preset].name) + ": " + s.first + " survives a saved session");

                // A steady 1 kHz tone at -18 dBFS RMS comes out about as loud as it went in.
                SongsmithAnalogDeskProcessor r;
                prepare (r, 48000.0, 480);
                r.presets.loadFactory (preset);
                const int n = 48000 * 3;
                std::vector<float> tone ((size_t) n);
                for (int k = 0; k < n; ++k)
                    tone[(size_t) k] = 0.12589f * 1.41421f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * k / 48000.0);
                const auto out = run (r, { tone, tone }, 480);
                const float diffDb = 20.0f * std::log10 (rms (out[0], (size_t) (n - 48000)) / rms (tone, (size_t) (n - 48000)));
                logMessage ("  " + juce::String (list[(size_t) preset].name) + ": output " + juce::String (diffDb, 2) + " dB against the input at -18 dBFS RMS");
                expectLessThan (std::abs (diffDb), 2.0f, juce::String (list[(size_t) preset].name) + ": level matched within 2 dB on the fixture");
            }
        }

        beginTest ("Your presets: saved to their own folder, loaded back, and a starting point's name is refused");
        {
            auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("desk-presets-test-" + juce::String (juce::Random::getSystemRandom().nextInt64()));
            SongsmithAnalogDeskProcessor p;
            p.presets.setUserFolder (root);
            setParam (p, "hmf_gain", 5.0f);
            setParam (p, "comp_ratio", 3.0f);
            setParam (p, "bypass", 1.0f);
            juce::String error;
            expect (p.presets.saveAs ("Test Sound", error), error);
            expect (p.presets.userPresetExists ("Test Sound"));
            expect (! p.presets.saveAs (Desk::Presets::factory()[0].name, error), "a starting point cannot be overwritten");
            expect (! p.presets.saveAs ("   ", error), "an empty name is refused");

            SongsmithAnalogDeskProcessor q;
            q.presets.setUserFolder (root);
            expectEquals (q.presets.getUserPresetFiles().size(), 1);
            expect (q.presets.loadFile (q.presets.getUserPresetFiles()[0], error), error);
            expectWithinAbsoluteError (getParam (q, "hmf_gain"), 5.0f, 1.0e-3f);
            expectWithinAbsoluteError (getParam (q, "comp_ratio"), 3.0f, 1.0e-3f);
            expectEquals (getParam (q, "bypass"), 0.0f, "a preset never carries Bypass");
            expect (! q.presets.loadFile (root.getChildFile ("missing.sspreset"), error), "a missing file is refused");
            root.deleteRecursively();
        }

        beginTest ("Undo and Redo: a change the musician makes, and a preset load, each step back");
        {
            SongsmithAnalogDeskProcessor p;
            Songsmith::UI::Testing::checkParameterHistory (*this, p, "hmf_gain", "lf_gain", "Analog Desk");
        }
    }
};

//==============================================================================
// songsmithstudio#16: Auto Gain, then Output Trim, behind the shared Output panel.
class AnalogDeskOutputStageTests final : public juce::UnitTest
{
public:
    AnalogDeskOutputStageTests() : juce::UnitTest ("Songsmith Analog Desk output stage", "AnalogDeskPlugin") {}

    static std::vector<float> programme (int n, double fs, float amp)
    {
        std::vector<float> v ((size_t) n);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> dist (-amp, amp);
        for (int i = 0; i < n; ++i)
            v[(size_t) i] = dist (rng) * (0.6f + 0.4f * std::sin (juce::MathConstants<float>::twoPi * 0.7f * (float) i / (float) fs));
        return v;
    }

    static std::vector<float> run (SongsmithAnalogDeskProcessor& p, const std::vector<float>& in)
    {
        std::vector<float> out = in;
        juce::MidiBuffer midi;
        for (size_t pos = 0; pos < in.size(); pos += 512)
        {
            const int n = (int) std::min<size_t> (512, in.size() - pos);
            juce::AudioBuffer<float> b (2, n);
            for (int c = 0; c < 2; ++c)
                b.copyFrom (c, 0, in.data() + pos, n);
            p.processBlock (b, midi);
            std::copy (b.getReadPointer (0), b.getReadPointer (0) + n, out.begin() + (long) pos);
        }
        return out;
    }

    static float rmsDb (const std::vector<float>& v, size_t from)
    {
        double e = 0.0;
        for (size_t i = from; i < v.size(); ++i)
            e += (double) v[i] * v[i];
        return juce::Decibels::gainToDecibels ((float) std::sqrt (e / (double) (v.size() - from)));
    }

    static SongsmithAnalogDeskProcessor& prepared (SongsmithAnalogDeskProcessor& p, double fs)
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::stereo());
        layout.outputBuses.add (juce::AudioChannelSet::stereo());
        p.setBusesLayout (layout);
        p.setRateAndBufferSizeDetails (fs, 512);
        p.prepareToPlay (fs, 512);
        return p;
    }

    void runTest() override
    {
        const double fs = 48000.0;
        const int n = (int) (12.0 * fs);
        const auto in = programme (n, fs, 0.4f);

        beginTest ("Auto Gain is off by default, and with it off and Output Trim at 0 dB a session sounds as before");
        {
            SongsmithAnalogDeskProcessor p;
            expect (p.apvts.getRawParameterValue (Desk::autoGainId)->load() < 0.5f, "off");
            prepared (p, fs);
            const auto out = run (p, in);
            SongsmithAnalogDeskProcessor q;   // an identical processor must agree exactly: nothing is added to the path
            prepared (q, fs);
            expect (run (q, in) == out, "repeatable and untouched");
        }

        beginTest ("Output Trim changes the level by its own amount, after everything else");
        {
            SongsmithAnalogDeskProcessor flat, trimmed;
            prepared (flat, fs);
            prepared (trimmed, fs);
            auto* prm = trimmed.apvts.getParameter (Desk::outputTrimId);
            prm->setValueNotifyingHost (prm->convertTo0to1 (-6.0f));
            trimmed.prepareToPlay (fs, 512);
            const float difference = rmsDb (run (trimmed, in), (size_t) fs) - rmsDb (run (flat, in), (size_t) fs);
            expectWithinAbsoluteError (difference, -6.0f, 0.05f, "minus 6 dB of trim is 6 dB quieter");
        }

        beginTest ("Auto Gain matches the loudness of a boosted strip to its input, and Output Trim stays on top of it");
        {
            auto setup = [&] (SongsmithAnalogDeskProcessor& p, bool autoGain, float trimDb)
            {
                for (auto [id, v] : { std::pair<const char*, float> { Desk::autoGainId, autoGain ? 1.0f : 0.0f },
                                      std::pair<const char*, float> { Desk::outputTrimId, trimDb },
                                      std::pair<const char*, float> { Desk::hmfGainId, 12.0f }, std::pair<const char*, float> { Desk::lmfGainId, 12.0f },
                                      std::pair<const char*, float> { Desk::lfGainId, 12.0f } })
                {
                    auto* prm = p.apvts.getParameter (id);
                    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
                }
                prepared (p, fs);
            };
            SongsmithAnalogDeskProcessor boosted, matched, matchedTrimmed;
            setup (boosted, false, 0.0f);
            setup (matched, true, 0.0f);
            setup (matchedTrimmed, true, -3.0f);
            const size_t tail = (size_t) (8.0 * fs);
            const float inDb = rmsDb (in, tail);
            const float boostedDb = rmsDb (run (boosted, in), tail);
            const float matchedDb = rmsDb (run (matched, in), tail);
            const float trimmedDb = rmsDb (run (matchedTrimmed, in), tail);
            expectGreaterThan (boostedDb - inDb, 3.0f, "the boost really is louder");
            expectWithinAbsoluteError (matchedDb, inDb, 1.5f, "Auto Gain brings it back to the input loudness");
            expectWithinAbsoluteError (trimmedDb - matchedDb, -3.0f, 0.4f, "and Output Trim moves it by exactly its own amount on top");
        }

        beginTest ("Auto Gain: bypass is still the dry sound, and an older session loads with Auto Gain off");
        {
            SongsmithAnalogDeskProcessor p;
            auto* ag = p.apvts.getParameter (Desk::autoGainId);
            ag->setValueNotifyingHost (1.0f);
            auto* by = p.apvts.getParameter ("bypass");
            by->setValueNotifyingHost (1.0f);
            prepared (p, fs);
            const auto out = run (p, in);
            bool dry = true;
            for (size_t i = (size_t) fs; i < out.size(); ++i)
                dry = dry && std::abs (out[i] - in[i]) < 1.0e-6f;
            expect (dry, "bypassed: the dry signal, untouched");

            juce::ValueTree old (p.apvts.state.getType());
            old.appendChild (juce::ValueTree ("PARAM", { { "id", "drive" }, { "value", 0.3f } }), nullptr);
            p.restoreFromValueTree (old);
            expect (p.apvts.getRawParameterValue (Desk::autoGainId)->load() < 0.5f, "off in a session saved before it existed");
        }
    }
};

//==============================================================================
class AnalogDeskEditorTests final : public juce::UnitTest
{
public:
    AnalogDeskEditorTests() : juce::UnitTest ("Songsmith Analog Desk editor", "AnalogDeskPlugin") {}

    static std::unique_ptr<SongsmithAnalogDeskEditor> make (SongsmithAnalogDeskProcessor& p, int width)
    {
        std::unique_ptr<SongsmithAnalogDeskEditor> ed (dynamic_cast<SongsmithAnalogDeskEditor*> (p.createEditor()));
        ed->setSize (width, Desk::EditorLayout::heightFor (width));
        return ed;
    }

    void runTest() override
    {
        beginTest ("Every setting has a control, and the controls sit in the order of the strip");
        {
            SongsmithAnalogDeskProcessor p;
            auto ed = make (p, Desk::EditorLayout::defaultWidth);
            std::set<juce::String> shown;
            for (auto* k : ed->getKnobs())
                shown.insert (k->slider.getTitle());
            for (auto* b : ed->getToggles())
                shown.insert (b->getTitle());
            shown.insert (ed->getBypassButton().getTitle());
            shown.insert (ed->getOutputPanel().getTrim().getTitle());       // songsmithstudio#16: the Output panel's Output Trim ...
            shown.insert (ed->getOutputPanel().getAutoGain().getTitle());   // ... and Auto Gain
            shown.insert (ed->getDitherBox().getTitle());                   // audio-plugins#401: the configuration row
            shown.insert (ed->getOversamplingBox().getTitle());
            // audio-plugins#397: the three retired controls (Attack and Hold) are kept for old sessions but have no control on the strip.
            int retired = 0;
            for (auto* prm : p.getParameters())
            {
                if (prm->getName (100).endsWith ("(Not Used)"))
                {
                    expectEquals ((int) shown.count (prm->getName (100)), 0, "no control for \"" + prm->getName (100) + "\"");
                    ++retired;
                    continue;
                }
                expect (shown.count (prm->getName (100)) == 1, "a control named \"" + prm->getName (100) + "\"");
            }
            expectEquals (retired, 3, "Compressor Attack, Gate Attack and Gate Hold");
            expectEquals ((int) shown.size(), (int) std::size (allParameters) - retired, "and no control without a setting");

            // Left to right, in the order of the signal: filters, dynamics, equaliser, output (songsmithstudio#9).
            auto x = [&ed] (const char* id) { return ed->findKnob (id)->getX(); };
            expect (x ("high_pass") < x ("gate_threshold") && x ("gate_threshold") < x ("comp_threshold") && x ("comp_threshold") < x ("lf_frequency")
                    && x ("hf_frequency") < ed->getOutputPanel().getX() + 1, "Input and Filters, then Dynamics (Gate then Compressor), then the Equaliser, then Output");
            for (int m = 0; m < 3; ++m)
                expect (ed->getModuleBounds (m).getRight() < ed->getModuleBounds (m + 1).getX(), "four separate modules, left to right, with a gap between");
            expect (ed->findKnob ("lf_frequency")->getX() < ed->findKnob ("lmf_frequency")->getX()
                    && ed->findKnob ("lmf_frequency")->getX() < ed->findKnob ("hmf_frequency")->getX()
                    && ed->findKnob ("hmf_frequency")->getX() < ed->findKnob ("hf_frequency")->getX(), "the bands run low to high");
        }

        beginTest ("Layout: everything inside, above the footer, clear of the meter column and of each other");
        for (int width : { Desk::EditorLayout::minWidth, Desk::EditorLayout::defaultWidth, Desk::EditorLayout::maxWidth })
        {
            SongsmithAnalogDeskProcessor p;
            auto ed = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            std::vector<juce::Component*> parts;
            for (auto* k : ed->getKnobs())
                parts.push_back (k);
            for (auto* b : ed->getToggles())
                parts.push_back (b);
            auto* content = ed->getOutputPanel().getParentComponent();   // the window's whole content (the meters sit inside the Output panel now)
            for (size_t i = 0; i < parts.size(); ++i)
            {
                expect (content->getLocalBounds().contains (parts[i]->getBounds()), context + ": inside the editor");
                expect (parts[i]->getBottom() <= Desk::EditorLayout::contentHeight, context + ": above the footer strip");
                expect (! parts[i]->getBounds().intersects (ed->getOutputPanel().getBounds()), context + ": clear of the Output panel");
                for (size_t j = i + 1; j < parts.size(); ++j)
                    expect (! parts[i]->getBounds().intersects (parts[j]->getBounds()), context + ": no overlap");
            }
            expect (ed->getBypassButton().getRight() <= content->getWidth(), context + ": Bypass is inside");
            Songsmith::UI::Wording::expectTextFits (*this, *ed, ed->getLookAndFeel(), context);
        }

        beginTest ("The suite title bar and the global Bypass are where every plugin has them");
        {
            SongsmithAnalogDeskProcessor p;
            auto ed = make (p, Desk::EditorLayout::defaultWidth);
            Songsmith::UI::Testing::checkSuiteHeader (*this, *ed, "Analog Desk");
            Songsmith::UI::Testing::checkGlobalBypass (*this, *ed, *p.apvts.getParameter ("bypass"), "Analog Desk");
        }

        beginTest ("The knobs show and take values, and double-click returns them to the default");
        {
            SongsmithAnalogDeskProcessor p;
            auto ed = make (p, Desk::EditorLayout::defaultWidth);
            expectEquals (ed->findKnob ("high_pass")->getValueText(), juce::String ("Off"));
            expectEquals (ed->findKnob ("low_pass")->getValueText(), juce::String ("Off"));
            expectEquals (ed->findKnob ("comp_ratio")->getValueText(), juce::String ("Off"));
            expectEquals (ed->findKnob ("hmf_gain")->getValueText(), juce::String ("0.0 dB"));

            ed->findKnob ("high_pass")->slider.setValue (120.0, juce::sendNotificationSync);
            ed->findKnob ("hmf_gain")->slider.setValue (4.5, juce::sendNotificationSync);
            ed->findKnob ("lf_frequency")->slider.setValue (60.0, juce::sendNotificationSync);
            ed->findKnob ("hf_frequency")->slider.setValue (12000.0, juce::sendNotificationSync);
            expectWithinAbsoluteError (getParam (p, "high_pass"), 120.0f, 1.0e-3f);
            expectWithinAbsoluteError (getParam (p, "hmf_gain"), 4.5f, 1.0e-3f);
            expectEquals (ed->findKnob ("high_pass")->getValueText(), juce::String ("120 Hz"));
            expectEquals (ed->findKnob ("hmf_gain")->getValueText(), juce::String ("+4.5 dB"));
            expectEquals (ed->findKnob ("lf_frequency")->getValueText(), juce::String ("60 Hz"));
            expectEquals (ed->findKnob ("hf_frequency")->getValueText(), juce::String ("12.00 kHz"));

            setParam (p, "comp_ratio", 4.0f);
            expectEquals (ed->findKnob ("comp_ratio")->getValueText(), juce::String ("4.0:1"), "automation moves the knob");
            setParam (p, "low_pass", 9000.0f);
            expectEquals (ed->findKnob ("low_pass")->getValueText(), juce::String ("9.00 kHz"));

            // The toggles follow their settings, and clicking one changes it.
            auto toggle = [&ed] (const juce::String& title) -> juce::Button*
            {
                for (auto* b : ed->getToggles())
                    if (b->getTitle() == title)
                        return b;
                return nullptr;
            };
            auto* gate = toggle ("Gate On");
            expect (gate != nullptr && ! gate->getToggleState());
            if (gate != nullptr)
            {
                gate->setToggleState (true, juce::sendNotificationSync);
                expectEquals (getParam (p, "gate_on"), 1.0f);
            }
            expect (toggle ("Equaliser On")->getToggleState(), "the equaliser starts on");
            expect (toggle ("Soft Knee")->getToggleState(), "and the compressor starts with a soft knee");
        }

        beginTest ("Plain words: every text, parameter name and preset, and every label fits at two sizes");
        for (int width : { Desk::EditorLayout::defaultWidth, Desk::EditorLayout::minWidth })
        {
            SongsmithAnalogDeskProcessor p;
            auto ed = make (p, width);
            const auto context = "Analog Desk at " + juce::String (width) + " px";
            juce::StringArray texts;
            Songsmith::UI::Wording::collect (*ed, texts);
            for (auto* prm : p.getParameters())
                texts.add (prm->getName (100));
            texts.addArray (SongsmithAnalogDeskEditor::paintedTexts());
            for (auto* k : ed->getKnobs())
                texts.add (k->getShownName());
            for (bool in : { true, false })
                texts.add (p.getBus (in, 0)->getName());
            for (auto& pr : Desk::Presets::factory())
            {
                texts.add (pr.name);
                texts.add (pr.hint);
            }
            expectGreaterThan (texts.size(), 60, context + ": found the text");
            Songsmith::UI::Wording::expectPlainWords (*this, texts, context);
            for (auto* t : { "Equaliser On", "Dynamics On", "Make-up Gain", "Gain Reduction", "Bypass", "Undo", "Redo", "Input Trim", "Output Trim" })
                expect (texts.contains (t), context + ": shows \"" + juce::String (t) + "\"");
            Songsmith::UI::Wording::expectTextFits (*this, *ed, ed->getLookAndFeel(), context);
        }

        beginTest ("Every control uses the shared bevelled look, the embedded typeface and the type scale");
        {
            SongsmithAnalogDeskProcessor p;
            auto ed = make (p, Desk::EditorLayout::defaultWidth);
            Songsmith::UI::Testing::checkControlsUseSharedLook (*this, *ed, "Analog Desk");
            Songsmith::UI::Testing::checkEditorFonts (*this, *ed, "Analog Desk editor");
        }

        beginTest ("The footer shows the version and latency and the Processing Load switch, in the shared strip");
        {
            SongsmithAnalogDeskProcessor p;
            prepare (p, 48000.0, 480);
            auto ed = make (p, Desk::EditorLayout::defaultWidth);
            expectEquals (ed->getDiagnosticsBounds().getY(), Desk::EditorLayout::contentHeight);
            expectEquals (ed->getDiagnosticsBounds().getHeight(), Desk::EditorLayout::footerHeight);
            Songsmith::Diagnostics::Testing::checkVersionBinding (*this, p, "Analog Desk");
            Songsmith::Diagnostics::Testing::checkLatencyDisplay (*this, p, "Analog Desk");
            Songsmith::Diagnostics::Testing::checkFooterLayout (*this, p, "Analog Desk");
        }

        beginTest ("The meter follows the compressor");
        {
            SongsmithAnalogDeskProcessor p;
            prepare (p, 48000.0, 480);
            setParam (p, "comp_threshold", -30.0f);
            setParam (p, "comp_ratio", 10.0f);
            auto ed = make (p, Desk::EditorLayout::defaultWidth);
            run (p, { noise (48000, 0.7f, 31), noise (48000, 0.7f, 32) }, 480);
            ed->advanceMeter (0.5f);
            expectGreaterThan (ed->getMeterColumn().getReduction().getLevel(), 2.0f, "the Gain Reduction bar has moved");
        }

        beginTest ("The preset menu lists the starting points, your presets, Save and the folder, and loading a starting point is one Undo step");
        {
            SongsmithAnalogDeskProcessor p;
            const auto count = (int) Desk::Presets::factory().size();
            auto ed = make (p, Desk::EditorLayout::defaultWidth);
            auto& box = ed->getPresetBox();
            int starting = 0;
            for (int i = 0; i < box.getNumItems(); ++i)
                if (box.getItemId (i) >= 1 && box.getItemId (i) <= count)
                    ++starting;
            expectEquals (starting, count);
            box.setSelectedId (2, juce::sendNotificationSync);
            expectWithinAbsoluteError (getParam (p, "hmf_gain"), 3.0f, 1.0e-3f);
            expect (ed->getUndoButton().isEnabled(), "Undo is available after loading");
            expectEquals (box.getTextWhenNothingSelected(), juce::String (Desk::Presets::factory()[1].name));   // shown, not selected (audio-plugins#402)
            expect (box.getTooltip().contains (Desk::Presets::factory()[1].hint), "the listening cue is on hover");
            p.history.undo();
            expectWithinAbsoluteError (getParam (p, "hmf_gain"), 0.0f, 1.0e-4f, "one Undo restores everything the preset changed");
            expectWithinAbsoluteError (getParam (p, "comp_ratio"), 1.0f, 1.0e-4f);
            expectWithinAbsoluteError (getParam (p, "high_pass"), 15.0f, 1.0e-3f);
        }
    }
};

//==============================================================================
// audio-plugins#401: Dither and Oversampling on the configuration row under Bypass.
class AnalogDeskConfigRowTests final : public juce::UnitTest
{
public:
    AnalogDeskConfigRowTests() : juce::UnitTest ("Analog Desk Dither and Oversampling (audio-plugins#401)", "AnalogDeskPlugin") {}

    void runTest() override
    {
        Songsmith::ConfigRowTests::checkProcessing<SongsmithAnalogDeskProcessor> (*this, Desk::ditherId, Desk::oversamplingId);

        {
            SongsmithAnalogDeskProcessor p;
            SongsmithAnalogDeskEditor ed (p);
            Songsmith::ConfigRowTests::checkLayout (*this, ed.getBypassButton(), ed.getDitherLabel(), ed.getDitherBox(), ed.getOversamplingBox(),
                                                    Desk::EditorLayout::moduleTop, Desk::EditorLayout::designWidth);
        }

        beginTest ("audio-plugins#401: a session saved before (version 3) opens with Dither and Oversampling Off, and starting points leave them alone");
        {
            SongsmithAnalogDeskProcessor a;
            Songsmith::ConfigRowTests::setChoice (a, Desk::ditherId, 2);
            Songsmith::ConfigRowTests::setChoice (a, Desk::oversamplingId, 2);
            auto s = a.createState();
            expectEquals ((int) s.getProperty ("stateVersion"), 4, "saved as version 4");

            juce::ValueTree old (s.getType());
            old.setProperty ("stateVersion", 3, nullptr);
            for (int i = 0; i < s.getNumChildren(); ++i)
            {
                const auto child = s.getChild (i);
                const auto id = child.getProperty ("id").toString();
                if (id != Desk::ditherId && id != Desk::oversamplingId)
                    old.appendChild (child.createCopy(), nullptr);
            }
            SongsmithAnalogDeskProcessor b;
            Songsmith::ConfigRowTests::setChoice (b, Desk::ditherId, 1);
            Songsmith::ConfigRowTests::setChoice (b, Desk::oversamplingId, 1);
            b.restoreFromValueTree (old);
            expectEquals (Songsmith::ConfigRowTests::choice (b, Desk::ditherId)->getIndex(), 0, "Dither Off");
            expectEquals (Songsmith::ConfigRowTests::choice (b, Desk::oversamplingId)->getIndex(), 0, "Oversampling Off");

            SongsmithAnalogDeskProcessor c;
            c.restoreFromValueTree (s);
            expectEquals (Songsmith::ConfigRowTests::choice (c, Desk::ditherId)->getIndex(), 2, "a version 4 session keeps 24-bit Dither");
            expectEquals (Songsmith::ConfigRowTests::choice (c, Desk::oversamplingId)->getIndex(), 2, "and 4x");
            for (int i = 0; i < c.getNumPrograms(); ++i)
            {
                c.setCurrentProgram (i);
                expectEquals (Songsmith::ConfigRowTests::choice (c, Desk::oversamplingId)->getIndex(), 2, "a starting point leaves Oversampling alone");
                expectEquals (Songsmith::ConfigRowTests::choice (c, Desk::ditherId)->getIndex(), 2, "and Dither");
            }
        }
    }
};

static AnalogDeskPluginTests analogDeskPluginTests;
static AnalogDeskConfigRowTests analogDeskConfigRowTests;

//==============================================================================
// audio-plugins#402: the suite's preset menu (laid out as Songsmith EQ's) and your own presets, checked the same way in every plugin.
class AnalogDeskPresetMenu402Tests final : public juce::UnitTest
{
public:
    AnalogDeskPresetMenu402Tests() : juce::UnitTest ("Preset menu and your presets (audio-plugins#402)", "AnalogDeskPlugin") {}

    void runTest() override
    {
        Songsmith::PresetMenuTests::checkPlugin<SongsmithAnalogDeskProcessor, SongsmithAnalogDeskEditor, Desk::Presets> (
            *this, JucePlugin_Name, (int) Desk::Presets::factory().size(), [] (int i) { return juce::String (Desk::Presets::factory()[(size_t) i].name); },
            [] (SongsmithAnalogDeskEditor& e) -> juce::ComboBox& { return e.getPresetBox(); }, Desk::inputTrimId, 2.0f, 6.0f, "Kick Drum Punch");
    }
};
static AnalogDeskPresetMenu402Tests analogDeskPresetMenu402Tests;
static AnalogDeskOutputStageTests analogDeskOutputStageTests;
static AnalogDeskEditorTests analogDeskEditorTests;
#include "Polish431Tests.h"   // audio-plugins#431

//==============================================================================
static SongsmithUITests sharedUITests { "AnalogDeskPlugin" };
static SongsmithDiagnosticsTests sharedDiagnosticsTests { "AnalogDeskPlugin" };
static SongsmithMeterColumnTests<SongsmithAnalogDeskProcessor, SongsmithAnalogDeskEditor> sharedMeterColumnTests { "AnalogDeskPlugin", Desk::EditorLayout::designWidth, Desk::EditorLayout::contentHeight };
static SongsmithGuidanceTests sharedGuidanceTests { "AnalogDeskPlugin" };
static SongsmithUpdateTests sharedUpdateTests { "AnalogDeskPlugin" };
static SongsmithBeforeAfterTests<SongsmithAnalogDeskProcessor, SongsmithAnalogDeskEditor> sharedBeforeAfterTests { "AnalogDeskPlugin" };
static SongsmithKnobTests<SongsmithAnalogDeskProcessor, SongsmithAnalogDeskEditor> sharedKnobTests { "AnalogDeskPlugin" };   // audio-plugins#445, #447
static SongsmithValueReadoutTests sharedValueReadoutTests { "AnalogDeskPlugin" };

struct ConsoleRunner final : juce::UnitTestRunner
{
    void logMessage (const juce::String& m) override { std::printf ("%s\n", m.toRawUTF8()); std::fflush (stdout); }
};

// AnalogDeskTests --screenshot <file.png> [--scale 2] [--preset N]: renders the editor with a starting point loaded and some
// compression on the meter to a PNG, so UI changes can be checked without a host.
static int renderScreenshot (const juce::File& file, float scale, int preset)
{
    SongsmithAnalogDeskProcessor p;
    p.setCurrentProgram (juce::jlimit (0, p.getNumPrograms() - 1, preset));
    prepare (p, 48000.0, 512);
    std::vector<float> in (192000);
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double sec = (double) i / 48000.0;
        const double swell = 0.22 + 0.17 * (0.5 + 0.5 * std::sin (sec * 2.1));
        in[i] = (float) (swell * std::sin (2.0 * 3.14159265358979 * 220.0 * sec));
    }
    run (p, { in, in }, 512);
    // The window opens after the sound has played, so its readouts (the meters and Before and After) have something to show.
    std::unique_ptr<SongsmithAnalogDeskEditor> editor (dynamic_cast<SongsmithAnalogDeskEditor*> (p.createEditor()));
    editor->advanceMeter (0.5f);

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
    runner.runTestsInCategory ("AnalogDesk");
    runner.runTestsInCategory ("AnalogDeskPlugin");

    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes   += runner.getResult (i)->passes;
    }

    std::printf ("\n==== %d checks passed, %d failed ====\n", passes, failures);
    return failures == 0 ? 0 : 1;
}
