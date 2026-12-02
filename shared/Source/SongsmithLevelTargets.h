#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <vector>

// audio-plugins#432: the peak gain reduction a Set Levels dialog aims for, by instrument or use. These are starting points to be
// taught and then overridden, not limits. The numbers are positive gain-reduction magnitudes in decibels, measured on the loudest
// peaks (not the output level and not continuous compression).
//
// Sources, as in the issue: the Universal Audio 1176 tutorial (4 to 5 dB for a tracked vocal, 7 dB on bass), the Green Light Sound
// serial-compression video (2 to 3 dB on peaks before an LA-2A) and Universal Audio's chaining video. The other ranges are proposed
// practical defaults, not verbatim recommendations.
//
// The instrument names and pictures are Songsmith EQ's (SongsmithInstrumentIcons.h); Songsmith EQ has no keys picture, so Keys or
// Piano uses its "Any Instrument" one.
namespace Songsmith::LevelTargets
{
    inline constexpr double minTargetDb = 0.5, maxTargetDb = 20.0;   // what the analysis can aim for
    inline constexpr double generalTargetDb = 3.0;                   // the factory target

    struct Choice
    {
        const char* id;       // stable, for tests and saved choices
        const char* name;     // shown, in the suite's plain words
        int icon;             // an index into Songsmith::UI::drawInstrumentIcon
        double lowDb, highDb; // the recommended range
        double defaultDb;     // what is put in the target box when this is chosen
    };

    inline const std::vector<Choice>& choices()
    {
        static const std::vector<Choice> list
        {
            { "general",               "General",                         9, 2.0,  6.0,  3.0 },
            { "vocals",                "Vocals",                          4, 3.0,  5.0,  4.0 },
            { "vocals-before-optical", "Vocals Before an Optical Leveller", 4, 2.0,  3.0,  3.0 },
            { "acoustic-guitar",       "Acoustic Guitar",                 0, 1.0,  3.0,  2.0 },
            { "electric-guitar",       "Electric Guitar",                 2, 2.0,  5.0,  3.0 },
            { "bass",                  "Bass Guitar",                     3, 4.0,  7.0,  5.0 },
            { "kick-snare",            "Kick Drum or Snare Drum",         5, 3.0,  6.0,  4.0 },
            { "drum-room",             "Drum Room or Aggressive Drums",   8, 7.0, 12.0,  9.0 },
            { "keys",                  "Keys or Piano",                   9, 1.0,  4.0,  2.0 },
        };
        return list;
    }

    inline int defaultIndex() noexcept { return 0; }   // General, 3 dB

    inline int indexOfId (const juce::String& id) noexcept
    {
        const auto& list = choices();
        for (size_t i = 0; i < list.size(); ++i)
            if (id == list[i].id)
                return (int) i;
        return -1;
    }

    // "3.5" or "3": whole numbers without a decimal point, otherwise one place.
    inline juce::String number (double v)
    {
        const double rounded = std::round (v * 10.0) / 10.0;
        return std::abs (rounded - std::round (rounded)) < 1.0e-9 ? juce::String ((int) std::round (rounded)) : juce::String (rounded, 1);
    }

    inline juce::String format (double v)      { return number (v) + " dB"; }
    inline juce::String rangeText (const Choice& c) { return number (c.lowDb) + " to " + number (c.highDb) + " dB"; }

    inline juce::String rangeProblem()
    {
        return "Enter a target from " + number (minTargetDb) + " to " + number (maxTargetDb) + " dB, such as 3 or 4.5.";
    }

    // Typed text to a target. Accepts decimals with or without "dB" ("4.5", "4.5 dB"). Returns an empty string and sets 'value'
    // (to one decimal place) when the text is a usable target; otherwise returns what is wrong and leaves 'value' alone. Never
    // clamps quietly, and rejects empty, non-numeric, infinite and not-a-number text.
    inline juce::String parse (const juce::String& text, double& value)
    {
        auto t = text.trim();
        if (t.endsWithIgnoreCase ("db"))
            t = t.dropLastCharacters (2).trim();
        if (t.startsWithChar ('+') || t.startsWithChar ('-'))
            t = t.substring (1);
        if (t.isEmpty() || ! t.containsOnly ("0123456789.") || t.retainCharacters (".").length() > 1
            || t.retainCharacters ("0123456789").isEmpty())
            return rangeProblem();
        const double v = (text.trim().startsWithChar ('-') ? -1.0 : 1.0) * t.getDoubleValue();
        if (! std::isfinite (v) || v < minTargetDb || v > maxTargetDb)
            return rangeProblem();
        value = std::round (v * 10.0) / 10.0;
        return {};
    }
}
