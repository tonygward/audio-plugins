#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <functional>
#include <vector>
#include "SongsmithLevelTargets.h"

// audio-plugins#435: the Set Levels choices of the Optical Leveller, Bus Compressor, Songsmith Compressor and Maximiser, on the
// Analog Compressor's pattern (audio-plugins#432). One place for the tables, so the names, pictures and identifiers cannot drift apart
// between plugins.
//
// Every number here is a Songsmith starting point chosen for the issue, informed by common compressor practice and, for the buses,
// Universal Audio's SSL G Bus manual (1 to 2 dB of average reduction for typical mix use). None is a manufacturer specification and
// none is a platform requirement. Each can be overridden before listening (and again afterwards, where the dialog allows it).
//
// The instrument names and pictures are Songsmith EQ's (SongsmithInstrumentIcons.h). Songsmith EQ has no picture for piano, keyboards
// or strings, so they use its "Any Instrument" one; the Analog Compressor's table uses the same pictures.
namespace Songsmith::LevelTargets
{
    inline constexpr int noPicture = -1;
    inline constexpr const char* customId = "custom";

    // ---- What a typed target may be ---------------------------------------------------------------------------------------
    // "3", "-3", "3.5 dB" and "−3.0 dB" (a real minus sign) all mean the same amount of gain reduction: the sign is the plugin's way of
    // writing a reduction, not a boost. Returns "" and sets 'value' (one decimal place, in the plugin's sign) when usable; otherwise says
    // what is wrong and leaves 'value' alone. Never clamps quietly; refuses empty, non-numeric, infinite and out-of-range text.
    inline juce::String parseReduction (const juce::String& text, double sign, double minDb, double maxDb, double& value)
    {
        auto t = text.trim().replace (juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")), "-");
        if (t.endsWithIgnoreCase ("db"))
            t = t.dropLastCharacters (2).trim();
        if (t.startsWithChar ('+') || t.startsWithChar ('-'))
            t = t.substring (1);
        const auto problem = "Enter a target from " + number (minDb) + " to " + number (maxDb) + " dB, such as 3 or 4.5.";
        if (t.isEmpty() || ! t.containsOnly ("0123456789.") || t.retainCharacters (".").length() > 1 || t.retainCharacters ("0123456789").isEmpty())
            return problem;
        const double v = t.getDoubleValue();
        if (! std::isfinite (v) || v < minDb || v > maxDb)
            return problem;
        value = sign * std::round (v * 10.0) / 10.0;
        return {};
    }

    // ---- The instruments (the Optical Leveller's average and the Songsmith Compressor's peak) -------------------------------
    struct InstrumentTarget
    {
        const char* id;
        const char* name;
        int icon;
        double opticalDb;      // average gain reduction, Optical Leveller
        double digitalDb;      // peak gain reduction, Songsmith Compressor
        const char* opticalWhy;
        const char* digitalWhy;
    };

    inline const std::vector<InstrumentTarget>& instrumentTargets()
    {
        static const char* quickSource = "Kept gentle on purpose: an optical leveller reacts slowly, so quick hits pass through. "
                                         "A faster compressor may suit this source better.";
        static const std::vector<InstrumentTarget> list
        {
            { "general", "General", 9, 3.0, 3.0,
              "A gentle, typical amount of levelling. A starting point for any steady source.",
              "A moderate amount on the loudest peaks. A starting point for any source." },
            { "lead-vocals", "Lead Vocals", 4, 3.0, 5.0,
              "Evens out a lead vocal's phrases without squashing it. A starting point, not a rule.",
              "Controls a lead vocal's loudest words while leaving the quieter ones alone. A starting point, not a rule." },
            { "backing-vocals", "Backing Vocals", 4, 4.0, 6.0,
              "Backing vocals sit behind the lead, so a little more levelling keeps them steady.",
              "Backing vocals sit behind the lead, so firmer control of their peaks keeps them in place." },
            { "acoustic-guitar", "Acoustic Guitar", 0, 2.0, 3.0,
              "Light levelling keeps strumming even and leaves the pick attack alone.",
              "A light touch on the loudest strums keeps the natural dynamics." },
            { "clean-electric-guitar", "Clean Electric Guitar", 2, 3.0, 4.0,
              "A clean guitar has a wide range, so a moderate amount evens it out.",
              "A moderate amount on the peaks of a clean guitar, which has a wide range." },
            { "distorted-electric-guitar", "Distorted Electric Guitar", 2, 1.0, 2.0,
              "A distorted guitar is already compressed by the amplifier, so very little more is needed.",
              "A distorted guitar is already compressed by the amplifier, so very little more is needed." },
            { "bass", "Bass Guitar", 3, 3.0, 5.0,
              "Bass carries steady low energy that levelling keeps even from note to note.",
              "Firmer control keeps bass notes even; bass tolerates more reduction than most sources." },
            { "piano", "Piano", 9, 2.0, 3.0,
              "Light levelling keeps a piano part even and leaves its natural decay.",
              "A light touch on the loudest chords keeps the natural dynamics." },
            { "keyboards", "Keyboards", 9, 2.0, 3.0,
              "Light levelling keeps a keyboard part even.",
              "A light touch on the loudest notes." },
            { "strings", "Strings", 9, 1.5, 2.0,
              "Strings are already smooth, so very little levelling is needed.",
              "Strings are already smooth, so very little is needed." },
            { "kick-drum", "Kick Drum", 5, 1.0, 4.0, quickSource,
              "Firmer control of the loudest hits gives a more consistent kick." },
            { "snare-drum", "Snare Drum", 6, 1.0, 5.0, quickSource,
              "Firmer control of the loudest hits gives a more consistent snare." },
            { "drum-overheads", "Drum Overheads", 8, 1.5, 3.0,
              "Overheads are mostly cymbals and the kit's room sound, so a little levelling is enough.",
              "A moderate amount keeps the cymbals and the kit's room sound from jumping out." },
        };
        return list;
    }

    // ---- The mix buses (the Bus Compressor's average) ---------------------------------------------------------------------
    struct BusTarget
    {
        const char* id;
        const char* name;
        int icon;
        double averageDb;
        const char* why;
    };

    inline const std::vector<BusTarget>& busTargets()
    {
        static const std::vector<BusTarget> list
        {
            { "general", "General", 9, 2.0, "A gentle amount of glue. A starting point for any bus." },
            { "master-bus", "Master Bus", 9, 1.0, "Whole-mix glue needs very little: about 1 dB on average." },
            { "mix-bus", "Mix Bus", 9, 1.5, "A little more than the master bus, still gentle: about 1.5 dB on average." },
            { "drum-bus", "Drum Bus", 8, 2.0, "Drums can take a little more glue: about 2 dB on average." },
            { "vocal-bus", "Vocal Bus", 4, 2.0, "Evens out the vocal group: about 2 dB on average." },
            { "guitar-bus", "Guitar Bus", 2, 1.5, "Guitars are already dense, so a gentle amount: about 1.5 dB on average." },
            { "keyboard-bus", "Keyboard Bus", 9, 1.0, "Keyboards are already even, so very little: about 1 dB on average." },
            { "parallel-drums", "Parallel Drum Compression", 8, 6.0,
              "A heavy, creative amount. Use it only when the compressed drums are blended with the uncompressed drums, either "
              "outside this plugin or with a mix control." },
        };
        return list;
    }

    // ---- The Maximiser's purposes (loudness in LUFS) ---------------------------------------------------------------------
    struct PurposeTarget
    {
        const char* id;
        const char* name;
        double lufs;
        const char* why;
    };

    inline const std::vector<PurposeTarget>& purposeTargets()
    {
        static const std::vector<PurposeTarget> list
        {
            { "streaming-reference", "Streaming Reference", -14.0,
              "A common level to compare against when a track will be heard on streaming services. It is not a requirement of any service." },
            { "acoustic-folk", "Acoustic or Folk", -14.0, "Natural dynamics are part of the sound, so a moderate level is usual." },
            { "classical", "Classical", -18.0, "Wide dynamics are part of the music, so a low level is usual." },
            { "jazz", "Jazz", -16.0, "Natural dynamics are part of the sound, so a lower level is usual." },
            { "pop-rock", "Pop or Rock", -10.0, "Louder than most, a common level for a dense, energetic mix." },
            { "heavy-rock", "Heavy Rock", -9.0, "Dense and loud; listen for distortion at this level." },
            { "electronic", "Electronic", -8.0, "Very loud, a common level for dense electronic music; listen for distortion." },
            { "stereo-podcast", "Stereo Podcast", -16.0, "A common level for stereo speech and podcasts." },
        };
        return list;
    }

    // ---- Profiles ---------------------------------------------------------------------------------------------------------
    // kind: "average gain reduction" or "peak gain reduction", as the plugin measures it. sign: -1 where the plugin writes a reduction
    // with a minus sign (the Optical Leveller and the Bus Compressor), +1 where it is a plain number (the Songsmith Compressor).
    struct GainReductionWording
    {
        juce::String kind;           // "average gain reduction"
        juce::String targetCaption;  // "Target average gain reduction"
        juce::String targetTooltip;
        juce::String guidance;
        juce::String choiceCaption { "Instrument or use" };
        juce::String choiceTooltip;
    };

    inline Profile makeGainReductionProfile (const GainReductionWording& w, double sign, double minDb, double maxDb,
                                             std::function<juce::String (double)> format,
                                             std::vector<Choice> choices, int defaultIndex)
    {
        Profile p;
        p.choiceCaption = w.choiceCaption;
        p.choiceTooltip = w.choiceTooltip;
        p.targetCaption = w.targetCaption;
        p.targetTooltip = w.targetTooltip;
        p.fieldTitle = w.targetCaption + " in decibels";
        p.guidance = w.guidance;
        choices.push_back ({ customId, "Custom", noPicture, 0.0, 0.0, 0.0,
                             "Your own target. Choosing a named use again replaces the number with that use's suggestion." });
        p.customIndex = (int) choices.size() - 1;
        p.choices = std::move (choices);
        p.defaultIndex = defaultIndex;
        p.format = std::move (format);
        p.parse = [sign, minDb, maxDb] (const juce::String& text, double& v) { return parseReduction (text, sign, minDb, maxDb, v); };
        const auto kind = w.kind;
        const auto fmt = p.format;
        p.describe = [kind, fmt] (const Choice& c)
        {
            return juce::String (c.id) == customId
                       ? "Custom: your own target, from the box below."
                       : "Suggested for " + juce::String (c.name).toLowerCase() + ": " + fmt (c.defaultDb) + " " + kind + ".";
        };
        p.menuText = [fmt] (const Choice& c) { return juce::String (c.id) == customId ? juce::String() : fmt (c.defaultDb); };
        return p;
    }

    // The choices for one column of the instrument table. sign applies to the stored value.
    inline std::vector<Choice> instrumentChoices (bool optical, double sign)
    {
        std::vector<Choice> out;
        for (const auto& t : instrumentTargets())
        {
            const double v = sign * (optical ? t.opticalDb : t.digitalDb);
            out.push_back ({ t.id, t.name, t.icon, v, v, v, optical ? t.opticalWhy : t.digitalWhy });
        }
        return out;
    }

    inline std::vector<Choice> busChoices (double sign)
    {
        std::vector<Choice> out;
        for (const auto& t : busTargets())
            out.push_back ({ t.id, t.name, t.icon, sign * t.averageDb, sign * t.averageDb, sign * t.averageDb, t.why });
        return out;
    }

    // The Maximiser: a purpose or genre, no pictures, the target in LUFS (negative numbers).
    inline Profile makePurposeProfile (std::function<juce::String (double)> format,
                                       std::function<juce::String (const juce::String&, double&)> parseText)
    {
        Profile p;
        p.choiceCaption = "Purpose or genre";
        p.choiceTooltip = "Choose what the song is for. The target loudness below changes to match. These are starting points, not rules.";
        p.targetCaption = "Target loudness";
        p.targetTooltip = "The integrated loudness you want the output to reach, in LUFS. Click the number to type a value. It is a creative goal, "
                          "not a requirement of any streaming service.";
        p.fieldTitle = "Target loudness in LUFS";
        p.guidance = "Play a typical, loud part of the song. Loudness over a short excerpt is not the loudness of the whole song, so check the "
                     "whole song once you have applied it.";
        p.showPictures = false;
        for (const auto& t : purposeTargets())
            p.choices.push_back ({ t.id, t.name, noPicture, t.lufs, t.lufs, t.lufs, t.why });
        p.choices.push_back ({ customId, "Custom", noPicture, 0.0, 0.0, 0.0,
                               "Your own target. Choosing a named purpose again replaces the number with that purpose's suggestion." });
        p.customIndex = (int) p.choices.size() - 1;
        p.defaultIndex = 0;   // Streaming Reference, -14 LUFS: the Maximiser's own default
        p.format = std::move (format);
        p.parse = std::move (parseText);
        const auto fmt = p.format;
        p.describe = [fmt] (const Choice& c)
        {
            return juce::String (c.id) == customId ? juce::String ("Custom: your own target, from the box below.")
                                                    : "Suggested for " + juce::String (c.name).toLowerCase() + ": " + fmt (c.defaultDb) + ".";
        };
        p.menuText = [fmt] (const Choice& c) { return juce::String (c.id) == customId ? juce::String() : fmt (c.defaultDb); };
        return p;
    }
}
