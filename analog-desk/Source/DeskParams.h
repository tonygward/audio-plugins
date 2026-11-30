#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DeskEngine.h"
#include "../../shared/Source/SongsmithMeterColumn.h"
#include "../../shared/Source/SongsmithOutputPanel.h"
#include "../../shared/Source/SongsmithHeader.h"

// Songsmith Analog Desk: parameter IDs, ranges, defaults, and the editor's layout, shared by the processor, the editor and
// the tests.
//
// The IDs are what hosts store automation and sessions under. NEVER rename one or reuse an ID for something else;
// add new parameters with a new ID and a higher ParameterID version.
namespace Desk
{
    // --- Stable parameter IDs (version 1) ------------------------------------------------
    inline constexpr const char* inputTrimId   = "input_trim";       // dB
    inline constexpr const char* outputTrimId  = "output_trim";      // dB
    inline constexpr const char* autoGainId    = "auto_gain";        // on or off (version 2; songsmithstudio#16)
    inline constexpr const char* driveId       = "drive";            // 0 to 1
    inline constexpr const char* highPassId    = "high_pass";        // Hz; the lowest setting is off
    inline constexpr const char* lowPassId     = "low_pass";         // Hz; the highest setting is off

    inline constexpr const char* eqOnId        = "eq_on";
    inline constexpr const char* lfFreqId      = "lf_frequency";
    inline constexpr const char* lfGainId      = "lf_gain";
    inline constexpr const char* lfBellId      = "lf_bell";          // false = shelf
    inline constexpr const char* lmfFreqId     = "lmf_frequency";
    inline constexpr const char* lmfGainId     = "lmf_gain";
    inline constexpr const char* lmfQId        = "lmf_q";
    inline constexpr const char* hmfFreqId     = "hmf_frequency";
    inline constexpr const char* hmfGainId     = "hmf_gain";
    inline constexpr const char* hmfQId        = "hmf_q";
    inline constexpr const char* hfFreqId      = "hf_frequency";
    inline constexpr const char* hfGainId      = "hf_gain";
    inline constexpr const char* hfBellId      = "hf_bell";          // false = shelf

    inline constexpr const char* dynamicsOnId  = "dynamics_on";
    inline constexpr const char* afterEqId     = "dynamics_after_eq";
    inline constexpr const char* compThresholdId = "comp_threshold"; // dBFS
    inline constexpr const char* compRatioId   = "comp_ratio";       // 1 = off
    inline constexpr const char* compAttackId  = "comp_attack";      // ms; not used since audio-plugins#397 (kept so old automation still loads)
    inline constexpr const char* compFastAttackId = "comp_fast_attack"; // on = 1 ms, off = the automatic attack (version 3; audio-plugins#397)
    inline constexpr const char* compReleaseId = "comp_release";     // s
    inline constexpr const char* compKneeId    = "comp_soft_knee";
    inline constexpr const char* compMakeupId  = "comp_makeup";      // dB
    inline constexpr const char* gateOnId      = "gate_on";
    inline constexpr const char* gateExpanderId = "gate_expander";   // false = gate, true = expander
    inline constexpr const char* gateThresholdId = "gate_threshold"; // dBFS
    inline constexpr const char* gateRangeId   = "gate_range";       // dB
    inline constexpr const char* gateAttackId  = "gate_attack";      // ms; not used since audio-plugins#397
    inline constexpr const char* gateHoldId    = "gate_hold";        // s; not used since audio-plugins#397 (the console has no Hold)
    inline constexpr const char* gateFastAttackId = "gate_fast_attack"; // on = 1 ms, off = the automatic attack (version 3; audio-plugins#397)
    inline constexpr const char* gateReleaseId = "gate_release";     // s

    inline constexpr const char* bypassId      = "bypass";           // the host's native bypass

    // --- Added in version 4 (audio-plugins#401): Dither (the suite's final-stage TPDF dither) and Oversampling, on the configuration
    // row under Bypass. Both Off by default, so a session saved before sounds exactly as it did, with no delay. Presets never change them.
    inline constexpr const char* ditherId       = "dither";         // 0 = Off, 1 = 16-bit, 2 = 24-bit
    inline constexpr const char* oversamplingId = "oversampling";   // 0 = Off, 1 = 2x, 2 = 4x

    // The ranges the three retired controls had, so their saved values still load (audio-plugins#397).
    inline constexpr float minGateHoldSeconds = 0.0f, maxGateHoldSeconds = 2.0f;
    inline constexpr float minRetiredAttackMs = 0.1f, maxRetiredAttackMs = 30.0f;

    // audio-plugins#397: the console's attack is automatic, or 1 ms with Fast Attack; the continuous Attack knobs are gone. A
    // session or preset saved before keeps a fast attack where it had one: 2 ms or less becomes Fast Attack on.
    inline constexpr float fastAttackFromMsAtOrBelow = 2.0f;
    inline bool fastAttackFromRetired (float attackMs) noexcept { return attackMs <= fastAttackFromMsAtOrBelow; }

    // --- Ranges: the engine's, and the two filters' "off" ends ------------------------------
    // The High-Pass dial's lowest setting (below the engine's lowest frequency) means off; so does the Low-Pass dial's highest.
    inline constexpr float highPassOffBelowHz = SongsmithDesk::minHighPassHz, highPassDialMinHz = 15.0f;
    inline constexpr float lowPassOffAboveHz = SongsmithDesk::maxLowPassHz, lowPassDialMaxHz = 22500.0f;

    inline float highPassFromDial (float hz) noexcept { return hz < highPassOffBelowHz ? 0.0f : hz; }
    inline float lowPassFromDial (float hz) noexcept  { return hz > lowPassOffAboveHz ? 0.0f : hz; }

    // audio-plugins#397: the top of the Ratio knob is the console's limiter (infinity to 1).
    inline juce::String ratioText (float v) { return v < 1.05f ? juce::String ("Off") : v >= SongsmithDesk::maxRatio - 0.5f ? juce::String ("Limiter") : juce::String (v, 1) + ":1"; }

    // --- Defaults: a strip that leaves the sound exactly as it is -----------------------------
    constexpr float defaultLfHz = 100.0f, defaultLmfHz = 600.0f, defaultHmfHz = 2500.0f, defaultHfHz = 8000.0f;
    constexpr float defaultQ = 1.0f;
    constexpr float defaultGateThresholdDb = -48.0f, defaultGateRangeDb = 20.0f;   // -48 dBFS: the console's lowest, -30 dBu
    constexpr float defaultGateAttackMs = 1.0f, defaultGateHoldSeconds = 0.1f, defaultGateReleaseSeconds = 0.3f;
    constexpr float defaultCompAttackMs = 3.0f, defaultCompReleaseSeconds = 0.3f;

    // The editor is laid out once at a design size and scaled as a whole, so every size looks the same.
    // songsmithstudio#9: a vertically segmented console channel strip. Four modules side by side in signal-flow order, separated by steel
    // dividers: Input and Filters (one column of four knobs), Dynamics (the Gate and the Compressor side by side), the Equaliser (four
    // colour-coded bands, each a column) and Output and Meter (Output Trim and the suite's Gain Reduction and Output meters).
    namespace EditorLayout
    {
        // audio-plugins#401: a configuration row directly under the title bar, outside the textured modules (Dither, then Oversampling,
        // right-aligned under Bypass), as in the other Songsmith plugins. The modules moved down by rowShift to make room.
        constexpr int configRowY = 58, configRowHeight = 28, rowShift = 38;
        constexpr int margin = 8, moduleGap = 8, moduleTop = 56 + rowShift, headerHeight = 26, toggleRowHeight = 28, cellWidth = 104;
        constexpr int contentHeight = 660 + rowShift;            // the modules; the footer strip sits below
        constexpr int moduleBottom = contentHeight - 8;
        constexpr int inputX = margin, inputWidth = cellWidth + 20;
        constexpr int dynamicsX = inputX + inputWidth + moduleGap, dynamicsWidth = 2 * cellWidth + 24;
        constexpr int eqX = dynamicsX + dynamicsWidth + moduleGap, eqWidth = 4 * cellWidth + 24;
        constexpr int outputX = eqX + eqWidth + moduleGap, outputWidth = Songsmith::UI::OutputPanel::widthFor (true) + 16;
        constexpr int moduleRight = outputX + outputWidth;       // the Output module's right edge
        constexpr int designWidth = moduleRight + margin;
        constexpr int controlsRight = eqX + eqWidth;             // where the controls end (the Output module's meters are beyond)
        constexpr int footerHeight = 28;                         // the latency and Processing Load strip
        constexpr int designHeight = contentHeight + footerHeight;
        constexpr int defaultWidth = designWidth;
        constexpr int minWidth = (designWidth * 3) / 4, maxWidth = designWidth * 3;   // 75 % to 300 %

        inline int constrainWidth (int width) noexcept { return juce::jlimit (minWidth, maxWidth, width); }
        inline int heightFor (int width) noexcept      { return juce::roundToInt ((double) width * designHeight / designWidth); }
    }
}
