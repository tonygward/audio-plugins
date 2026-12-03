#pragma once

#include <array>
#include <vector>
#include "../../shared/Source/SongsmithPresetMenu.h"

// Factory presets. Loading one sets every sound parameter and leaves Bypass alone. They are starting
// points for a first listen, named for what they are used for. The Acoustic Guitar values follow the
// published idea of very gentle, steady compression (the threshold well down and the ratio doing the work, near 1.3 to 1,
// about 30 ms attack and 50 ms release, about 6 dB of reduction on the test tone); the others are Songsmith starting points, not copies of
// any other person's settings. Sources and the test for each are in compressor/docs/presets.md.
namespace Comp
{
    struct Preset
    {
        const char* name;
        const char* hint;
        float thresholdDb, ratio, attackMs, releaseMs, kneeDb, makeupDb, mixPercent;
        bool autoMakeup;
    };

    inline const std::array<Preset, 9>& getPresets()
    {
        static const std::array<Preset, 9> presets { {
            { "Acoustic Guitar",
              "Gentle, steady smoothing for acoustic guitar. The threshold is low and the very low ratio does the work, so the level is turned down a little all the time instead of only on the loudest notes. Always working a little. If it sounds flat, raise Threshold or lower Ratio towards 1.2:1.",
              -42.0f, 1.3f, 30.0f, 50.0f, 12.0f, 0.0f, 100.0f, true },
            { "Lead Vocal Control",
              "A lighter way to keep a lead vocal even. Raise Threshold if it sounds squashed, lower it if the loud words still jump out. For firmer control, with a quicker attack and release and more Gain Reduction, choose Firm Vocal Control.",
              -24.0f, 3.0f, 8.0f, 120.0f, 9.0f, 0.0f, 100.0f, true },
            { "Drum Bus Glue",
              "Holds a group of drums together at 3:1. A slowish attack lets the first hit of each beat through. Listen for pumping and lengthen Release if the level seems to breathe.",
              -14.0f, 3.0f, 30.0f, 100.0f, 6.0f, 0.0f, 100.0f, true },
            { "Gentle Level Smoothing",
              "A light, all-round setting that evens out small level differences on almost any single track or mix. Often a good place to start.",
              -20.0f, 1.5f, 20.0f, 150.0f, 12.0f, 0.0f, 100.0f, true },

            // audio-plugins#402: appended, so the four above keep their places. Sources, interpretation and tests: compressor/docs/presets.md.
            { "Bass Guitar",
              "Evens out the notes of a bass guitar and gives each one its thump. The slow attack lets the pick or finger through; the quick release lets go before the next note. "
              "Lower Threshold until the loud notes show a few decibels of Gain Reduction. If low notes wobble, lengthen Release.",
              -26.0f, 4.0f, 30.0f, 60.0f, 6.0f, 0.0f, 100.0f, true },
            { "Firm Vocal Control",
              "Firmer control of a lead vocal than Lead Vocal Control, with a quick attack and release so the start of each word is held too. "
              "Lower Threshold until the Gain Reduction meter moves on every phrase; a lot of reduction can be right here. Put any EQ after it. If it sounds squeezed, raise Threshold.",
              -26.0f, 3.5f, 15.0f, 15.0f, 6.0f, 0.0f, 100.0f, true },
            { "Vocal Finishing",
              "The last compressor on a vocal: very gentle and always working, for a final tightness after a firmer compressor. "
              "About 5 dB of Gain Reduction is normal here, yet you should barely hear it working. If you can, raise Threshold.",
              -48.0f, 1.2f, 30.0f, 30.0f, 12.0f, 0.0f, 100.0f, true },
            { "Backing Vocal Smoothing",
              "Gentle, steady smoothing for backing vocals, so the group sits at one level behind the lead. Gain Reduction should move a little all the time. "
              "If the harmonies lose their life, raise Threshold.",
              -32.0f, 1.3f, 30.0f, 50.0f, 12.0f, 0.0f, 100.0f, true },
            { "Electric Guitar Bus Smoothing",
              "Very gentle, always-on compression for clean electric guitars or a guitar group, for a slightly fuller, steadier sound. "
              "Gain Reduction should move a little whenever the guitars play. If the strumming loses its bite, raise Threshold.",
              -34.0f, 1.2f, 30.0f, 30.0f, 12.0f, 0.0f, 100.0f, true },
        } };
        return presets;
    }

    // audio-plugins#402: the preset menu's Starting Points, grouped by use as in Songsmith EQ. A view only: the index is what is stored.
    inline std::vector<Songsmith::UI::PresetMenu::Group> menuGroups()
    {
        return { { "Drums",   { 2 } },
                 { "Bass",    { 4 } },
                 { "Guitars", { 0, 8 } },
                 { "Vocals",  { 1, 5, 6, 7 } },
                 { "Utility", { 3 } } };
    }

    inline bool isFactoryName (const juce::String& name)
    {
        for (const auto& p : getPresets())
            if (name.trim().equalsIgnoreCase (p.name))
                return true;
        return false;
    }
}
