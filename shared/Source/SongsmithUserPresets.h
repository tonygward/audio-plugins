#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <functional>
#include <vector>

// audio-plugins#402: user presets for a plugin that had none (Songsmith Compressor, Songsmith Maximiser), working as the other plugins'
// do: one ".sspreset" XML file per preset in Songsmith Studio/<plugin name>/Presets, a name check that refuses a starting point's name,
// the editor asking before it replaces a file, a size limit when loading, and every value set as one host gesture each.
//
// A preset stores the plugin's sound settings only (the IDs given), never Bypass, Dither, Oversampling or the window size.
namespace Songsmith
{
    class UserPresets
    {
    public:
        static constexpr const char* fileExtension = ".sspreset";

        UserPresets (juce::AudioProcessorValueTreeState& state, std::vector<juce::String> parameterIds, juce::String rootTag,
                     std::function<bool (const juce::String&)> isFactoryName)
            : apvts (state), ids (std::move (parameterIds)), tag (std::move (rootTag)), factoryName (std::move (isFactoryName)),
              userFolder (getDefaultUserFolder())
        {
        }

        static juce::File getDefaultUserFolder()
        {
            const auto base = folderRootOverride() != juce::File() ? folderRootOverride()
                                                                    : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
            return base.getChildFile ("Songsmith Studio").getChildFile (JucePlugin_Name).getChildFile ("Presets");
        }

        // Tests point every new instance at a temporary folder.
        static void setDefaultFolderRootForTesting (const juce::File& root) { folderRootOverride() = root; }

        juce::File getUserFolder() const { return userFolder; }

        juce::Array<juce::File> getUserPresetFiles() const
        {
            auto files = userFolder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
            files.sort();
            return files;
        }

        bool userPresetExists (const juce::String& name) const
        {
            const auto clean = juce::File::createLegalFileName (name.trim());
            return clean.isNotEmpty() && userFolder.getChildFile (clean + fileExtension).existsAsFile();
        }

        // Writes the current settings. Replaces a file of the same name (the editor asks first); refuses a starting point's name.
        bool saveAs (const juce::String& name, juce::String& error)
        {
            const auto clean = juce::File::createLegalFileName (name.trim());
            if (clean.isEmpty())
            {
                error = "Please type a name for the preset.";
                return false;
            }
            if (factoryName && factoryName (clean))
            {
                error = "\"" + clean + "\" is a starting point, and starting points can't be changed. Please choose a different name.";
                return false;
            }
            if (! userFolder.createDirectory())
            {
                error = "Couldn't create the presets folder: " + userFolder.getFullPathName();
                return false;
            }
            juce::XmlElement xml (tag);
            xml.setAttribute ("version", 1);
            for (const auto& id : ids)
                if (auto* v = apvts.getRawParameterValue (id))
                    xml.setAttribute (id, (double) v->load());
            const auto file = userFolder.getChildFile (clean + fileExtension);
            if (! xml.writeTo (file))
            {
                error = "Couldn't save the preset to " + file.getFullPathName();
                return false;
            }
            currentName = clean;
            currentHint = {};
            return true;
        }

        // Loads a user preset. Missing values load as their defaults, out-of-range ones are held at the nearest end.
        bool loadFile (const juce::File& file, juce::String& error)
        {
            if (! file.existsAsFile() || file.getSize() > 1024 * 1024)
            {
                error = "\"" + file.getFileName() + "\" isn't a " + juce::String (JucePlugin_Name) + " preset.";
                return false;
            }
            auto xml = juce::XmlDocument::parse (file);
            if (xml == nullptr || ! xml->hasTagName (tag))
            {
                error = "\"" + file.getFileName() + "\" isn't a " + juce::String (JucePlugin_Name) + " preset.";
                return false;
            }
            for (const auto& id : ids)
                if (auto* p = apvts.getParameter (id))
                {
                    const float def = p->convertFrom0to1 (p->getDefaultValue());
                    const double v = xml->getDoubleAttribute (id, def);
                    setParam (*p, std::isfinite (v) ? (float) v : def);
                }
            currentName = file.getFileNameWithoutExtension();
            currentHint = {};
            return true;
        }

        juce::String currentName, currentHint;

    private:
        static void setParam (juce::RangedAudioParameter& p, float plainValue)
        {
            const float v = p.convertTo0to1 (p.getNormalisableRange().snapToLegalValue (plainValue));
            if (std::abs (p.getValue() - v) < 1.0e-7f)
                return;
            p.beginChangeGesture();
            p.setValueNotifyingHost (v);
            p.endChangeGesture();
        }

        static juce::File& folderRootOverride()
        {
            static juce::File root;
            return root;
        }

        juce::AudioProcessorValueTreeState& apvts;
        std::vector<juce::String> ids;
        juce::String tag;
        std::function<bool (const juce::String&)> factoryName;
        juce::File userFolder;
    };
}
