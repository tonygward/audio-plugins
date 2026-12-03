#pragma once

// PEQ-04: the EQ Mode in the plugin (parameters, saved sessions, presets, bypass, mono and stereo, Undo) and in the editor
// (the dropdown, the controls of each mode, the response display, layout and wording). Included by PassiveEQTests.cpp after its
// helpers (setParam, getParam, prepare, run, rms).

namespace
{
    // What a session saved before the modes existed holds: the original nine parameters under stateVersion 1, and nothing else.
    juce::ValueTree makeVersion1Session (float lowFrequency, float lowBoost, float lowCut, float highBoostFrequency,
                                         float highBoost, float bandwidth, float highCutFrequency, float highCut)
    {
        juce::ValueTree v ("PARAMETERS");
        v.setProperty ("stateVersion", 1, nullptr);
        auto add = [&v] (const char* id, float value) { v.appendChild (juce::ValueTree ("PARAM", { { "id", id }, { "value", value } }), nullptr); };
        add (Peq::lowFrequencyId, lowFrequency);
        add (Peq::lowBoostId, lowBoost);
        add (Peq::lowCutId, lowCut);
        add (Peq::highBoostFrequencyId, highBoostFrequency);
        add (Peq::highBoostId, highBoost);
        add (Peq::highBandwidthId, bandwidth);
        add (Peq::highCutFrequencyId, highCutFrequency);
        add (Peq::highCutId, highCut);
        add (Peq::bypassId, 0.0f);
        return v;
    }

    std::vector<std::vector<float>> programme (int n)
    {
        std::vector<float> left (n), right (n);
        for (int i = 0; i < n; ++i)
        {
            left[(size_t) i] = 0.25f * (float) std::sin (0.031 * i) + 0.1f * (float) std::sin (0.77 * i);
            right[(size_t) i] = 0.2f * (float) std::sin (0.043 * i) + 0.1f * (float) std::sin (0.51 * i);
        }
        return { left, right };
    }
}

class PassiveEQModePluginTests final : public juce::UnitTest
{
public:
    PassiveEQModePluginTests() : juce::UnitTest ("Songsmith Passive EQ modes (PEQ-04)", "PassiveEQ") {}

    void runTest() override
    {
        beginTest ("Backward compatibility: a session saved before the modes loads as Tone Shaper and sounds exactly as it did");
        {
            const auto saved = makeVersion1Session (3.0f, 6.0f, 2.5f, 5.0f, 7.0f, 2.5f, 2.0f, 3.0f);

            SongsmithPassiveEQProcessor oldSession;
            oldSession.restoreFromValueTree (saved);
            expectEquals (getParam (oldSession, Peq::modeId), 0.0f, "no mode saved means Tone Shaper");
            for (auto* id : { Peq::midLowBoostId, Peq::midDipId, Peq::midHighBoostId })
                expectEquals (getParam (oldSession, id), 0.0f, id);
            expectEquals (getParam (oldSession, Peq::highPassFrequencyId), 0.0f, "filters Off");
            expectEquals (getParam (oldSession, Peq::lowPassFrequencyId), 0.0f);
            expectWithinAbsoluteError (getParam (oldSession, Peq::lowBoostId), 6.0f, 1.0e-3f, "and the old settings are kept");
            expectWithinAbsoluteError (getParam (oldSession, Peq::highBoostId), 7.0f, 1.0e-3f);
            expectEquals (getParam (oldSession, Peq::highCutFrequencyId), 2.0f);

            // Sound: the same as a processor set by hand to those Tone Shaper values, with the mode left alone.
            SongsmithPassiveEQProcessor reference;
            reference.circuitToneShaper = false;   // PEQ-07: an old session keeps the classic curves
            for (auto [id, value] : { std::pair<const char*, float> { Peq::lowFrequencyId, 3.0f }, { Peq::lowBoostId, 6.0f }, { Peq::lowCutId, 2.5f },
                                      { Peq::highBoostFrequencyId, 5.0f }, { Peq::highBoostId, 7.0f }, { Peq::highBandwidthId, 7.5f },   // 2.5 then, turned round (audio-plugins#397)
                                      { Peq::highCutFrequencyId, 2.0f }, { Peq::highCutId, 3.0f } })
                setParam (reference, id, value);
            prepare (oldSession, 48000.0, 256);
            prepare (reference, 48000.0, 256);
            const auto in = programme (24000);
            expect (run (oldSession, in, 256) == run (reference, in, 256), "bit-identical to the Tone Shaper it always was");
            expect (run (oldSession, in, 256)[0] != in[0], "and it is doing something");

            // The same, through the host's saved-state path (XML, as a DAW stores it).
            juce::MemoryBlock block;
            if (auto xml = saved.createXml())
                SongsmithPassiveEQProcessor::copyXmlToBinary (*xml, block);
            SongsmithPassiveEQProcessor viaHost;
            viaHost.setStateInformation (block.getData(), (int) block.getSize());
            expectEquals (getParam (viaHost, Peq::modeId), 0.0f);
            expectWithinAbsoluteError (getParam (viaHost, Peq::lowBoostId), 6.0f, 1.0e-3f);

            // Saving now records the new version, and loading that back keeps everything.
            expectEquals (oldSession.createState().getProperty ("stateVersion", 0).operator int(), SongsmithPassiveEQProcessor::stateVersion);
            expectEquals (SongsmithPassiveEQProcessor::stateVersion, 9);   // 4: songsmithstudio#16 added Output Trim and Auto Gain; 5: audio-plugins#376 added Oversampling; 6: audio-plugins#397; 7: audio-plugins#401 added Dither; 8: PEQ-07 the Tone Shaper voicing
            expectEquals (oldSession.createState().getProperty ("toneShaperVoicing").toString(), juce::String ("classic"),
                          "and an old session saved again keeps the classic curves");
        }

        beginTest ("PEQ-07: new sessions use the EQP-1A circuit; sessions saved before version 8 keep the classic curves they were mixed with");
        {
            SongsmithPassiveEQProcessor fresh;
            expect (fresh.circuitToneShaper.load(), "a new instance uses the circuit");
            expect (fresh.getEngineParams().circuit);
            const auto saved = fresh.createState();
            expectEquals ((int) saved.getProperty ("stateVersion"), 9);
            expectEquals (saved.getProperty ("toneShaperVoicing").toString(), juce::String ("circuit"));

            // A version 7 session (no voicing saved): the classic curves, bit-identical to how it sounded.
            auto v7 = saved.createCopy();
            v7.setProperty ("stateVersion", 7, nullptr);
            v7.removeProperty ("toneShaperVoicing", nullptr);
            SongsmithPassiveEQProcessor old;
            old.restoreFromValueTree (v7);
            expect (! old.circuitToneShaper.load(), "version 7 loads with the classic curves");
            SongsmithPassiveEQProcessor classic, circuit;
            classic.circuitToneShaper = false;
            for (auto* p : { &old, &classic, &circuit })
            {
                setParam (*p, Peq::lowFrequencyId, 1.0f); setParam (*p, Peq::lowBoostId, 8.0f); setParam (*p, Peq::lowCutId, 6.0f);
                setParam (*p, Peq::highBoostId, 6.0f);
                prepare (*p, 48000.0, 256);
            }
            const auto in = programme (24000);
            const auto heard = run (old, in, 256);
            expect (heard == run (classic, in, 256), "bit-identical to the classic Tone Shaper");
            expect (heard != run (circuit, in, 256), "and different from the circuit");

            // Version 8 keeps whichever was saved, through the host's saved-state path.
            for (const bool useCircuit : { false, true })
            {
                SongsmithPassiveEQProcessor a;
                a.circuitToneShaper = useCircuit;
                juce::MemoryBlock block;
                a.getStateInformation (block);
                SongsmithPassiveEQProcessor b;
                b.circuitToneShaper = ! useCircuit;
                b.setStateInformation (block.getData(), (int) block.getSize());
                expect (b.circuitToneShaper.load() == useCircuit, useCircuit ? "circuit comes back" : "classic comes back");
            }

            // A starting point never changes the voicing.
            SongsmithPassiveEQProcessor c;
            c.circuitToneShaper = false;
            for (int i = 0; i < c.getNumPrograms(); ++i)
                c.setCurrentProgram (i);
            expect (! c.circuitToneShaper.load(), "loading every starting point leaves the classic curves in place");
        }

        beginTest ("PEQ-08: new sessions use the HLF-3C's own filter shape; sessions saved before version 9 keep the 12 dB per octave filters they were mixed with");
        {
            SongsmithPassiveEQProcessor fresh;
            expect (fresh.circuitFilter.load(), "a new instance uses the HLF-3C's shape");
            expect (fresh.getEngineParams().filterCircuit);
            const auto saved = fresh.createState();
            expectEquals ((int) saved.getProperty ("stateVersion"), 9);
            expectEquals (saved.getProperty ("frequencyFilterVoicing").toString(), juce::String ("circuit"));

            // A version 8 session (no filter voicing saved): the 12 dB per octave filters, bit-identical to how it sounded.
            auto v8 = saved.createCopy();
            v8.setProperty ("stateVersion", 8, nullptr);
            v8.removeProperty ("frequencyFilterVoicing", nullptr);
            SongsmithPassiveEQProcessor old;
            old.restoreFromValueTree (v8);
            expect (! old.circuitFilter.load(), "version 8 loads with the classic filters");
            SongsmithPassiveEQProcessor classic, circuit;
            classic.circuitFilter = false;
            for (auto* p : { &old, &classic, &circuit })
            {
                setParam (*p, Peq::modeId, 2.0f);
                setParam (*p, Peq::highPassFrequencyId, 4.0f);
                setParam (*p, Peq::lowPassFrequencyId, 5.0f);
                prepare (*p, 48000.0, 256);
            }
            const auto in = programme (24000);
            const auto heard = run (old, in, 256);
            expect (heard == run (classic, in, 256), "bit-identical to the classic Frequency Filter");
            expect (heard != run (circuit, in, 256), "and different from the HLF-3C's shape");
            expect (heard[0] != in[0], "and it is doing something");

            // Version 9 keeps whichever was saved, through the host's saved-state path.
            for (const bool useCircuit : { false, true })
            {
                SongsmithPassiveEQProcessor a;
                a.circuitFilter = useCircuit;
                juce::MemoryBlock block;
                a.getStateInformation (block);
                SongsmithPassiveEQProcessor b;
                b.circuitFilter = ! useCircuit;
                b.setStateInformation (block.getData(), (int) block.getSize());
                expect (b.circuitFilter.load() == useCircuit, useCircuit ? "the HLF-3C's shape comes back" : "classic comes back");
            }

            // A session saved before and opened again keeps its voicing when saved: it does not quietly move to the new one.
            expectEquals (old.createState().getProperty ("frequencyFilterVoicing").toString(), juce::String ("classic"),
                          "an old session saved again keeps the classic filters");

            // A starting point never changes the voicing.
            SongsmithPassiveEQProcessor c;
            c.circuitFilter = false;
            for (int i = 0; i < c.getNumPrograms(); ++i)
                c.setCurrentProgram (i);
            expect (! c.circuitFilter.load(), "loading every starting point leaves the classic filters in place");

            // The Tone Shaper and Mid Shaper are the same in both voicings.
            for (const float mode : { 0.0f, 1.0f })
            {
                SongsmithPassiveEQProcessor x, y;
                x.circuitFilter = true;
                y.circuitFilter = false;
                for (auto* p : { &x, &y })
                {
                    setParam (*p, Peq::modeId, mode);
                    setParam (*p, Peq::lowBoostId, 6.0f);
                    prepare (*p, 48000.0, 256);
                }
                expect (run (x, in, 256) == run (y, in, 256), juce::String (mode == 0.0f ? "Tone Shaper" : "Mid Shaper") + " does not depend on the filter voicing");
            }
        }

        beginTest ("Backward compatibility: a preset file saved before the modes loads as Tone Shaper, even from another mode");
        {
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("peq-mode-preset-" + juce::String (juce::Random::getSystemRandom().nextInt()));
            Peq::Presets::setDefaultFolderRootForTesting (root);
            {
                SongsmithPassiveEQProcessor p;
                const auto folder = p.presets.getUserFolder();
                folder.createDirectory();
                juce::XmlElement xml (Peq::Presets::rootTag);
                xml.setAttribute ("version", 1);
                xml.setAttribute (Peq::lowFrequencyId, 1.0);
                xml.setAttribute (Peq::lowBoostId, 5.0);
                xml.setAttribute (Peq::lowCutId, 2.0);
                xml.setAttribute (Peq::highBoostFrequencyId, 3.0);
                xml.setAttribute (Peq::highBoostId, 0.0);
                xml.setAttribute (Peq::highBandwidthId, 5.0);
                xml.setAttribute (Peq::highCutFrequencyId, 1.0);
                xml.setAttribute (Peq::highCutId, 0.0);
                const auto file = folder.getChildFile ("Old Bass.sspreset");
                expect (xml.writeTo (file));

                setParam (p, Peq::modeId, 2.0f);   // the plug-in is in Frequency Filter with a high-pass set
                setParam (p, Peq::highPassFrequencyId, 4.0f);
                setParam (p, Peq::midDipId, 5.0f);
                juce::String error;
                expect (p.presets.loadFile (file, error), error);
                expectEquals (getParam (p, Peq::modeId), 0.0f, "an old preset is a Tone Shaper preset");
                expectEquals (getParam (p, Peq::highPassFrequencyId), 0.0f, "and leaves no other mode's settings behind");
                expectEquals (getParam (p, Peq::midDipId), 0.0f);
                expectWithinAbsoluteError (getParam (p, Peq::lowBoostId), 5.0f, 1.0e-3f);
            }
            root.deleteRecursively();
            Peq::Presets::setDefaultFolderRootForTesting ({});
        }

        beginTest ("PEQ-05 and audio-plugins#397: a session or a preset file saved with earlier filter steps moves to the nearest HLF-3C step");
        {
            // Version 2 (0.5.52): high-pass Off, 30, 50, 80, 120, 200 Hz; low-pass Off, 5, 7, 10, 15 kHz. PEQ-05 kept those frequencies;
            // audio-plugins#397 then moves each to the nearest of the HLF-3C's positions (on a log scale).
            SongsmithPassiveEQProcessor a;
            setParam (a, Peq::modeId, 2.0f);
            setParam (a, Peq::highPassFrequencyId, 5.0f);   // 200 Hz in version 2
            setParam (a, Peq::lowPassFrequencyId, 3.0f);    // 10 kHz in version 2
            auto saved = a.createState();
            saved.setProperty ("stateVersion", 2, nullptr);
            SongsmithPassiveEQProcessor b;
            b.restoreFromValueTree (saved);
            expectEquals (SongsmithPassive::highPassFrequencies[(size_t) getParam (b, Peq::highPassFrequencyId)], 250.0f, "200 Hz goes to the nearest step, 250 Hz");
            expectEquals (SongsmithPassive::lowPassFrequencies[(size_t) getParam (b, Peq::lowPassFrequencyId)], 10000.0f, "10 kHz stays 10 kHz");
            const float oldHighPassHz[] = { 0.0f, 30.0f, 50.0f, 80.0f, 120.0f, 200.0f }, nowHighPassHz[] = { 0.0f, 50.0f, 50.0f, 80.0f, 100.0f, 250.0f };
            for (int oldIndex = 0; oldIndex < 6; ++oldIndex)
            {
                const float v5 = (float) Peq::migratedHighPassIndex (oldIndex);
                expectEquals (SongsmithPassive::highPassFrequencies[(size_t) Peq::migratedBefore397 (Peq::highPassFrequencyId, v5)], nowHighPassHz[oldIndex],
                              "old high-pass step " + juce::String (oldHighPassHz[oldIndex]));
            }
            const float nowLowPassHz[] = { 0.0f, 5000.0f, 8000.0f, 10000.0f, 15000.0f };
            for (int oldIndex = 0; oldIndex < 5; ++oldIndex)
            {
                const float v5 = (float) Peq::migratedLowPassIndex (oldIndex);
                expectEquals (SongsmithPassive::lowPassFrequencies[(size_t) Peq::migratedBefore397 (Peq::lowPassFrequencyId, v5)], nowLowPassHz[oldIndex], "every old low-pass step");
            }

            // The same session saved now (version 6) is not remapped.
            const auto block = stateOf (a);
            SongsmithPassiveEQProcessor c;
            c.setStateInformation (block.getData(), (int) block.getSize());
            expectEquals (getParam (c, Peq::highPassFrequencyId), 5.0f, "a current session loads as saved");

            // A preset file written by 0.5.52 has version 1 and the old positions.
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("peq-mode-preset3-" + juce::String (juce::Random::getSystemRandom().nextInt()));
            Peq::Presets::setDefaultFolderRootForTesting (root);
            {
                SongsmithPassiveEQProcessor p;
                const auto folder = p.presets.getUserFolder();
                folder.createDirectory();
                juce::XmlElement xml (Peq::Presets::rootTag);
                xml.setAttribute ("version", 1);
                xml.setAttribute (Peq::modeId, 2.0);
                xml.setAttribute (Peq::highPassFrequencyId, 5.0);   // 200 Hz
                xml.setAttribute (Peq::lowPassFrequencyId, 4.0);    // 15 kHz
                const auto file = folder.getChildFile ("Old Filter.sspreset");
                expect (xml.writeTo (file));
                juce::String error;
                expect (p.presets.loadFile (file, error), error);
                expectEquals (SongsmithPassive::highPassFrequencies[(size_t) getParam (p, Peq::highPassFrequencyId)], 250.0f, "an old preset's 200 Hz goes to 250 Hz");
                expectEquals (SongsmithPassive::lowPassFrequencies[(size_t) getParam (p, Peq::lowPassFrequencyId)], 15000.0f, "and 15 kHz stays");

                // A preset saved now is version 3 and loads exactly as saved.
                setParam (p, Peq::highPassFrequencyId, 7.0f);   // 750 Hz
                setParam (p, Peq::lowPassFrequencyId, 1.0f);    // 1.5 kHz
                expect (p.presets.saveAs ("New Filter", error), error);
                setParam (p, Peq::highPassFrequencyId, 0.0f);
                setParam (p, Peq::lowPassFrequencyId, 0.0f);
                expect (p.presets.loadFile (folder.getChildFile ("New Filter.sspreset"), error), error);
                expectEquals (getParam (p, Peq::highPassFrequencyId), 7.0f, "a new preset is not remapped");
                expectEquals (getParam (p, Peq::lowPassFrequencyId), 1.0f);
            }
            root.deleteRecursively();
            Peq::Presets::setDefaultFolderRootForTesting ({});
        }

        beginTest ("audio-plugins#397: a session saved before keeps the same width of high boost and moves the Mid Shaper to the nearest MEQ-5 step");
        {
            SongsmithPassiveEQProcessor a;
            setParam (a, Peq::highBandwidthId, 2.0f);       // fairly broad then (0 was broad)
            setParam (a, Peq::midDipFrequencyId, 8.0f);     // 4.5 kHz then
            setParam (a, Peq::midHighFrequencyId, 4.0f);    // 6 kHz then
            setParam (a, Peq::midHighBoostId, 8.0f);
            auto saved = a.createState();
            saved.setProperty ("stateVersion", 5, nullptr);
            // A version 5 session stored the High-Mid Boost before it was capped: put 9.5 dB in the saved tree directly.
            for (int i = 0; i < saved.getNumChildren(); ++i)
                if (saved.getChild (i).getProperty ("id").toString() == Peq::midHighBoostId)
                    saved.getChild (i).setProperty ("value", 9.5f, nullptr);
            SongsmithPassiveEQProcessor b;
            b.restoreFromValueTree (saved);
            expectWithinAbsoluteError (getParam (b, Peq::highBandwidthId), 8.0f, 1.0e-4f, "Bandwidth turned round: 2 then is 8 now");
            expectWithinAbsoluteError ((float) SongsmithPassive::bandwidthQ (getParam (b, Peq::highBandwidthId) / Peq::maxBandwidth),
                                       (float) (SongsmithPassive::minBandwidthQ + (SongsmithPassive::maxBandwidthQ - SongsmithPassive::minBandwidthQ) * 0.2),
                                       1.0e-5f, "the same Q as the old Bandwidth 2 had, so it sounds the same");
            expectEquals (SongsmithPassive::midDipFrequencies[(size_t) getParam (b, Peq::midDipFrequencyId)], 5000.0f, "4.5 kHz goes to the nearest step, 5 kHz");
            expectEquals (SongsmithPassive::midHighFrequencies[(size_t) getParam (b, Peq::midHighFrequencyId)], 5000.0f, "6 kHz goes to 5 kHz, the MEQ-5's highest");
            expectWithinAbsoluteError (getParam (b, Peq::midHighBoostId), 8.0f, 1.0e-4f, "the High-Mid Boost is capped at the MEQ-5's 8 dB");

            // A current session is not touched.
            SongsmithPassiveEQProcessor c;
            c.restoreFromValueTree (a.createState());
            expectWithinAbsoluteError (getParam (c, Peq::highBandwidthId), 2.0f, 1.0e-4f, "a session saved now loads as saved");

            // A preset file from before (version 2) is turned round the same way.
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("peq-397-" + juce::String (juce::Random::getSystemRandom().nextInt()));
            Peq::Presets::setDefaultFolderRootForTesting (root);
            {
                SongsmithPassiveEQProcessor p;
                const auto folder = p.presets.getUserFolder();
                folder.createDirectory();
                juce::XmlElement xml (Peq::Presets::rootTag);
                xml.setAttribute ("version", 2);
                xml.setAttribute (Peq::highBandwidthId, 3.0);
                xml.setAttribute (Peq::midDipFrequencyId, 8.0);   // 4.5 kHz
                const auto file = folder.getChildFile ("Before 397.sspreset");
                expect (xml.writeTo (file));
                juce::String error;
                expect (p.presets.loadFile (file, error), error);
                expectWithinAbsoluteError (getParam (p, Peq::highBandwidthId), 7.0f, 1.0e-4f, "a preset's Bandwidth 3 is 7 now");
                expectEquals (SongsmithPassive::midDipFrequencies[(size_t) getParam (p, Peq::midDipFrequencyId)], 5000.0f);
            }
            root.deleteRecursively();
            Peq::Presets::setDefaultFolderRootForTesting ({});
        }

        beginTest ("PEQ-05: the nine use-case starting points restore their whole sound from any mode, and one Undo undoes each");
        {
            const char* names[] = { "Punchy Kick", "Deep, Tight Bass", "Mix Bus Air", "Bass Definition", "Clear Lead Vocal",
                                    "More Attack on a Soft-Sounding Part", "Rumble Cleanup", "Tighter Rhythm Guitar", "Telephone Voice or Guitar" };
            const int modes[] = { 0, 0, 0, 1, 1, 1, 2, 2, 2 };
            SongsmithPassiveEQProcessor p;
            p.circuitToneShaper = false;   // the table's own amounts (PEQ-07: the circuit adjusts a few)
            const auto& list = Peq::Presets::factory();
            for (int k = 0; k < 9; ++k)
            {
                int index = -1;
                for (int i = 0; i < (int) list.size(); ++i)
                    if (juce::String (list[(size_t) i].name) == names[k])
                        index = i;
                expectGreaterOrEqual (index, 0, juce::String (names[k]) + " is in the menu");
                if (index < 0)
                    continue;

                // From a different mode, with leftovers in every mode, to prove nothing stays behind.
                setParam (p, Peq::modeId, (float) ((modes[k] + 1) % 3));
                setParam (p, Peq::lowBoostId, 9.0f); setParam (p, Peq::midDipId, 7.0f); setParam (p, Peq::highPassFrequencyId, 4.0f); setParam (p, Peq::lowPassFrequencyId, 2.0f);
                p.history.clear();
                p.history.runStep ("preset load", [&] { p.presets.loadFactory (index); });
                const auto& f = list[(size_t) index];
                expectEquals (getParam (p, Peq::modeId), (float) modes[k], juce::String (names[k]) + " switches to its mode");
                expectWithinAbsoluteError (getParam (p, Peq::lowBoostId), f.lowBoost, 1.0e-3f, "the Tone Shaper leftovers are replaced");
                expectWithinAbsoluteError (getParam (p, Peq::midDipId), f.midDip, 1.0e-3f, "the Mid Shaper leftovers are replaced");
                expectEquals (getParam (p, Peq::highPassFrequencyId), (float) f.highPass, "the filter leftovers are replaced");
                expectEquals (getParam (p, Peq::lowPassFrequencyId), (float) f.lowPass);

                // A saved and reopened session recalls the same mode and settings.
                const auto block = stateOf (p);
                SongsmithPassiveEQProcessor reopened;
                reopened.setStateInformation (block.getData(), (int) block.getSize());
                for (auto* id : { Peq::modeId, Peq::lowFrequencyId, Peq::lowBoostId, Peq::lowCutId, Peq::highBoostId, Peq::midLowFrequencyId, Peq::midLowBoostId,
                                  Peq::midDipFrequencyId, Peq::midDipId, Peq::midHighFrequencyId, Peq::midHighBoostId, Peq::highPassFrequencyId, Peq::lowPassFrequencyId })
                    expectWithinAbsoluteError (getParam (reopened, id), getParam (p, id), 1.0e-3f, juce::String (names[k]) + " reopened: " + id);

                p.history.undo();
                expectEquals (getParam (p, Peq::modeId), (float) ((modes[k] + 1) % 3), "one Undo returns to the previous mode");
                p.history.redo();
                expectEquals (getParam (p, Peq::modeId), (float) modes[k], "and Redo brings the preset back");
                expectEquals (getParam (p, Peq::highPassFrequencyId), (float) f.highPass);
            }
        }

        beginTest ("PEQ-05: each use-case starting point does what its name says");
        {
            // PEQ-07: in both voicings. In the EQP-1A circuit the boost-and-cut dip sits higher (about 600 Hz at 60 Hz, 250 to
            // 400 Hz at 30 Hz), so "the low middle" and "the notes above it" are checked there.
            for (const bool circuit : { false, true })
            {
            auto responseFor = [circuit] (const char* name)
            {
                SongsmithPassiveEQProcessor p;
                p.circuitToneShaper = circuit;
                const auto& list = Peq::Presets::factory();
                for (int i = 0; i < (int) list.size(); ++i)
                    if (juce::String (list[(size_t) i].name) == name)
                        p.presets.loadFactory (i);
                auto e = std::make_unique<SongsmithPassive::Engine>();
                e->prepare (48000.0);
                e->setParams (p.getEngineParams());
                return e;
            };
            auto kick = responseFor ("Punchy Kick");
            expectGreaterThan (kick->responseDb (60.0), 1.5f, "Punchy Kick lifts 60 Hz");
            expectLessThan (kick->responseDb (circuit ? 600.0 : 200.0), 0.0f, "and takes a little away from the low middle");
            auto bass = responseFor ("Deep, Tight Bass");
            expectGreaterThan (bass->responseDb (30.0), 1.0f, "Deep, Tight Bass lifts 30 Hz");
            expectLessThan (bass->responseDb (circuit ? 250.0 : 100.0), -0.3f, "and tightens the notes above it");
            auto air = responseFor ("Mix Bus Air");
            expectGreaterThan (air->responseDb (16000.0), 1.5f, "Mix Bus Air lifts 16 kHz");
            expectLessThan (std::abs (air->responseDb (500.0)), 0.3f, "and leaves the middle alone");
            auto definition = responseFor ("Bass Definition");
            expectLessThan (definition->responseDb (300.0), -2.0f, "Bass Definition dips 300 Hz");
            expectGreaterThan (definition->responseDb (1000.0), 2.0f, "and lifts 1 kHz");
            auto vocal = responseFor ("Clear Lead Vocal");
            expectLessThan (vocal->responseDb (300.0), -1.0f, "Clear Lead Vocal dips 300 Hz");
            expectGreaterThan (vocal->responseDb (3000.0), 1.0f, "and still lifts 3 kHz, a little (audio-plugins#441 lowered it to +1.5 dB)");
            auto attack = responseFor ("More Attack on a Soft-Sounding Part");
            expectLessThan (attack->responseDb (500.0), -1.0f, "More Attack dips 500 Hz");
            expectGreaterThan (attack->responseDb (3000.0), 2.0f, "and lifts 3 kHz");
            auto rumble = responseFor ("Rumble Cleanup");
            expectWithinAbsoluteError (rumble->responseDb (50.0), -3.0f, 0.2f, "Rumble Cleanup is 3 dB down at 50 Hz");
            expectLessThan (std::abs (rumble->responseDb (10000.0)), 0.1f, "with the top untouched");
            auto guitar = responseFor ("Tighter Rhythm Guitar");
            expectWithinAbsoluteError (guitar->responseDb (150.0), -3.0f, 0.2f, "Tighter Rhythm Guitar is 3 dB down at 150 Hz");
            expectWithinAbsoluteError (guitar->responseDb (5000.0), -3.0f, 0.5f, "and at 5 kHz");
            auto phone = responseFor ("Telephone Voice or Guitar");
            expectWithinAbsoluteError (phone->responseDb (500.0), -3.0f, 0.2f, "Telephone Voice is 3 dB down at 500 Hz");
            expectWithinAbsoluteError (phone->responseDb (3000.0), -3.0f, 0.5f, "and at 3 kHz");
            }
        }

        beginTest ("A new preset saves the mode and every setting, and reloads them");
        {
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("peq-mode-preset2-" + juce::String (juce::Random::getSystemRandom().nextInt()));
            Peq::Presets::setDefaultFolderRootForTesting (root);
            {
                SongsmithPassiveEQProcessor p;
                setParam (p, Peq::modeId, 1.0f);
                setParam (p, Peq::midLowFrequencyId, 3.0f);
                setParam (p, Peq::midLowBoostId, 4.5f);
                setParam (p, Peq::midDipFrequencyId, 7.0f);
                setParam (p, Peq::midDipId, 3.0f);
                setParam (p, Peq::midHighFrequencyId, 4.0f);
                setParam (p, Peq::midHighBoostId, 6.0f);
                setParam (p, Peq::highPassFrequencyId, 2.0f);
                setParam (p, Peq::lowPassFrequencyId, 3.0f);
                juce::String error;
                expect (p.presets.saveAs ("Mid Test", error), error);
                for (int idIndex = 0; idIndex < Peq::Presets::numPresetParameters; ++idIndex)
                    setParam (p, Peq::Presets::presetParameterIds[idIndex], 0.0f);
                expectEquals (getParam (p, Peq::modeId), 0.0f);
                expect (p.presets.loadFile (p.presets.getUserPresetFiles().getFirst(), error), error);
                expectEquals (getParam (p, Peq::modeId), 1.0f, "the mode comes back");
                expectEquals (getParam (p, Peq::midLowFrequencyId), 3.0f);
                expectWithinAbsoluteError (getParam (p, Peq::midLowBoostId), 4.5f, 1.0e-3f);
                expectEquals (getParam (p, Peq::midDipFrequencyId), 7.0f);
                expectWithinAbsoluteError (getParam (p, Peq::midDipId), 3.0f, 1.0e-3f);
                expectEquals (getParam (p, Peq::midHighFrequencyId), 4.0f);
                expectWithinAbsoluteError (getParam (p, Peq::midHighBoostId), 6.0f, 1.0e-3f);
                expectEquals (getParam (p, Peq::highPassFrequencyId), 2.0f);
                expectEquals (getParam (p, Peq::lowPassFrequencyId), 3.0f);
            }
            root.deleteRecursively();
            Peq::Presets::setDefaultFolderRootForTesting ({});
        }

        beginTest ("Saved sessions round-trip the mode and every mode's settings, and each mode keeps its own settings");
        {
            SongsmithPassiveEQProcessor a;
            setParam (a, Peq::lowBoostId, 5.0f);            // Tone Shaper
            setParam (a, Peq::modeId, 1.0f);
            setParam (a, Peq::midDipId, 4.0f);              // Mid Shaper
            setParam (a, Peq::midDipFrequencyId, 6.0f);
            setParam (a, Peq::modeId, 2.0f);
            setParam (a, Peq::highPassFrequencyId, 3.0f);   // Frequency Filter
            expectWithinAbsoluteError (getParam (a, Peq::lowBoostId), 5.0f, 1.0e-3f, "switching mode does not discard another mode's setting");
            expectWithinAbsoluteError (getParam (a, Peq::midDipId), 4.0f, 1.0e-3f);

            const auto block = stateOf (a);
            SongsmithPassiveEQProcessor b;
            b.setStateInformation (block.getData(), (int) block.getSize());
            for (auto* id : { Peq::modeId, Peq::lowBoostId, Peq::midDipId, Peq::midDipFrequencyId, Peq::highPassFrequencyId, Peq::lowPassFrequencyId })
                expectWithinAbsoluteError (getParam (b, id), getParam (a, id), 1.0e-3f, id);
            expectEquals (getParam (b, Peq::modeId), 2.0f, "the mode itself");

            // A state with an out-of-range mode is clamped, never trusted.
            auto odd = a.createState();
            for (auto child : odd)
                if (child.getProperty ("id").toString() == Peq::modeId)
                    child.setProperty ("value", 99.0f, nullptr);
            b.restoreFromValueTree (odd);
            expectLessOrEqual (getParam (b, Peq::modeId), 2.0f);
            expectGreaterOrEqual (getParam (b, Peq::modeId), 0.0f);
        }

        beginTest ("The sound follows the mode: Tone Shaper, Mid Shaper and Frequency Filter each do their own thing");
        {
            auto levelAt = [] (SongsmithPassiveEQProcessor& p, double hz)
            {
                prepare (p, 48000.0, 256);
                std::vector<float> tone ((size_t) 48000);
                for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * (double) i / 48000.0);
                const auto out = run (p, { tone, tone }, 256)[0];
                return 20.0f * std::log10 (rms (out, 24000) / rms (tone, 24000));
            };
            {
                SongsmithPassiveEQProcessor p;   // Tone Shaper: a low boost at 60 Hz
                setParam (p, Peq::lowFrequencyId, 2.0f); setParam (p, Peq::lowBoostId, 8.0f);
                expectGreaterThan (levelAt (p, 25.0), 6.0f, "Tone Shaper boosts the low end");
            }
            {
                SongsmithPassiveEQProcessor p;   // Mid Shaper: a 6 dB dip at 1 kHz
                setParam (p, Peq::modeId, 1.0f); setParam (p, Peq::midDipFrequencyId, 4.0f); setParam (p, Peq::midDipId, 6.0f);
                expectWithinAbsoluteError (levelAt (p, 1000.0), -6.0f, 0.5f, "Mid Shaper dips the middle by the amount set");
            }
            {
                SongsmithPassiveEQProcessor p;   // Frequency Filter: a high-pass at 120 Hz
                setParam (p, Peq::modeId, 2.0f); setParam (p, Peq::highPassFrequencyId, 4.0f);
                expectLessThan (levelAt (p, 30.0), -10.0f, "Frequency Filter removes the low end");
                SongsmithPassiveEQProcessor q;
                setParam (q, Peq::modeId, 2.0f); setParam (q, Peq::highPassFrequencyId, 4.0f);
                expectLessThan (std::abs (levelAt (q, 2000.0)), 0.2f, "and leaves the middle alone");
            }
        }

        beginTest ("Bypass is bit-exact in every mode, and mono and stereo agree");
        for (int mode = 0; mode < 3; ++mode)
        {
            SongsmithPassiveEQProcessor p;
            setParam (p, Peq::modeId, (float) mode);
            setParam (p, Peq::lowBoostId, 6.0f); setParam (p, Peq::midLowBoostId, 6.0f); setParam (p, Peq::midDipId, 6.0f);
            setParam (p, Peq::highPassFrequencyId, 3.0f); setParam (p, Peq::lowPassFrequencyId, 2.0f);
            setParam (p, Peq::bypassId, 1.0f);
            prepare (p, 48000.0, 256);
            const auto in = programme (24000);
            const auto out = run (p, in, 256);
            bool exact = true;
            for (size_t i = 12000; i < in[0].size(); ++i)
                exact = exact && out[0][i] == in[0][i] && out[1][i] == in[1][i];
            expect (exact, "bypassed output equals the input, mode " + juce::String (mode));

            setParam (p, Peq::bypassId, 0.0f);
            prepare (p, 48000.0, 256);
            const auto stereo = run (p, { in[0], in[0] }, 256);
            SongsmithPassiveEQProcessor m;
            setParam (m, Peq::modeId, (float) mode);
            setParam (m, Peq::lowBoostId, 6.0f); setParam (m, Peq::midLowBoostId, 6.0f); setParam (m, Peq::midDipId, 6.0f);
            setParam (m, Peq::highPassFrequencyId, 3.0f); setParam (m, Peq::lowPassFrequencyId, 2.0f);
            prepare (m, 48000.0, 256, 1);
            const auto mono = run (m, { in[0] }, 256);
            expect (mono[0] == stereo[0] && stereo[0] == stereo[1], "mono equals each stereo channel, mode " + juce::String (mode));
            for (auto s : stereo[0]) if (! std::isfinite (s)) { expect (false, "finite"); break; }
        }

        beginTest ("Output metering reads what leaves the plug-in in every mode");
        for (int mode = 0; mode < 3; ++mode)
        {
            SongsmithPassiveEQProcessor p;
            setParam (p, Peq::modeId, (float) mode);
            setParam (p, Peq::highPassFrequencyId, 5.0f);
            prepare (p, 48000.0, 256);
            std::vector<float> left (24000), right (24000);
            for (size_t i = 0; i < left.size(); ++i) { left[i] = 0.5f * (float) std::sin (0.02 * (double) i); right[i] = 0.25f * (float) std::sin (0.02 * (double) i); }
            p.outputMeter.readAndResetChannel (0);
            const auto out = run (p, { left, right }, 256);
            const float l = p.outputMeter.readAndResetChannel (0), r = p.outputMeter.readAndResetChannel (1);
            float peakL = 0.0f, peakR = 0.0f;
            for (size_t i = 0; i < out[0].size(); ++i) { peakL = std::max (peakL, std::abs (out[0][i])); peakR = std::max (peakR, std::abs (out[1][i])); }
            expectWithinAbsoluteError (l, peakL, 0.02f, "left, mode " + juce::String (mode));
            expectWithinAbsoluteError (r, peakR, 0.02f, "right, mode " + juce::String (mode));
        }

        beginTest ("Undo and Redo reverse a mode change and a mode's controls, and host automation of the mode is not in the history");
        {
            SongsmithPassiveEQProcessor p;
            Songsmith::UI::Testing::checkParameterHistory (*this, p, Peq::midDipId, Peq::midHighBoostId, "Passive EQ mid controls");

            // The mode is a choice, so its steps are checked directly: one gesture is one Undo step.
            p.history.clear();
            auto* mode = p.apvts.getParameter (Peq::modeId);
            mode->beginChangeGesture();
            mode->setValueNotifyingHost (mode->convertTo0to1 (1.0f));
            mode->endChangeGesture();
            expectEquals (getParam (p, Peq::modeId), 1.0f);
            expect (p.history.canUndo(), "choosing a mode can be undone");
            p.history.undo();
            expectEquals (getParam (p, Peq::modeId), 0.0f, "Undo goes back to Tone Shaper");
            expect (p.history.canRedo());
            p.history.redo();
            expectEquals (getParam (p, Peq::modeId), 1.0f, "Redo chooses Mid Shaper again");

            // Host automation of the mode is not something the musician did, so it never enters the history.
            p.history.clear();
            setParam (p, Peq::modeId, 2.0f);
            expect (! p.history.canUndo(), "automation is not in the history");
        }

        beginTest ("Every starting point is in its own mode, and loading one is a single Undo step that returns to the previous mode");
        {
            SongsmithPassiveEQProcessor p;
            expectEquals (getParam (p, Peq::modeId), 0.0f);
            p.history.clear();
            int midCount = 0, filterCount = 0;
            for (int i = 0; i < (int) Peq::Presets::factory().size(); ++i)
            {
                const auto& f = Peq::Presets::factory()[(size_t) i];
                midCount += f.mode == 1;
                filterCount += f.mode == 2;
            }
            expectEquals (midCount, 6, "six Mid Shaper starting points (two, three more in PEQ-05, and Electric Guitar Bus Warmth in audio-plugins#402)");
            expectEquals (filterCount, 5, "five Frequency Filter starting points (two, and three more in PEQ-05)");
            p.history.runStep ("preset load", [&] { p.presets.loadFactory (6); });
            expectEquals (getParam (p, Peq::modeId), 1.0f, "loading a Mid Shaper starting point selects Mid Shaper");
            p.history.undo();
            expectEquals (getParam (p, Peq::modeId), 0.0f, "one Undo step puts everything back, mode included");
        }
    }
};

//==============================================================================
class PassiveEQModeEditorTests final : public juce::UnitTest
{
public:
    PassiveEQModeEditorTests() : juce::UnitTest ("Songsmith Passive EQ mode editor (PEQ-04)", "PassiveEQ") {}

    static std::unique_ptr<SongsmithPassiveEQEditor> make (SongsmithPassiveEQProcessor& p, int width)
    {
        p.editorWidth = width;
        return std::unique_ptr<SongsmithPassiveEQEditor> (dynamic_cast<SongsmithPassiveEQEditor*> (p.createEditor()));
    }

    void runTest() override
    {
        namespace L = Peq::EditorLayout;

        beginTest ("audio-plugins#401: one button per EQ Mode, in its own row under the title bar and outside the blue panel, exactly the three modes");
        {
            SongsmithPassiveEQProcessor p;
            auto ed = make (p, L::defaultWidth);
            expectEquals (ed->getNumModeButtons(), 3);
            expectEquals (ed->getModeButton (0).getButtonText(), juce::String ("Tone Shaper"));
            expectEquals (ed->getModeButton (1).getButtonText(), juce::String ("Mid Shaper"));
            expectEquals (ed->getModeButton (2).getButtonText(), juce::String ("Frequency Filter"));
            expect (ed->getModeButton (0).getToggleState() && ! ed->getModeButton (1).getToggleState() && ! ed->getModeButton (2).getToggleState(),
                    "Tone Shaper is the default, and only its button is lit");
            expectEquals (ed->getShownMode(), 0);
            const auto row = ed->getModeButtonsBounds();
            expect (ed->getModeLabel().getText() == "EQ Mode" && ed->getModeLabel().getRight() <= row.getX(), "captioned, to their left");
            expect (row.getY() >= (int) Songsmith::UI::titleBarHeight, "directly under the title bar");
            expect (row.getBottom() < L::plateTop, "outside the blue panel: the panel starts below the row");
            expect (row.getBottom() <= ed->getCurveBounds().getY(), "above the response graph");
            juce::String help;
            for (int i = 0; i < 3; ++i)
            {
                auto& b = ed->getModeButton (i);
                expect (b.isVisible() && b.getHeight() >= 26, "visible and an easy click target");
                expect (b.getTitle() == "EQ Mode " + b.getButtonText(), "accessible name");
                const auto font = b.getLookAndFeel().getTextButtonFont (b, b.getHeight());
                expect (b.getWidth() >= Songsmith::UI::Dropdown::textWidth (b.getButtonText(), font) + 12, "its word fits: " + b.getButtonText());
                if (i > 0)
                    expect (ed->getModeButton (i - 1).getRight() < b.getX() && ed->getModeButton (i - 1).getY() == b.getY(), "side by side, in order, not overlapping");
                for (const auto* name : { "EQP-1A", "MEQ-5", "HLF-3C" })
                    expect (! b.getButtonText().contains (name), "classic names are help text, never the mode names");
                help << b.getTooltip();
            }
            for (const auto* word : { "Tone Shaper", "Mid Shaper", "Frequency Filter", "EQP-1A", "MEQ-5", "HLF-3C" })
                expect (help.contains (word), juce::String ("the help names ") + word);
            expect (row.getRight() < ed->getDitherLabel().getX(), "clear of Dither and Oversampling at the right of the row");
        }

        beginTest ("Choosing a mode writes the parameter; automation, presets and restored sessions update the dropdown and the controls");
        {
            SongsmithPassiveEQProcessor p;
            auto ed = make (p, L::defaultWidth);
            ed->getModeButton (1).onClick();   // as a click does
            expectEquals (getParam (p, Peq::modeId), 1.0f, "chosen by the musician");
            expectEquals (ed->getShownMode(), 1);
            expect (ed->getModeButton (1).getToggleState() && ! ed->getModeButton (0).getToggleState(), "the chosen mode is lit");
            expect (p.history.canUndo(), "one Undo step");
            setParam (p, Peq::modeId, 2.0f);
            expect (ed->getModeButton (2).getToggleState() && ! ed->getModeButton (1).getToggleState(), "automation lights its button");
            expectEquals (ed->getShownMode(), 2);
            p.presets.loadFactory (6);   // a Mid Shaper starting point
            expect (ed->getModeButton (1).getToggleState(), "a starting point selects its mode");

            auto q = std::make_unique<SongsmithPassiveEQProcessor>();
            const auto block = stateOf (p);
            q->setStateInformation (block.getData(), (int) block.getSize());
            auto e2 = make (*q, L::defaultWidth);
            expect (e2->getModeButton (1).getToggleState(), "a restored session opens in its mode");
            expectEquals (e2->getShownMode(), 1);

            // An old session opens as Tone Shaper.
            SongsmithPassiveEQProcessor old;
            old.restoreFromValueTree (makeVersion1Session (2.0f, 4.0f, 3.0f, 3.0f, 0.0f, 5.0f, 1.0f, 0.0f));
            auto e3 = make (old, L::defaultWidth);
            expect (e3->getModeButton (0).getToggleState());
            expect (e3->getLowBoostKnob().isVisible() && ! e3->getMidDipKnob().isVisible(), "with the Tone Shaper controls");
        }

        beginTest ("Each mode shows only its own controls, inside its groups, clear of each other, the graph and the meter");
        for (int width : { L::minWidth, L::defaultWidth, L::maxWidth })
        for (int mode = 0; mode < 3; ++mode)
        {
            SongsmithPassiveEQProcessor p;
            setParam (p, Peq::modeId, (float) mode);
            auto ed = make (p, width);
            const auto context = "mode " + juce::String (mode) + " at " + juce::String (width) + " px";
            const bool tone = mode == 0, mid = mode == 1, filter = mode == 2;

            expect (ed->getLowBoostKnob().isVisible() == tone && ed->getLowSwitch().isVisible() == tone && ed->getHighCutKnob().isVisible() == tone, context + ": Tone Shaper controls");
            expect (ed->getMidLowKnob().isVisible() == mid && ed->getMidDipKnob().isVisible() == mid && ed->getMidHighKnob().isVisible() == mid
                        && ed->getMidDipSwitch().isVisible() == mid, context + ": Mid Shaper controls");
            expect (ed->getHighPassKnob().isVisible() == filter && ed->getLowPassKnob().isVisible() == filter, context + ": Frequency Filter controls");

            struct Item { juce::Component* c; juce::Rectangle<int> group; };
            std::vector<Item> items;
            if (tone)
                items = { { &ed->getLowSwitch(), ed->getLowGroup() }, { &ed->getLowBoostKnob(), ed->getLowGroup() }, { &ed->getLowCutKnob(), ed->getLowGroup() },
                          { &ed->getHighBoostSwitch(), ed->getHighBoostGroup() }, { &ed->getHighBoostKnob(), ed->getHighBoostGroup() }, { &ed->getBandwidthKnob(), ed->getHighBoostGroup() },
                          { &ed->getHighCutSwitch(), ed->getHighCutGroup() }, { &ed->getHighCutKnob(), ed->getHighCutGroup() } };
            else if (mid)
                items = { { &ed->getMidLowSwitch(), ed->getMidLowGroup() }, { &ed->getMidLowKnob(), ed->getMidLowGroup() },
                          { &ed->getMidDipSwitch(), ed->getMidDipGroup() }, { &ed->getMidDipKnob(), ed->getMidDipGroup() },
                          { &ed->getMidHighSwitch(), ed->getMidHighGroup() }, { &ed->getMidHighKnob(), ed->getMidHighGroup() } };
            else
                items = { { &ed->getHighPassKnob(), ed->getHighPassGroup() }, { &ed->getLowPassKnob(), ed->getLowPassGroup() } };

            const juce::Rectangle<int> design (0, 0, L::designWidth, L::contentHeight);
            for (const auto& it : items)
            {
                expect (it.group.contains (it.c->getBounds()), context + ": a control stays inside its group: " + it.c->getTitle());
                expect (design.contains (it.c->getBounds()), context + ": inside the editor");
                expect (it.c->getY() >= ed->getCurveBounds().getBottom(), context + ": below the graph");
                expect (it.c->getRight() < ed->getMeterBounds().getX(), context + ": left of the meter");
                for (const auto& other : items)
                    if (other.c != it.c)
                        expect (! it.c->getBounds().intersects (other.c->getBounds()), context + ": no overlap between " + it.c->getTitle() + " and " + other.c->getTitle());
            }
            expect (ed->getCurveBounds().getBottom() < items.front().group.getY(), context + ": the graph is above the groups");
            expect (ed->getMeterBounds().getRight() <= L::designWidth - 16 && ed->getMeterBounds().getBottom() <= L::contentHeight, context + ": the meter stays inside");
            expect (ed->getDiagnosticsBounds().getY() >= L::contentHeight, context + ": the Processing Load strip is below everything");
            expect (ed->getBypassButton().isVisible() && ed->getPresetBox().isVisible() && ed->getUndoButton().isVisible(), context + ": the title bar is intact");
            expectEquals (ed->getWidth(), width);
            expectEquals (ed->getHeight(), L::heightFor (width));
        }

        beginTest ("The Mid Shaper's two-row switches show every frequency, one choice lit, and a press is one choice");
        {
            SongsmithPassiveEQProcessor p;
            setParam (p, Peq::modeId, 1.0f);
            auto ed = make (p, L::defaultWidth);
            auto& dip = ed->getMidDipSwitch();
            expectEquals (dip.getNumButtons(), 11);   // audio-plugins#397: the MEQ-5's eleven dip positions
            expectEquals (dip.getRows(), 2);
            expectEquals (dip.getButton (0).getButtonText(), juce::String ("200 Hz"));
            expectEquals (dip.getButton (5).getButtonText(), juce::String ("1.5 kHz"));
            expectEquals (dip.getButton (8).getButtonText(), juce::String ("4 kHz"));
            expectEquals (dip.getButton (10).getButtonText(), juce::String ("7 kHz"));
            expect (dip.getButton (10).getY() > dip.getButton (0).getY(), "the second row is below the first");
            dip.getButton (7).onClick();
            expectEquals (getParam (p, Peq::midDipFrequencyId), 7.0f);
            expect (dip.getButton (7).getToggleState() && ! dip.getButton (4).getToggleState(), "the chosen one is lit");

        }

        beginTest ("audio-plugins#401: the Frequency Filter's frequencies are stepped knobs: every position, Off included, printed and clickable, nothing in between");
        for (int width : { L::minWidth, L::defaultWidth, L::maxWidth })
        {
            SongsmithPassiveEQProcessor p;
            setParam (p, Peq::modeId, 2.0f);
            auto f = make (p, width);
            const auto context = "at " + juce::String (width) + " px";
            struct K { PeqSteppedKnob* knob; const char* id; juce::StringArray names; juce::Rectangle<int> group; };
            const K knobs[] = { { &f->getHighPassKnob(), Peq::highPassFrequencyId, Peq::frequencyNamesWithOff (SongsmithPassive::highPassFrequencies), f->getHighPassGroup() },
                                { &f->getLowPassKnob(), Peq::lowPassFrequencyId, Peq::frequencyNamesWithOff (SongsmithPassive::lowPassFrequencies), f->getLowPassGroup() } };
            for (const auto& k : knobs)
            {
                auto& knob = *k.knob;
                const auto name = knob.slider.getTitle() + " " + context;
                expectEquals (knob.getNumSteps(), 11, name + ": the HLF-3C's eleven positions (audio-plugins#397)");
                expectEquals (k.names[0], juce::String ("Off"), name + ": Off is kept");
                expectEquals (knob.slider.getInterval(), 1.0, name + ": positions only, no continuous frequency");
                expectEquals (knob.slider.getMaximum(), 10.0, name);
                expect (k.group.contains (knob.getBounds()), name + ": inside its group");

                // Each printed position: inside the knob's area, clear of every other one and of the knob itself; clicking it chooses it.
                for (int i = 0; i < knob.getNumSteps(); ++i)
                {
                    const auto r = knob.getStepBounds (i);
                    expect (knob.getLocalBounds().toFloat().contains (r), name + ": position " + juce::String (i) + " is inside the control");
                    {   // clear of the knob's round face: the label's nearest point is outside its circle
                        const auto sb = knob.slider.getBounds().toFloat();
                        const auto c = sb.getCentre();
                        const juce::Point<float> nearest (juce::jlimit (r.getX(), r.getRight(), c.x), juce::jlimit (r.getY(), r.getBottom(), c.y));
                        expect (nearest.getDistanceFrom (c) > sb.getWidth() * 0.5f + 2.0f, name + ": printed clear of the knob");
                    }
                    for (int j = i + 1; j < knob.getNumSteps(); ++j)
                        expect (! r.intersects (knob.getStepBounds (j)), name + ": positions " + juce::String (i) + " and " + juce::String (j) + " do not overlap");
                }
                for (int i = 0; i < knob.getNumSteps(); ++i)
                {
                    knob.clickStep (i);
                    expectEquals (getParam (p, k.id), (float) i, name + ": clicking position " + juce::String (i) + " chooses it");
                    expectEquals (knob.getSelected(), i, name);
                    expectEquals ((int) knob.slider.getValue(), i, name + ": the knob points at it");
                    expectEquals (knob.getValueText(), k.names[i], name + ": and shows its name");
                    expectEquals (knob.slider.getTextFromValue (knob.slider.getValue()), k.names[i], name + ": a screen reader hears the frequency");
                }
                // Turning the knob lands on a position only.
                knob.slider.setValue (4.4, juce::sendNotificationSync);
                expectEquals (getParam (p, k.id), 4.0f, name + ": turning snaps to a position");
                // Automation and presets move the knob.
                setParam (p, k.id, 7.0f);
                expectEquals (knob.getSelected(), 7, name + ": automation moves it");
            }
            // One click is one Undo step.
            p.history.clear();
            f->getLowPassKnob().clickStep (3);
            expectEquals (getParam (p, Peq::lowPassFrequencyId), 3.0f);
            expect (p.history.canUndo(), "a click can be undone");
            p.history.undo();
            expectEquals (getParam (p, Peq::lowPassFrequencyId), 7.0f, "Undo goes back to the position before the click");
        }

        beginTest ("The response display is the engine's own response in every mode and follows the settings");
        {
            SongsmithPassiveEQProcessor p;
            auto ed = make (p, L::defaultWidth);
            auto check = [&] (const juce::String& context)
            {
                ed->refreshCurve();
                SongsmithPassive::Engine e;
                e.prepare (48000.0);
                e.setParams (p.getEngineParams());
                for (double hz : { 25.0, 60.0, 250.0, 1000.0, 3000.0, 9000.0, 18000.0 })
                    expectWithinAbsoluteError (ed->getCurve().responseDb ((float) hz), e.responseDb (hz), 1.0e-3f, context + " at " + juce::String (hz) + " Hz");
            };
            setParam (p, Peq::lowBoostId, 8.0f);
            check ("Tone Shaper");
            expectGreaterThan (ed->getCurve().responseDb (60.0f), 3.0f);
            setParam (p, Peq::modeId, 1.0f);
            setParam (p, Peq::midDipId, 7.0f);
            check ("Mid Shaper");
            expectLessThan (ed->getCurve().responseDb (1000.0f), -4.0f, "the dip shows");
            expectLessThan (std::abs (ed->getCurve().responseDb (60.0f)), 0.5f, "and the Tone Shaper's boost is not drawn");
            setParam (p, Peq::modeId, 2.0f);
            setParam (p, Peq::highPassFrequencyId, 4.0f);
            check ("Frequency Filter");
            expectLessThan (ed->getCurve().responseDb (30.0f), -10.0f, "the filter's cut shows");
            setParam (p, Peq::bypassId, 0.0f);
        }

        beginTest ("Plain words in every mode: every text, parameter name and tooltip, and every label fits");
        for (int mode = 0; mode < 3; ++mode)
        for (int width : { L::defaultWidth, L::minWidth })
        {
            SongsmithPassiveEQProcessor p;
            setParam (p, Peq::modeId, (float) mode);
            auto ed = make (p, width);
            const auto context = "Passive EQ mode " + juce::String (mode) + " at " + juce::String (width) + " px";
            juce::StringArray texts;
            Songsmith::UI::Wording::collect (*ed, texts);
            for (auto* prm : p.getParameters())
                texts.add (prm->getName (100));
            for (auto& pr : Peq::Presets::factory())
            {
                texts.add (pr.name);
                texts.add (pr.hint);
            }
            Songsmith::UI::Wording::expectPlainWords (*this, texts, context);
            for (auto* t : { "EQ Mode", "Bypass", "Undo", "Redo" })
                expect (texts.contains (t), context + ": shows \"" + juce::String (t) + "\"");
            Songsmith::UI::Wording::expectTextFits (*this, *ed, ed->getLookAndFeel(), context);
        }

        beginTest ("The names say what they do: starting points are named for their use, and no mode name is a hardware model");
        {
            for (const auto& f : Peq::Presets::factory())
            {
                const juce::String name (f.name);
                expect (! name.containsIgnoreCase ("EQP") && ! name.containsIgnoreCase ("MEQ") && ! name.containsIgnoreCase ("HLF") && ! name.containsIgnoreCase ("Pultec"),
                        name + " is named for what it is used for");
                expect (! juce::String (f.hint).containsIgnoreCase ("Pultec") && ! juce::String (f.hint).containsIgnoreCase ("Gilder"), name + " has a cue that stands on its own");
            }
            for (const auto& mode : Peq::modeNames())
                expect (! mode.containsIgnoreCase ("Pultec") && ! mode.contains ("-"), mode + " is a Songsmith name");
        }
    }
};

static PassiveEQModePluginTests passiveEQModePluginTests;
static PassiveEQModeEditorTests passiveEQModeEditorTests;
