#pragma once

#include <array>
#include <vector>
#include "../../shared/Source/SongsmithPresetMenu.h"

// Factory starting points (step 05). Deliberately conservative: a few dB of gain at most, a
// -1 dB ceiling (true peak where the result leaves the DAW), and dither always off, since it
// belongs only on the very last 16-bit export. Loading one sets these parameters and leaves
// Bypass and Link alone.
namespace Max
{
    struct StartingPoint
    {
        const char* name;
        const char* hint;
        float thresholdDb, ceilingDb, releaseMs;
        int peakMode;       // 0 sample peak, 1 true peak
        bool autoRelease;
        int dither;         // always 0 (off)
    };

    inline const std::array<StartingPoint, 4>& getStartingPoints()
    {
        static const std::array<StartingPoint, 4> points { {
            { "Mix Bus",
              "A safety net on the mix bus: +0.5 dB, catches the odd peak at -1 dBFS. Sample peak, so it uses little processing power.",
              -1.5f, -1.0f, 10.0f, 0, true, 0 },
            { "Demo Loudness",
              "Louder demos and reference bounces: +5 dB into a -1 dBTP ceiling, auto release. Listen for pumping on dense mixes.",
              -6.0f, -1.0f, 3.0f, 1, true, 0 },
            { "Final Export",
              "The last stage before export: +2 dB into -1 dBTP with a 5 ms release (the L1 manual's 3-7 ms mastering range). Turn Dither to 16-bit only for a 16-bit file.",
              -3.0f, -1.0f, 5.0f, 1, false, 0 },
            // audio-plugins#402: appended, so the three above keep their places. Sources and interpretation: shared/docs/starting-points-402.md.
            { "Dynamic Song Mastering",
              "Mastering a song that should keep its dynamics: +3 dB into a -1 dBTP ceiling with a longer 100 ms release, so the limiter rides the loud hits rather than every beat. "
              "Around 4 dB of Gain Reduction on the big hits is fine; if it reaches 8 dB, raise Threshold towards 0 dB.",
              -4.0f, -1.0f, 100.0f, 1, false, 0 },
        } };
        return points;
    }

    // audio-plugins#402: the preset menu's Starting Points, grouped by use as in Songsmith EQ. A view only: the index is what is stored.
    inline std::vector<Songsmith::UI::PresetMenu::Group> menuGroups()
    {
        return { { "Mix Bus and Mastering", { 0, 1, 2, 3 } } };
    }

    inline bool isStartingPointName (const juce::String& name)
    {
        for (const auto& p : getStartingPoints())
            if (name.trim().equalsIgnoreCase (p.name))
                return true;
        return false;
    }
}
