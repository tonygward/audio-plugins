#include "DeskPresets.h"
#include "DeskParams.h"

namespace Desk
{
    namespace
    {
        juce::File& folderRootOverride()
        {
            static juce::File root;
            return root;
        }
    }

    const std::vector<const char*>& Presets::presetParameterIds()
    {
        static const std::vector<const char*> ids {
            inputTrimId, outputTrimId, driveId, highPassId, lowPassId,
            eqOnId, lfFreqId, lfGainId, lfBellId, lmfFreqId, lmfGainId, lmfQId, hmfFreqId, hmfGainId, hmfQId, hfFreqId, hfGainId, hfBellId,
            dynamicsOnId, afterEqId, compThresholdId, compRatioId, compFastAttackId, compReleaseId, compKneeId, compMakeupId,
            gateOnId, gateExpanderId, gateThresholdId, gateRangeId, gateFastAttackId, gateReleaseId };
        return ids;
    }

    // Starting points named for what they are used for. They are Songsmith starting points, not copies of anyone's settings, and
    // they have not been compared with a real console: they are sensible places to begin and then adjust by ear. Whatever a preset
    // does not list is left at its plain setting, so each one starts from a strip that changes nothing.
    const std::vector<FactoryPreset>& Presets::factory()
    {
        static const std::vector<FactoryPreset> presets {
            // audio-plugins#440: the High-Mid boost is gone (it was +2.5 dB at 4 kHz, where a voice is often cut; even a lift at 6.5 kHz reaches back
            // into 2.5 to 4.5 kHz by about 1 dB), keeping the 12 kHz air; 4:1 and a 0.1 s release (were 3:1 and 0.2 s). Make-up Gain is re-matched.
            { "Lead Vocal Presence and Control",
              "Removes low rumble, takes a little boxiness out of the middle and adds some air, without lifting the middle of the top where voices are often harsh. The Gain Reduction meter should move several decibels on the loudest words.",
              { { highPassId, 90.0f }, { lmfFreqId, 300.0f }, { lmfGainId, -2.0f },
                { hfFreqId, 12000.0f }, { hfGainId, 2.0f },
                { compThresholdId, -18.0f }, { compRatioId, 4.0f }, { compReleaseId, 0.1f }, { compMakeupId, 4.0f } } },
            { "Kick Drum Punch",
              "Adds weight low down, clears some boxiness and lets the first hit through before the compressor acts. If it sounds thin, turn Low Gain up or raise the Compressor Threshold.",
              { { highPassId, 30.0f }, { lfFreqId, 60.0f }, { lfGainId, 4.0f }, { lfBellId, 1.0f },
                { lmfFreqId, 400.0f }, { lmfGainId, -4.0f }, { lmfQId, 1.5f }, { hmfFreqId, 3500.0f }, { hmfGainId, 3.0f },
                { compThresholdId, -15.0f }, { compRatioId, 4.0f }, { compReleaseId, 0.1f }, { compMakeupId, 2.0f } } },
            { "Snare Crack and Control",
              "Brings out the crack and keeps the ring between hits down. Raise the Gate Threshold if the snare is cut off, and lower it if other drums leak through.",
              { { highPassId, 80.0f }, { lfFreqId, 200.0f }, { lfGainId, 2.0f }, { hmfFreqId, 5000.0f }, { hmfGainId, 3.0f },
                { hfFreqId, 10000.0f }, { hfGainId, 2.0f },
                { compThresholdId, -14.0f }, { compRatioId, 4.0f }, { compReleaseId, 0.15f }, { compMakeupId, 2.0f },
                { gateOnId, 1.0f }, { gateThresholdId, -40.0f }, { gateRangeId, 20.0f }, { gateFastAttackId, 1.0f }, { gateReleaseId, 0.2f } } },
            // audio-plugins#440: the 8 kHz low-pass is gone (it took off the upper harmonics that help a bass be heard on small speakers) and
            // the release is 0.1 s (was 0.3 s).
            { "Bass Guitar Solid Low End",
              "Firms up the low notes, adds a little warmth and keeps the level even. The top end is left open so the bass can still be heard on small speakers. Listen for the notes sounding evenly loud from the lowest string to the highest.",
              { { highPassId, 35.0f }, { driveId, 0.2f }, { lfFreqId, 80.0f }, { lfGainId, 3.0f }, { lmfFreqId, 800.0f }, { lmfGainId, 2.0f }, { lmfQId, 1.2f },
                { compThresholdId, -20.0f }, { compRatioId, 4.0f }, { compReleaseId, 0.1f }, { compMakeupId, 4.0f } } },
            // audio-plugins#440: high-pass 50 Hz (was 80), Low-Mid at 200 Hz, the band's lowest (was 250), and gentle always-on compression, 1.3:1 at
            // 0.1 s with a low threshold (was 2:1 at 0.4 s), as Backing Vocals Smooth and Airy does.
            { "Acoustic Guitar Clarity",
              "Takes some boom out of the body of the guitar and brightens the strings a little, with very gentle compression that is always working a little. Use the High Gain control to taste.",
              { { highPassId, 50.0f }, { lmfFreqId, 200.0f }, { lmfGainId, -2.5f }, { hfFreqId, 10000.0f }, { hfGainId, 2.5f },
                { compThresholdId, -34.0f }, { compRatioId, 1.3f }, { compReleaseId, 0.1f }, { compMakeupId, 4.0f } } },
            { "Drum Room Cleanup",
              "Turns the room microphone down gently between hits, and trims the rumble and hiss at either end. Listen to the tails of the cymbals, and lower the Range if they are cut short.",
              { { highPassId, 60.0f }, { lowPassId, 12000.0f },
                { gateOnId, 1.0f }, { gateExpanderId, 1.0f }, { gateThresholdId, -45.0f }, { gateRangeId, 12.0f },
                { gateFastAttackId, 1.0f }, { gateReleaseId, 0.4f } } },
            { "Mix Bus Gentle Glue",
              "A very light squeeze that helps a whole mix sit together. The Gain Reduction meter should barely move. If it never moves, nothing is being changed.",
              { { afterEqId, 1.0f }, { hfFreqId, 12000.0f }, { hfGainId, 1.0f },
                { compThresholdId, -14.0f }, { compRatioId, 2.0f }, { compReleaseId, 0.1f }, { compMakeupId, 2.0f } } },   // audio-plugins#440: release 0.1 s (was 0.3 s)
            { "Warm Saturation",
              "Adds a soft, warm edge by gently rounding off the peaks. Compare with Bypass at the same listening level, and turn Drive down if it sounds fuzzy.",
              { { driveId, 0.45f }, { lowPassId, 16000.0f }, { lfFreqId, 100.0f }, { lfGainId, 1.5f } } },
            // audio-plugins#402: appended, so the eight above keep their places. Sources and interpretation: docs/presets.md.
            { "Backing Vocals Smooth and Airy",
              "Takes the low end and some boxiness out of a group of backing vocals, lifts the top so they sit behind the lead, and levels them very gently. "
              "The Gain Reduction meter should move a little most of the time. If they sound thin, turn Low Gain up.",
              { { highPassId, 90.0f }, { lfFreqId, 200.0f }, { lfGainId, -4.0f }, { lmfFreqId, 500.0f }, { lmfGainId, -3.0f }, { lmfQId, 0.8f },
                { hfFreqId, 8000.0f }, { hfGainId, 2.5f },
                { compThresholdId, -34.0f }, { compRatioId, 1.3f }, { compReleaseId, 0.1f }, { compMakeupId, 2.0f } } },
            { "Electric Guitar Clarity",
              "Clears the rumble under an electric guitar, takes a little mud out around 200 Hz and softens a too-bright upper middle. "
              "Listen for the guitar sounding warmer and less harsh. If it loses its bite, turn High-Mid Gain back up.",
              { { highPassId, 80.0f }, { lmfFreqId, 200.0f }, { lmfGainId, -2.5f }, { lmfQId, 1.2f }, { hmfFreqId, 2500.0f }, { hmfGainId, -2.0f }, { hmfQId, 0.9f } } },
            { "Bass Guitar Grit and Presence",
              "A little grit and a lift in the upper middle so the bass can be heard on small speakers, with the boxy middle taken down and the notes kept even. "
              "Compare with Bypass at the same level. If it sounds fuzzy, turn Drive down.",
              { { highPassId, 30.0f }, { driveId, 0.35f }, { lmfFreqId, 250.0f }, { lmfGainId, -2.0f }, { lmfQId, 1.2f },
                { hmfFreqId, 1500.0f }, { hmfGainId, 2.5f }, { hmfQId, 1.0f },
                { compThresholdId, -20.0f }, { compRatioId, 4.0f }, { compReleaseId, 0.1f }, { compMakeupId, 3.0f } } },
        };
        return presets;
    }


    std::vector<Songsmith::UI::PresetMenu::Group> Presets::menuGroups()
    {
        return { { "Drums", { 1, 2, 5 } },
                 { "Bass", { 3, 10 } },
                 { "Guitars", { 4, 9 } },
                 { "Vocals", { 0, 8 } },
                 { "Mix Bus and Mastering", { 6 } },
                 { "Effects", { 7 } } };
    }

    juce::File Presets::getDefaultUserFolder()
    {
        const auto base = folderRootOverride() != juce::File()
                              ? folderRootOverride()
                              : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
        return base.getChildFile ("Songsmith Studio").getChildFile (JucePlugin_Name).getChildFile ("Presets");
    }

    void Presets::setDefaultFolderRootForTesting (const juce::File& root)
    {
        folderRootOverride() = root;
    }

    juce::Array<juce::File> Presets::getUserPresetFiles() const
    {
        auto files = userFolder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
        files.sort();
        return files;
    }

    void Presets::setParam (const char* id, float plainValue)
    {
        auto* p = apvts.getParameter (id);
        const float v = p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (plainValue));
        if (std::abs (p->getValue() - v) < 1.0e-7f)
            return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (v);
        p->endChangeGesture();
    }

    void Presets::loadFactory (int index)
    {
        const auto& list = factory();
        if (index < 0 || index >= (int) list.size())
            return;
        const auto& f = list[(size_t) index];

        // Start from the plain strip, then apply what the starting point lists.
        for (auto* id : presetParameterIds())
        {
            auto* p = apvts.getParameter (id);
            const float def = p->convertFrom0to1 (p->getDefaultValue());
            float value = def;
            for (const auto& s : f.settings)
                if (juce::String (s.first) == id)
                    value = s.second;
            setParam (id, value);
        }
        currentName = f.name;
        currentHint = f.hint;
    }

    bool Presets::loadFile (const juce::File& file, juce::String& error)
    {
        if (! file.existsAsFile() || file.getSize() > 1024 * 1024)
        {
            error = "\"" + file.getFileName() + "\" isn't a " + JucePlugin_Name + " preset.";
            return false;
        }
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr || ! xml->hasTagName (rootTag))
        {
            error = "\"" + file.getFileName() + "\" isn't a " + JucePlugin_Name + " preset.";
            return false;
        }
        // Missing values load as defaults, like an old session; out-of-range values are clamped. A file from before
        // audio-plugins#397 (version 1) has Attack times instead of Fast Attack: 2 ms or less becomes Fast Attack on.
        const bool before397 = xml->getIntAttribute ("version", 1) < 2;
        for (auto* id : presetParameterIds())
        {
            auto* p = apvts.getParameter (id);
            const float def = p->convertFrom0to1 (p->getDefaultValue());
            double v = xml->getDoubleAttribute (id, def);
            if (before397 && juce::String (id) == compFastAttackId && xml->hasAttribute (compAttackId))
                v = fastAttackFromRetired ((float) xml->getDoubleAttribute (compAttackId, defaultCompAttackMs)) ? 1.0 : 0.0;
            if (before397 && juce::String (id) == gateFastAttackId && xml->hasAttribute (gateAttackId))
                v = fastAttackFromRetired ((float) xml->getDoubleAttribute (gateAttackId, defaultGateAttackMs)) ? 1.0 : 0.0;
            setParam (id, std::isfinite (v) ? (float) v : def);
        }
        currentName = file.getFileNameWithoutExtension();
        currentHint = {};
        return true;
    }

    bool Presets::isFactoryName (const juce::String& name)
    {
        const auto clean = juce::File::createLegalFileName (name.trim());
        for (const auto& f : factory())
            if (clean.equalsIgnoreCase (f.name))
                return true;
        return false;
    }

    bool Presets::userPresetExists (const juce::String& name) const
    {
        const auto clean = juce::File::createLegalFileName (name.trim());
        return clean.isNotEmpty() && userFolder.getChildFile (clean + fileExtension).existsAsFile();
    }

    bool Presets::saveAs (const juce::String& name, juce::String& error)
    {
        const auto clean = juce::File::createLegalFileName (name.trim());
        if (clean.isEmpty())
        {
            error = "Please type a name for the preset.";
            return false;
        }
        if (isFactoryName (clean))
        {
            error = "\"" + clean + "\" is a starting point, and starting points can't be changed. Please choose a different name.";
            return false;
        }
        if (! userFolder.createDirectory())
        {
            error = "Couldn't create the presets folder: " + userFolder.getFullPathName();
            return false;
        }

        juce::XmlElement xml (rootTag);
        xml.setAttribute ("version", 2);   // 2: audio-plugins#397, Fast Attack in place of the Attack times
        for (auto* id : presetParameterIds())
            xml.setAttribute (id, (double) apvts.getRawParameterValue (id)->load());

        const auto file = userFolder.getChildFile (clean + fileExtension);
        if (! xml.writeTo (file))
        {
            error = "Couldn't write " + file.getFullPathName();
            return false;
        }
        currentName = clean;
        currentHint = {};
        return true;
    }
}
