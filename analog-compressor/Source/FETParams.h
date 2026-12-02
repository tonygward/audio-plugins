#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "FETModels.h"

// Parameter identities for Songsmith Analog Compressor.
//
// NEVER rename or remove an ID: hosts store automation and sessions by ID (and by the
// version hint below). New parameters get a new ID and a version hint above 1.
// AnalogCompressorTests pins every ID, range and default.
//
// Control semantics follow the 1176LN front panel (UA 1176LN manual, part 65-00046,
// "Front Panel" pp. 8-9 and "The Technical Stuff" pp. 20-22; see analog-compressor/docs/references.md):
//   - Input sets the drive into a FIXED threshold, so it sets the amount of compression.
//   - Output is the make-up gain after gain reduction; it does not change compression.
//   - Attack and Release are marked 1-7 and get FASTER clockwise (7 = fastest).
//   - Attack fully counter-clockwise ("OFF") disables gain reduction but the signal still
//     passes through the amplifiers. Here that is its own switch, grOff, so the knob keeps its
//     position and the switch is automatable on its own.
//   - Four ratio buttons: 4, 8, 12, 20. Pressing all four is a separate mode ("All Buttons").
namespace FET
{
    namespace ID
    {
        inline constexpr const char* input      = "input";
        inline constexpr const char* output     = "output";
        inline constexpr const char* attack     = "attack";
        inline constexpr const char* release    = "release";
        inline constexpr const char* ratio      = "ratio";
        inline constexpr const char* allButtons = "allButtons";
        inline constexpr const char* grOff      = "grOff";
        inline constexpr const char* bypass     = "bypass";
        inline constexpr const char* autoGain  = "auto_gain";     // version hint 7 (songsmithstudio#16): off by default
        inline constexpr const char* oversampling = "oversampling";   // version hint 2
        inline constexpr const char* detectorLowCut = "detectorLowCut";   // version hint 3
        inline constexpr const char* ratioTwoToOne = "ratioTwoToOne";     // version hint 4
        inline constexpr const char* ignoreBelowHz = "ignoreBelowHz";     // version hint 5 (ACOMP-16)
        inline constexpr const char* model      = "model";                // version hint 6 (ACOMP-10)
        inline constexpr const char* slowAttack = "slowAttack";           // version hint 6 (ACOMP-10), 1176AE only
        inline constexpr const char* dither     = "dither";               // version hint 9 (audio-plugins#401): 0 = Off, 1 = 16-bit, 2 = 24-bit
    }

    inline constexpr int parameterVersion = 1;

    // Detector Low Cut (ACOMP-07): a Songsmith addition to the 1176-inspired design. It filters only what the
    // level detector hears, never the audio. 12 dB/oct, Off by default. See docs/detector-low-cut.md.
    inline constexpr int numLowCutSteps = 6;
    inline const juce::StringArray& lowCutNames()
    {
        static const juce::StringArray names { "Off", "60 Hz", "80 Hz", "100 Hz", "150 Hz", "200 Hz" };
        return names;
    }
    inline constexpr float lowCutHz[numLowCutSteps] = { 0.0f, 60.0f, 80.0f, 100.0f, 150.0f, 200.0f };   // 0 = Off
    inline constexpr int lowCutDefault = 0;

    // ACOMP-16: Ignore Below as a continuous cutoff. `detectorLowCut` above stays exactly as it was (six-item choice,
    // version hint 3) so old sessions, presets and host automation keep their meaning; the editor no longer shows it.
    // `ignoreBelowHz` (version hint 5) is the control the musician sees: whole Hz, 0 = Off, otherwise 20 to 500 Hz.
    // Off is its own explicit state, not a 0 Hz cutoff: the host-normalised range keeps a short "Off" zone at the very
    // start, then runs logarithmically from 20 to 500 Hz. Precedence is "last change wins" (docs/detector-low-cut.md).
    inline constexpr float ignoreBelowMinHz = 20.0f, ignoreBelowMaxHz = 500.0f, ignoreBelowDefaultHz = 0.0f;

    // audio-plugins#405: frequency guidance drawn under the Ignore peaks below track. Illustrative ranges that overlap and
    // vary by recording, not boundaries. Kick overlaps Bass, so it sits in the second lane; the rest share the first.
    struct GuidanceRegion { const char* name; float lowHz, highHz; int lane; };
    inline constexpr GuidanceRegion guidanceRegions[] = {
        { "Rumble",     20.0f,  40.0f, 0 },
        { "Bass",       40.0f, 100.0f, 0 },
        { "Kick",       50.0f, 120.0f, 1 },
        { "Snare body", 150.0f, 250.0f, 0 },
        { "Low mids",   250.0f, 500.0f, 0 },
    };
    inline constexpr float ignoreBelowOffZone = 0.04f;   // share of the normalised range that means Off

    inline float ignoreBelowSnap (float hz) noexcept
    {
        if (! std::isfinite (hz) || hz < ignoreBelowMinHz * 0.5f)
            return 0.0f;                                  // below 10 Hz: Off
        return juce::jlimit (ignoreBelowMinHz, ignoreBelowMaxHz, std::round (hz));
    }
    inline float ignoreBelowFromProportion (float n) noexcept
    {
        n = juce::jlimit (0.0f, 1.0f, n);
        if (n < ignoreBelowOffZone * 0.5f)
            return 0.0f;
        if (n <= ignoreBelowOffZone)
            return ignoreBelowMinHz;
        const double t = ((double) n - ignoreBelowOffZone) / (1.0 - ignoreBelowOffZone);
        return ignoreBelowSnap ((float) (ignoreBelowMinHz * std::pow ((double) ignoreBelowMaxHz / ignoreBelowMinHz, t)));
    }
    inline float ignoreBelowToProportion (float hz) noexcept
    {
        hz = ignoreBelowSnap (hz);
        if (hz <= 0.0f)
            return 0.0f;
        const double t = std::log ((double) hz / ignoreBelowMinHz) / std::log ((double) ignoreBelowMaxHz / ignoreBelowMinHz);
        return (float) (ignoreBelowOffZone + (1.0 - ignoreBelowOffZone) * t);
    }
    inline juce::String ignoreBelowText (float hz)
    {
        hz = ignoreBelowSnap (hz);
        return hz <= 0.0f ? juce::String ("Off") : juce::String ((int) hz) + " Hz";
    }
    // Typed text -> Hz. Returns -1 when the text is not a frequency. "off", "none" and "0" are Off; "127", "127 Hz",
    // "0.3 kHz" work; anything between 1 and 19 Hz becomes 20 Hz (the lowest cutoff); above 500 becomes 500.
    inline float ignoreBelowFromText (const juce::String& text)
    {
        const auto t = text.trim().toLowerCase();
        if (t == "off" || t == "none")
            return 0.0f;
        auto digits = t.retainCharacters ("0123456789.");
        if (digits.isEmpty() || ! (t.containsOnly ("0123456789. khz") ))
            return -1.0f;
        double v = digits.getDoubleValue();
        if (t.contains ("k"))
            v *= 1000.0;
        if (v <= 0.0)
            return 0.0f;
        return ignoreBelowSnap ((float) juce::jlimit ((double) ignoreBelowMinHz, (double) ignoreBelowMaxHz, v));
    }
    // The exact cutoff a legacy `detectorLowCut` choice index means, in Hz (0 = Off).
    inline float ignoreBelowFromLegacyIndex (int index) noexcept
    {
        return lowCutHz[juce::jlimit (0, numLowCutSteps - 1, index)];
    }
    inline juce::NormalisableRange<float> ignoreBelowRange()
    {
        return juce::NormalisableRange<float> (
            0.0f, ignoreBelowMaxHz,
            [] (float, float, float n) { return ignoreBelowFromProportion (n); },
            [] (float, float, float hz) { return ignoreBelowToProportion (hz); },
            [] (float, float, float hz) { return ignoreBelowSnap (hz); });
    }

    // Input: drive in dB. Modelling choice: the hardware Input is a passive attenuator ahead of
    // a fixed threshold; a plugin needs gain above unity too, so the knob spans -24..+48 dB.
    inline constexpr float inputMinDb = -24.0f, inputMaxDb = 48.0f, inputDefaultDb = 0.0f;
    // Output: make-up trim in dB (modelling choice; the hardware knob is an attenuator into the
    // output amplifier).
    inline constexpr float outputMinDb = -36.0f, outputMaxDb = 24.0f, outputDefaultDb = 0.0f;
    // Knob positions as printed on the hardware dials.
    inline constexpr float knobMin = 1.0f, knobMax = 7.0f;
    inline constexpr float attackDefault = 4.0f, releaseDefault = 4.0f;

    inline constexpr int numRatios = 4;
    inline const juce::StringArray& ratioNames()
    {
        static const juce::StringArray names { "4:1", "8:1", "12:1", "20:1" };
        return names;
    }
    inline constexpr float ratioValues[numRatios] = { 4.0f, 8.0f, 12.0f, 20.0f };
    inline constexpr int ratioDefault = 0;

    // ACOMP-11: 2:1, a Songsmith addition (the 1176 has no 2:1 button). It is NOT a fifth item of the `ratio`
    // choice: a choice's host-normalised value is index / (count - 1), so growing it from four to five items
    // would move every legacy value (8:1 = 0.333, 12:1 = 0.667, 20:1 = 1.0 would become 8:1 / 20:1 / 2:1 ...).
    // `ratio` therefore stays exactly as it was, and 2:1 is its own switch (version hint 4, Off by default)
    // that takes over from `ratio` while it is on. See docs/two-to-one-ratio.md.
    inline constexpr float gentleRatioValue = 2.0f;

    // ACOMP-10: model names, in `Model` order (index 0 = the original, which older sessions load). The text is on screen,
    // spelled out. Descriptions are the use-case tooltips; listening-checked wording is a person's job (docs/models.md).
    inline const juce::StringArray& modelNames()
    {
        static const juce::StringArray names {
            // The wording rule bans a standalone capital letter, so the revision letters (D and A) live in docs/models.md,
            // not on screen. The names stay the hardware's own cosmetic names.
            "Blackface",
            juce::String ("Blue Stripe"),
            "Anniversary Edition",
            "Lindell" };
        return names;
    }
    // songsmithstudio#12: the four models are four buttons, each with its own short tooltip. These say what each model does in
    // the engine (docs/models.md, "What is published, what is measured"): Blue Stripe is faster with twice the colour; the
    // Anniversary Edition is gentler and cleaner (softer knee, 0.6 colour) and adds 2:1 and Slow Attack; Lindell has the slowest
    // attack and the softest knee and also has 2:1. They are use-case suggestions, not claims about any hardware.
    inline const juce::StringArray& modelDescriptions()
    {
        static const juce::StringArray tips {
            "Clean and straightforward. A good place to start for taming vocal, bass or guitar peaks while keeping the sound fairly clean.",
            "Faster and grittier, with more colour. Try it for an upfront vocal, or to make room microphones sound more aggressive.",
            "Gentler and a little cleaner. It adds a 2:1 ratio, and a Slow Attack button that lets more of the first hit through.",
            "Smooth and relaxed, with a slower attack that lets the first hit through. Try it on acoustic guitar to even out strong strums. It also has 2:1." };
        return tips;
    }
    // The words on the four buttons, in Model order. The longer names stay in the preset files, the host's parameter list and the docs.
    inline const juce::StringArray& modelButtonLabels()
    {
        static const juce::StringArray labels { "Black", "Blue", "Anniversary", "Lindell" };
        return labels;
    }
    // Oversampling for the colour stages and the engine (Off, 2x, 4x). See docs/colour.md.
    inline const juce::StringArray& oversamplingNames()
    {
        static const juce::StringArray names { "Off", "2x", "4x" };
        return names;
    }
    inline constexpr int oversamplingDefault = 0;   // Off: no delay, least processing power. See docs/colour.md "Oversampling"
}

namespace FET
{
    // Interface sizes (editor menu). The editor is drawn in design units and scaled as a whole,
    // so every option is equally sharp.
    inline constexpr float uiScales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
    inline constexpr int designWidth = 1166, contentHeight = 442;   // 960 for the controls plus the right-hand meter column (SUI-23); they sit in the top 442 (ACOMP-23: 26 more, so the labels clear the top pinstripes and Slow Attack and the meter numbers clear the lower border)

    // ACOMP-23: a configuration row directly under the title bar, as in Songsmith EQ, OUTSIDE the textured panel. The Model
    // dropdown is at the left (with its caption) and Oversampling at the right, right-aligned with the meter column. The panel
    // (the faceplate) begins below the row at plateTop, and everything in it sits faceShift units lower than it used to.
    inline constexpr int modeRowY = 58, modeRowHeight = 28, plateTop = modeRowY + modeRowHeight + 6, faceShift = plateTop - 56 + 10;   // 10: clear of the panel's top pinstripes
    inline constexpr int configMargin = 16;
    inline constexpr int modelLabelX = configMargin, modelLabelWidth = 52;
    inline constexpr int modelButtonsX = modelLabelX + modelLabelWidth + 4, modelButtonGap = 4, modelButtonPadding = 28;   // songsmithstudio#12: each button is as wide as its word plus this

    // audio-plugins#370: under the Input and Output knobs, two rows as wide as both knobs. audio-plugins#401 swapped them: the
    // Ignore peaks below slider (the detector low cut, ACOMP-07/12/16) first, then Set Levels directly beneath it, at the bottom.
    // Set Levels' steps (listening, proposal, Apply, Cancel) are in a temporary panel above the button, so nothing on the faceplate moves.
    inline constexpr int ignoreBelowX = 24, ignoreBelowY = 290 + faceShift, ignoreBelowWidth = 346, ignoreBelowHeight = 72;   // audio-plugins#405: 22 more, for the frequency guidance under the track
    inline constexpr int setLevelsX = ignoreBelowX, setLevelsY = ignoreBelowY + ignoreBelowHeight + 4, setLevelsWidth = 120, setLevelsHeight = 26;   // audio-plugins#405: compact, left-aligned under the slider
    inline constexpr int levelsPanelWidth = ignoreBelowWidth, levelsPanelHeight = 160, levelsPanelGap = 6;
    inline constexpr int levelsSetupPanelHeight = 296;   // audio-plugins#432: the choices before listening (instrument, range, target, guidance)   // audio-plugins#370: as wide as its button

    // ACOMP-21 (replaces ACOMP-19's lower-right place): Oversampling is on the right of the secondary row.
    // songsmithstudio#15: the width follows the text (see Songsmith::UI::Dropdown::widthFor), right-aligned with the meter column.
    inline constexpr int oversamplingHeight = modeRowHeight, oversamplingY = modeRowY;
    inline constexpr int footerHeight = 28;                         // the latency and Processing Load strip below them
    inline constexpr int designHeight = contentHeight + footerHeight;

    // Drag-resizing (SUI-10): the window keeps the design proportions. Smallest = the design size, so
    // text stays at least 12 px (11 px grid labels); largest = 200 %.
    inline constexpr int minEditorWidth = designWidth, maxEditorWidth = designWidth * 2;

    inline int constrainEditorWidth (int width) noexcept
    {
        return width < minEditorWidth ? minEditorWidth : width > maxEditorWidth ? maxEditorWidth : width;
    }
    inline int editorHeightFor (int width) noexcept
    {
        return (int) ((double) width * designHeight / designWidth + 0.5);
    }

    inline float snapUiScale (float s)
    {
        if (! std::isfinite (s))
            return 1.0f;
        float best = 1.0f;
        for (auto option : uiScales)
            if (std::abs (option - s) < std::abs (best - s))
                best = option;
        return best;
    }
}
