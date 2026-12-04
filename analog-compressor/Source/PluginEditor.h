#pragma once

#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "../../shared/Source/SongsmithPresetMenu.h"
#include "FETLookAndFeel.h"
#include "NeedleMeter.h"
#include "../../shared/Source/SongsmithDropdown.h"
#include "../../shared/Source/SongsmithSetLevels.h"
#include "../../shared/Source/SongsmithLevelTargetSetup.h"
#include "../../shared/Source/SongsmithGuidance.h"
#include "../../shared/Source/SongsmithMeterColumn.h"

// A rotary control with its name above, a printed scale around it and a readable value below.
class FETKnob : public juce::Component
{
public:
    using Formatter = std::function<juce::String (float)>;

    FETKnob (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& name,
             std::vector<std::pair<float, juce::String>> scaleMarks, Formatter format);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::String getValueText() const { return formatter ((float) slider.getValue()); }

    // audio-plugins#446: where each printed scale mark's text is drawn, in this component's coordinates (the tests check that none overlaps
    // another or the value, and that all stay inside the knob's own area).
    const std::vector<std::pair<float, juce::String>>& getMarks() const noexcept { return marks; }
    juce::Rectangle<float> getMarkBounds (size_t index) const;

private:
    juce::String name;
    std::vector<std::pair<float, juce::String>> marks;
    Formatter formatter;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;

public:
    Songsmith::UI::KnobValueField valueField;   // audio-plugins#445: the value, a plain label; double-click to type one
};

// ACOMP-16: Ignore Below as a horizontal slider. Row one: the name at the left, an editable live readout at the
// right ("127 Hz", or "Off"). Row two: the track with its handle. Row three: "20 Hz" and "500 Hz" under the ends.
// It drives `ignoreBelowHz` (whole Hz, Off or 20 to 500, logarithmic). Double-click returns it to Off.
class IgnoreBelowControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit IgnoreBelowControl (juce::AudioProcessorValueTreeState& state);

    void paint (juce::Graphics&) override;
    void resized() override;

    // Dragging, arrow keys and double-click all go through here.
    struct HorizontalSlider : juce::Slider
    {
        HorizontalSlider() : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox) {}
        bool keyPressed (const juce::KeyPress&) override;
    };

    HorizontalSlider slider;
    juce::Label readout;

    juce::String getValueText() const { return FET::ignoreBelowText ((float) slider.getValue()); }
    float getHz() const { return FET::ignoreBelowSnap ((float) slider.getValue()); }
    void setHzAsGesture (float hz);                 // typed entry and tests: one complete automation gesture
    void commitText (const juce::String& text);     // what the readout does when the musician presses Return

    juce::Rectangle<int> getLabelBounds() const noexcept { return labelBounds; }
    juce::Rectangle<int> getMinLabelBounds() const noexcept { return minBounds; }
    juce::Rectangle<int> getMaxLabelBounds() const noexcept { return maxBounds; }
    // audio-plugins#405: where each frequency-guidance region is drawn (same order as FET::guidanceRegions).
    juce::Rectangle<int> getGuidanceBounds (int index) const noexcept { return guidanceBounds[(size_t) index]; }
    static juce::String getGuidanceText() { return "Typical bass ranges, for reference. They overlap and vary by recording."; }
    static juce::String getMinLabelText() { return "20 Hz"; }
    static juce::String getMaxLabelText() { return "500 Hz"; }

private:
    void refreshReadout();
    juce::RangedAudioParameter& param;
    juce::Rectangle<int> labelBounds, minBounds, maxBounds;
    std::array<juce::Rectangle<int>, std::size (FET::guidanceRegions)> guidanceBounds;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class SongsmithAnalogCompressorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SongsmithAnalogCompressorEditor (SongsmithAnalogCompressorProcessor&);
    ~SongsmithAnalogCompressorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // For tests: the title bar controls, in reading order (SUI-18).
    juce::Button& getUndoButton() noexcept { return undoButton; }
    juce::Button& getRedoButton() noexcept { return redoButton; }
    juce::Button& getBypassButton() noexcept { return bypassButton; }
    juce::ComboBox& getOversamplingBox() noexcept { return oversampling; }
    juce::ComboBox& getDitherBox() noexcept { return ditherBox; }       // audio-plugins#401
    juce::Label& getDitherLabel() noexcept { return ditherLabel; }
    juce::Rectangle<int> getTitleBounds() const noexcept { return titleBounds; }

    void setUiScale (float scale);
    float getUiScale() const noexcept { return uiScale; }

    // For tests and screenshots.
    FET::UI::NeedleMeter& getMeter() noexcept { return meter; }
    Songsmith::UI::MeterColumn& getMeterColumn() noexcept { return meterColumn; }
    FETKnob& getKnob (const juce::String& id);
    juce::Button& getRatioButton (int index) { return *ratioButtons[(size_t) index]; }   // 0..3 = 4, 8, 12, 20
    juce::Label& getLegacyRatioLabel() noexcept { return legacyRatioLabel; }
    juce::Button& getAllButton() { return allButton; }
    juce::Rectangle<int> getGrOffBounds() const { return grOffButton.getBounds(); }
    IgnoreBelowControl& getIgnoreBelow() noexcept { return ignoreBelow; }
    juce::Rectangle<int> getDiagnosticsBounds() const { return diagnostics->getBounds(); }
    juce::ComboBox& getPresetBox() { return presetBox; }

    // ACOMP-23: the Model dropdown in the configuration row (outside the panel), and the two buttons
    // only some models have (for tests).
    juce::TextButton& getModelButton (int index) noexcept { return modelButtons[(size_t) index]; }   // 0..3 = Black, Blue, Anniversary, Lindell
    juce::Rectangle<int> getModelButtonsBounds() const noexcept { return modelButtons[0].getBounds().getUnion (modelButtons[3].getBounds()); }
    juce::Label& getModelLabel() noexcept { return modelLabel; }
    juce::Component& getSetLevelsScrim() noexcept { return levelsScrim; }
    static constexpr float getSetLevelsPanelFillAlpha() noexcept { return LevelsPanel::fillAlpha; }
    static constexpr float getSetLevelsScrimDimAlpha() noexcept { return LevelsScrim::dimAlpha; }
    juce::Button& getGentleRatioButton() noexcept { return gentleButton; }
    juce::Button& getSlowAttackButton() noexcept { return slowAttackButton; }
    int getShownModel() const noexcept { return modelShown; }
    void advanceMeter (float seconds);

    // ACOMP-09 Set Levels (for tests). idle -> listening -> proposal -> idle.
    enum class LevelsStage { idle, setup, listening, proposal };   // audio-plugins#432: setup is the dialog that opens first
    LevelsStage getLevelsStage() const noexcept { return levelsStage; }
    // ACOMP-21: the faceplate keeps one small entry button; the steps are in a temporary panel above it.
    juce::Button& getSetLevelsButton() noexcept { return setLevelsButton; }          // the entry button on the faceplate
    juce::Button& getSetLevelsActionButton() noexcept { return setLevelsAction; }    // in the panel: Finish Listening, then Apply
    juce::Button& getSetLevelsCancelButton() noexcept { return setLevelsCancel; }    // in the panel: Cancel, or Close after a result
    juce::Label& getSetLevelsMessage() noexcept { return setLevelsMessage; }
    juce::Component& getSetLevelsPanel() noexcept { return levelsPanel; }
    Songsmith::UI::ListeningEar& getListeningEar() noexcept { return levelsEar; }
    bool isSetLevelsPanelOpen() const noexcept { return levelsPanel.isVisible(); }
    void closeSetLevelsNotice();           // dismisses the panel after a result (nothing is changed)
    const FET::Calibration::Result& getLevelsResult() const noexcept { return levelsResult; }
    void beginSetup();                     // what the Set Levels button does when idle: opens the choices, does not listen
    Songsmith::UI::LevelTargetSetup& getLevelTargetSetup() noexcept { return levelsSetup; }
    void beginListening();                 // Start Listening: listens, aiming for the target in the choices
    void finishListening();                // stops capturing and works out the proposal
    void applyProposal();                  // writes Input and Output as one Undo step
    void cancelLevels();                   // leaves everything as it was
    static juce::String levelsMessageFor (const FET::Calibration::Result& r, float targetDb = FET::Calibration::targetReductionDb);
    static juce::String attackTooltip();
    static juce::String releaseTooltip();

    // Text the editor paints (the wording tests read these).
    static juce::String gainReductionText (float db);   // the readout under the meter
    static juce::String meterModeName (int mode);        // 0 Gain Reduction, 1 Output +4, 2 Output +8
    static juce::String oversamplingText (int index);    // "Oversampling: off", "Oversampling: 2x" ...

private:
    void syncSizeFromWidth();
    void timerCallback() override
    {
        advanceMeter (1.0f / 30.0f);
        refreshHistoryButtons();
        updateLevelsListening();
        levelsEar.tick();
        if (levelsNoticeTicks > 0 && --levelsNoticeTicks == 0)
            closeSetLevelsNotice();
    }
    void updateLevelsListening();
    void showLevelsStage (LevelsStage stage);
    bool levelsSettingsUnchanged() const;
    LevelsStage levelsStage = LevelsStage::idle;

    // The temporary Set Levels panel. It floats over the faceplate (never rearranging it), sits inside the editor and
    // closes on Escape. After Apply or a notice it shows the result for a few seconds, then goes.
    // songsmithstudio#13: the panel is a modal dialog in effect. The scrim under it takes every click, so nothing behind it can be turned
    // while it is open, and it dims what is behind it a little. The panel's own fill is subtly see-through, so the controls
    // underneath stay faintly visible while its text and buttons stay clear.
    struct LevelsScrim : juce::Component
    {
        LevelsScrim() { setInterceptsMouseClicks (true, false); }
        void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black.withAlpha (dimAlpha)); }
        static constexpr float dimAlpha = 0.22f;
    };
    struct LevelsPanel : juce::Component
    {
        static constexpr float fillAlpha = 0.88f;   // 12 % see-through
        void paint (juce::Graphics&) override;
        bool keyPressed (const juce::KeyPress&) override;
        std::function<void()> onEscape;
        juce::Label heading;
    };
    void layoutLevelsPanel();
    void showLevelsNotice (const juce::String& text);
    LevelsScrim levelsScrim;
    Songsmith::UI::ListeningEar levelsEar;   // songsmithstudio#19: the suite's listening ear, the same component as the Optical Leveller
    LevelsPanel levelsPanel;
    Songsmith::UI::SetLevelsButton setLevelsButton { "Set Levels" }, setLevelsAction { "Finish Listening" }, setLevelsCancel { "Cancel" };
    juce::Label setLevelsMessage;
    Songsmith::UI::LevelTargetSetup levelsSetup;   // audio-plugins#432
    int levelsNoticeTicks = 0;   // counts down (in timer ticks) while a result is shown with the stage idle
    FET::Calibration::Result levelsResult;
    FET::Calibration::Settings levelsSettings;   // the ratio, attack, release and Ignore Below the proposal was measured with
    float levelsInput = 0.0f, levelsOutput = 0.0f;   // Input and Output when listening began
    void refreshHistoryButtons();
    juce::Rectangle<int> titleBounds;   // the product name, painted (SUI-18)
    void refreshButtons();
    void setMeterMode (int mode);
    void rebuildPresetMenu();
public:
    Songsmith::UI::PresetMenu::Controller<FET::Presets>& getPresetMenu() noexcept { return *presetMenu; }   // tests (audio-plugins#402)
private:
    void presetChosen();
    void savePresetAsync();

    // All controls live here, laid out in design units, then scaled as one.
    struct Content : juce::Component
    {
        explicit Content (SongsmithAnalogCompressorEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
        SongsmithAnalogCompressorEditor& owner;
    };
    void paintContent (juce::Graphics&);
    void layoutContent();

    SongsmithAnalogCompressorProcessor& proc;
    FET::UI::LookAndFeel lnf;
    Content content { *this };
    float uiScale = 1.0f;
    bool constructed = false;   // until then, resizing does not overwrite the saved window width

    FETKnob input, output, attack, release;   // audio-plugins#370: Output is a full-size knob beside Input again, as on the 1176
    std::array<std::unique_ptr<juce::TextButton>, 4> ratioButtons;   // 0..3 = 4, 8, 12, 20 (2:1 is no longer offered, ACOMP-19)
    juce::TextButton allButton { "All" };
    juce::Label legacyRatioLabel;   // "Saved 2:1": shown only when an older session still uses 2:1
    juce::ParameterAttachment ratioAttachment, allButtonsAttachment, gentleAttachment;

    // ACOMP-10. The box is driven by modelAttachment (so a preset, automation or a loaded session updates it without
    // being mistaken for a choice by the musician); onChange is therefore only the musician choosing a model.
    void refreshModel();
    void modelChosenByUser (int model);
    std::array<juce::TextButton, 4> modelButtons;   // Black, Blue, Anniversary, Lindell (songsmithstudio#12): one lit at a time
    juce::Label modelLabel;       // "Model", its caption in the configuration row
    juce::TextButton gentleButton { "2:1" }, slowAttackButton { "Slow Attack" };
    juce::ParameterAttachment modelAttachment, slowAttackAttachment;
    int modelShown = FET::modelDefault;
    bool slowAttackOn = false;

    juce::TextButton grOffButton { "Gain Reduction Off" }, bypassButton { "Bypass" };
    juce::AudioProcessorValueTreeState::ButtonAttachment grOffAttachment, bypassAttachment;

    std::array<juce::TextButton, 3> meterButtons { juce::TextButton (meterModeName (0)), juce::TextButton (meterModeName (1)), juce::TextButton (meterModeName (2)) };
    FET::UI::NeedleMeter meter;
    // SUI-23: Gain Reduction and Output meters at the far right, like the Songsmith Compressor. audio-plugins#370: no Output
    // Trim or Auto Gain here any more (the Output knob is beside Input; Set Levels does the level matching).
    Songsmith::UI::MeterColumn meterColumn { true };
    float grDisplayDb = 0.0f;

    juce::ComboBox oversampling;
    juce::Label ditherLabel;   // audio-plugins#401: Dither, directly left of Oversampling
    juce::ComboBox ditherBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ditherAttachment;
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    IgnoreBelowControl ignoreBelow;   // detector cutoff slider, directly under the Input knob (ACOMP-19)
    Songsmith::UI::PresetMenu::PresetBox presetBox;   // audio-plugins#402: Up and Down step through the starting points
    std::unique_ptr<Songsmith::UI::PresetMenu::Controller<FET::Presets>> presetMenu;   // audio-plugins#402: after presetBox, so it goes first
    juce::TooltipWindow tooltips { this, 600 };

    // Latency and the optional Processing Load readout, in the strip below the controls.
    std::unique_ptr<Songsmith::Diagnostics::Bar> diagnostics;

    // SUI-17: a transparent hit target over the painted title; hovering it shows what the plugin does.
    Songsmith::Guidance::TitleHint titleHint { JucePlugin_Name };
public:
    juce::Component& getTitleHint() noexcept { return titleHint; }
private:
    juce::AudioProcessorValueTreeState::ComboBoxAttachment oversamplingAttachment;

    int ratioIndex = 0;
    bool allButtonsOn = false;
    bool gentleOn = false;   // the Songsmith 2:1 switch

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsmithAnalogCompressorEditor)
};
