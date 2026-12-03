#include "FETPresets.h"
#include "FETParams.h"

namespace FET
{
    namespace
    {
        juce::File& folderRootOverride()
        {
            static juce::File root;
            return root;
        }
    }

    const char* const Presets::presetParameterIds[] = { ID::input, ID::output, ID::attack, ID::release,
                                                        ID::ratio, ID::allButtons, ID::grOff,
                                                        ID::ratioTwoToOne,     // older preset files lack it and load it Off
                                                        ID::slowAttack };      // ACOMP-10: likewise
    // The model (ACOMP-10) is saved as its stable text ID (`model="revD-blackface"`), not the choice index, and is
    // handled on its own. A file with no model, or one this version does not know, loads the original Rev D Blackface.
    const int Presets::numPresetParameters = (int) std::size (presetParameterIds);
    // Ignore Below (ACOMP-16) is handled on its own: files hold `ignoreBelowHz`; files saved before it hold only the
    // legacy six-step `detectorLowCut`, which maps to the exact same cutoff.

    namespace
    {
        int legacyIndexForHz (float hz) noexcept
        {
            for (int i = 0; i < numLowCutSteps; ++i)
                if (lowCutHz[i] == hz)
                    return i;
            return 0;   // not one of the six: the legacy value stays Off (the file's `ignoreBelowHz` is what counts)
        }
    }

    void Presets::setIgnoreBelow (float hz)
    {
        hz = ignoreBelowSnap (hz);
        setParam (ID::detectorLowCut, (float) legacyIndexForHz (hz));   // keeps the hidden legacy value in step
        setParam (ID::ignoreBelowHz, hz);
    }

    // Conservative starting points. Output is set so a -18 dBFS RMS signal comes out at about
    // the level it went in (tested), so switching the plugin in and out compares tone, not
    // loudness. The control directions follow the UA manual: Input sets the amount of
    // compression into a fixed threshold, Attack and Release get faster clockwise, Output only
    // matches the level (UM pp. 8-9, p. 20).
    const std::vector<FactoryPreset>& Presets::factory()
    {
        static const std::vector<FactoryPreset> presets {
            // audio-plugins#438: Release 6 (about 84 ms, was 5, about 140 ms), as the vocal sources release faster; Output re-matched.
            { "Lead Vocal Control", 1.0f, 3.9f, 3.0f, 6.0f, 0, false,
              "4:1 with a quick release, about 3-5 dB on loud lines. Raise Input for more control; turn Attack down (counter-clockwise) if consonants dull.", 0 },
            // audio-plugins#438: settings kept; the tooltip now says this is the firm option, because 4:1 can sound obvious on acoustic guitar.
            { "Acoustic Guitar", 2.0f, 3.3f, 2.0f, 6.0f, 0, false,
              "The firm option: 4:1 with a slower attack so each pick comes through. At this ratio compression can sound obvious on acoustic guitar, so for a gentler result try the Songsmith Compressor's or the Optical Leveller's Acoustic Guitar starting point. Lower Input if you can hear it working.", 0 },
            // audio-plugins#438: 4:1 (was 8:1), Attack 1 (the slowest, about 0.8 ms) and Release 6 (about 84 ms, was about 390 ms); Input and Output re-matched.
            { "Bass Guitar", 1.0f, 3.7f, 1.0f, 6.0f, 0, false,
              "4:1 with the slowest attack this compressor has, so the start of each note comes through, and a quick release so each note lets go before the next. This compressor cannot attack as slowly as bass usually likes, so the very start of a note is still caught a little. Each note should come out even; if it sounds dull, lower Input.", 0 },
            { "Drum Room", 6.0f, 1.4f, 2.0f, 7.0f, 1, false,
              "8:1, slow attack, fastest release: hits punch through and the room swells between them. For more, try All Buttons.", 0 },
            // audio-plugins#402: appended, so the four above keep their places. Sources and interpretation: docs/presets.md.
            // The first of two compressors on a vocal: 12:1, fast attack and release, shaving only the loudest 2-3 dB.
            { "Vocal Peaks Before Levelling", 0.0f, 2.0f, 6.0f, 6.0f, 2, false,
              "12:1 with a fast attack and release, catching only the loudest words, about 2-3 dB. Follow it with a slower leveller, such as the Optical Leveller's Second-Stage Vocal Levelling.", 0 },
            // A kick drum: the slowest attack this compressor has lets the hit through; a slow release turns down the ring after it.
            { "Kick Drum Ring Control", 4.0f, 3.1f, 1.0f, 2.0f, 0, false,
              "4:1, slowest attack so the beater comes through, slow release to turn down the boom that rings on after each hit. Shorten Release if the next hit sounds held back.", 0 },
            // Acoustic Guitar Smoothing (Lindell-inspired, model 3) is PENDING: the tutorial settings could not be verified.
            // See docs/models.md "Acoustic Guitar Smoothing". Do not add it until they are.
        };
        return presets;
    }


    std::vector<Songsmith::UI::PresetMenu::Group> Presets::menuGroups()
    {
        return { { "Drums", { 3, 5 } },
                 { "Bass", { 2 } },
                 { "Guitars", { 1 } },
                 { "Vocals", { 0, 4 } } };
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
        setParam (ID::model, (float) juce::jlimit (0, numModels - 1, f.model));
        setParam (ID::slowAttack, 0.0f);
        setParam (ID::input, f.input);
        setParam (ID::output, f.output);
        setParam (ID::attack, f.attack);
        setParam (ID::release, f.release);
        setParam (ID::ratio, (float) f.ratio);
        setParam (ID::allButtons, f.allButtons ? 1.0f : 0.0f);
        setParam (ID::grOff, 0.0f);
        setParam (ID::ratioTwoToOne, 0.0f);
        setIgnoreBelow (ignoreBelowDefaultHz);   // starting points leave the detector hearing everything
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
        // Model first, so the rest loads into the right voicing. No model (an older file) = the original Rev D Blackface.
        {
            const int m = modelIndexFromId (xml->getStringAttribute (ID::model).toRawUTF8());
            setParam (ID::model, (float) (m < 0 ? modelDefault : m));
        }
        // Missing values load as defaults, like an old session; out-of-range values are clamped.
        for (int i = 0; i < numPresetParameters; ++i)
        {
            const char* id = presetParameterIds[i];
            auto* p = apvts.getParameter (id);
            const float def = p->convertFrom0to1 (p->getDefaultValue());
            setParam (id, (float) xml->getDoubleAttribute (id, def));
        }
        if (xml->hasAttribute (ID::ignoreBelowHz))
            setIgnoreBelow ((float) xml->getDoubleAttribute (ID::ignoreBelowHz, ignoreBelowDefaultHz));
        else   // saved before ACOMP-16: the six-step choice index; a missing value means Off
            setIgnoreBelow (ignoreBelowFromLegacyIndex (xml->getIntAttribute (ID::detectorLowCut, lowCutDefault)));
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
        // SUI-19: the spellings used before the labels became Title Case stay protected.
        for (const char* old : { "Lead vocal", "Acoustic guitar", "Bass", "Drum room" })
            if (clean.equalsIgnoreCase (old))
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
        xml.setAttribute ("version", 1);
        xml.setAttribute (ID::model, modelIds[juce::jlimit (0, numModels - 1, (int) (apvts.getRawParameterValue (ID::model)->load() + 0.5f))]);
        for (int i = 0; i < numPresetParameters; ++i)
            xml.setAttribute (presetParameterIds[i], (double) apvts.getRawParameterValue (presetParameterIds[i])->load());
        const float hz = ignoreBelowSnap (apvts.getRawParameterValue (ID::ignoreBelowHz)->load());
        xml.setAttribute (ID::ignoreBelowHz, (double) hz);
        xml.setAttribute (ID::detectorLowCut, legacyIndexForHz (hz));   // for older versions of the plugin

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
