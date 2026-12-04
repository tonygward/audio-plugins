#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "../../shared/Source/SongsmithPresetMenu.h"
#include "OptLookAndFeel.h"
#include "OptMeter.h"
#include "../../shared/Source/SongsmithDropdown.h"
#include "../../shared/Source/SongsmithSetLevels.h"
#include "OptCalibration.h"
#include "../../shared/Source/SongsmithGuidance.h"
#include "../../shared/Source/SongsmithMeterColumn.h"
#include "../../shared/Source/SongsmithOutputPanel.h"

// A rotary control with its name above, a printed scale around it and a readable value below.
class OptKnob : public juce::Component
{
public:
    using Formatter = std::function<juce::String (float)>;

    OptKnob (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& name,
             std::vector<std::pair<float, juce::String>> scaleMarks, Formatter format);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::String getValueText() const { return formatter ((float) slider.getValue()); }
    // Reads typed text such as "-3", "+1.5 dB" or "40.5" and returns the value clamped to the knob's range; false if there are no digits.
    bool applyTypedText (const juce::String& text) { return valueLabel.commitText (text); }

private:
    juce::String name;
    std::vector<std::pair<float, juce::String>> marks;
    Formatter formatter;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;

public:
    // songsmithstudio#19, audio-plugins#445: the number under the knob is a plain label; double-click it to type a value. It sets the same parameter as the knob.
    Songsmith::UI::KnobValueField valueLabel;
};

// audio-plugins#434: Sensitivity, the LA-2A's rear Limit Response control as a compact knob under Peak Reduction: its name, a knob with a
// printed scale (Flat at the left, 100 at the right), and a readout. The scale is the control's own amount, not a frequency: the control
// moves a zero and a pole in the side chain together (docs/engine.md), so no single frequency describes it. Flat is the left stop.
class OptSensitivityKnob : public juce::Component
{
public:
    static constexpr int titleWidth = 76, readoutWidth = 52, knobSize = 38;

    OptSensitivityKnob (juce::AudioProcessorValueTreeState& state, const char* paramId);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Label title;
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::String getValueText() { return slider.getTextFromValue (slider.getValue()); }
    bool applyTypedText (const juce::String& text) { return valueLabel.commitText (text); }

    // The printed scale's marks, as fractions of the control's range, and where the knob sits in this component. Tests read them.
    static const std::vector<float>& scaleFractions() { static const std::vector<float> f { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }; return f; }
    juce::Rectangle<int> getKnobBounds() const { return slider.getBounds(); }

private:
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;

public:
    Songsmith::UI::KnobValueField valueLabel;   // audio-plugins#445: the readout, a plain label; double-click to type a value, or Flat
};

// The Compress and Limit buttons: the label, plus a small picture of what the mode does to the sound. The picture is a
// concept, not a measurement: input level along the bottom, output level up the side. Compress bends gently above the
// threshold; Limit flattens much more. (Both are the leveller's own smooth optical action: neither is a hard ceiling.)
class OptModeButton : public juce::TextButton
{
public:
    OptModeButton (const juce::String& text, bool isLimit) : juce::TextButton (text), limit (isLimit) {}
    void paintButton (juce::Graphics&, bool isHighlighted, bool isDown) override;

    // The icon's area inside a button of this size, at the left edge. Tests read it.
    static juce::Rectangle<float> iconArea (juce::Rectangle<int> buttonBounds) noexcept;
    // The two slopes of the picture after the bend, as output rise for input rise (Compress shallower than 1, Limit flatter still).
    static float slopeAfterBend (bool isLimit) noexcept { return isLimit ? 0.08f : 0.40f; }

private:
    bool limit;
};

class SongsmithOpticalLevellerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SongsmithOpticalLevellerEditor (SongsmithOpticalLevellerProcessor&);
    ~SongsmithOpticalLevellerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // For tests: the title bar controls, in reading order.
    juce::Button& getUndoButton() noexcept { return undoButton; }
    juce::Button& getRedoButton() noexcept { return redoButton; }
    juce::Button& getBypassButton() noexcept { return bypassButton; }
    juce::ComboBox& getPresetBox() noexcept { return presetBox; }
    juce::ComboBox& getOversamplingBox() noexcept { return oversamplingBox; }
    juce::ComboBox& getDitherBox() noexcept { return ditherBox; }   // audio-plugins#386: left of Oversampling
    juce::Label& getDitherLabel() noexcept { return ditherLabel; }
    // songsmithstudio#22: the Model row (Silver, Grey, Solid State) under the title bar.
    juce::Button& getModelButton (int index) noexcept { return modelButtons[(size_t) index]; }
    juce::Label& getModelLabel() noexcept { return modelLabel; }
    juce::Rectangle<int> getModelButtonsBounds() const noexcept
    {
        return modelButtons[0].getBounds().getUnion (modelButtons[(size_t) SongsmithOptical::numModels - 1].getBounds());
    }

    // Set Levels (songsmithstudio#19)
    juce::Button& getSetLevelsButton() noexcept { return setLevelsButton; }
    juce::Slider& getLimitResponseSlider() noexcept { return sensitivityKnob.slider; }   // audio-plugins#421, shown as Sensitivity since audio-plugins#434
    juce::Label& getLimitResponseLabel() noexcept { return sensitivityKnob.title; }
    OptSensitivityKnob& getSensitivityKnob() noexcept { return sensitivityKnob; }
    Songsmith::UI::SetLevelsDialog& getSetLevelsDialog() noexcept { return levelsDialog; }
    const Opt::Calibration::Result& getLevelsResult() const noexcept { return levelsResult; }
    void beginListening();
    void finishListening();
    void applyProposal();
    void cancelLevels();
    juce::Rectangle<int> getTitleBounds() const noexcept { return titleBounds; }
    float getContentScale() const noexcept { return (float) getWidth() / (float) Opt::EditorLayout::designWidth; }
    juce::Component& getTitleHint() noexcept { return titleHint; }

    // For tests and screenshots.
    Opt::UI::NeedleMeter& getMeter() noexcept { return meter; }
    Songsmith::UI::MeterColumn& getMeterColumn() noexcept { return meterColumn; }
    Songsmith::UI::OutputPanel& getOutputPanel() noexcept { return outputPanel; }
    OptKnob& getGainKnob() noexcept { return gainKnob; }
    OptKnob& getPeakReductionKnob() noexcept { return peakReductionKnob; }
    juce::Button& getModeButton (int index) { return modeButtons[(size_t) index]; }   // 0 = Compress, 1 = Limit
    juce::Button& getMeterButton (int index) { return meterButtons[(size_t) index]; }   // 0 = Gain Reduction, 1 = Output
    juce::Rectangle<int> getDiagnosticsBounds() const { return diagnostics->getBounds(); }
    void advanceMeter (float seconds);

    // Text the editor paints (the wording tests read these).
    static juce::String gainReductionText (float db);   // the readout under the meter

private:
    void syncSizeFromWidth();
    void timerCallback() override { advanceMeter (1.0f / 30.0f); refreshHistoryButtons(); }
    void refreshHistoryButtons();
    void refreshButtons();
    void setMeterMode (int mode);
    void rebuildPresetMenu();
public:
    Songsmith::UI::PresetMenu::Controller<Opt::Presets>& getPresetMenu() noexcept { return *presetMenu; }   // tests (audio-plugins#402)
private:
    void presetChosen();
    void savePresetAsync();

    // All controls live here, laid out in design units, then scaled as one.
    struct Content : juce::Component
    {
        explicit Content (SongsmithOpticalLevellerEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
        SongsmithOpticalLevellerEditor& owner;
    };
    void paintContent (juce::Graphics&);
    void layoutContent();

    SongsmithOpticalLevellerProcessor& proc;
    Opt::UI::LookAndFeel lnf;
    Content content { *this };
    bool constructed = false;   // until then, resizing does not overwrite the saved window width
    juce::Rectangle<int> titleBounds;   // the product name, painted

    OptKnob gainKnob, peakReductionKnob;
    std::array<OptModeButton, 2> modeButtons { OptModeButton ("Compress", false), OptModeButton ("Limit", true) };
    juce::ParameterAttachment modeAttachment;
    int modeIndex = 0;

    // songsmithstudio#22: one lit button per model, as the Analog Compressor's; they follow modelAttachment (presets,
    // automation, sessions, Undo), and onClick is only the musician.
    std::array<juce::TextButton, SongsmithOptical::numModels> modelButtons;
    juce::Label modelLabel;
    juce::ParameterAttachment modelAttachment;
    int modelShown = Opt::defaultModel;
    void refreshModel();

    juce::TextButton bypassButton { "Bypass" };
    juce::AudioProcessorValueTreeState::ButtonAttachment bypassAttachment;

    std::array<juce::TextButton, 2> meterButtons { juce::TextButton (Opt::meterModeName (0)), juce::TextButton (Opt::meterModeName (1)) };
    Opt::UI::NeedleMeter meter;
    float grDisplayDb = 0.0f;
    // songsmithstudio#16: the suite's Output panel at the far right: Gain Reduction and Output, a compact Output Trim and Auto Gain.
    Songsmith::UI::OutputPanel outputPanel { true };
    Songsmith::UI::MeterColumn& meterColumn = outputPanel.getMeters();
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputTrimAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAttachment;
    juce::String lastAutoGainText;

    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    Songsmith::UI::PresetMenu::PresetBox presetBox;   // audio-plugins#402: Up and Down step through the starting points
    std::unique_ptr<Songsmith::UI::PresetMenu::Controller<Opt::Presets>> presetMenu;   // audio-plugins#402: after presetBox, so it goes first
    Songsmith::UI::SetLevelsButton setLevelsButton { "Set Levels" };
    Songsmith::UI::SetLevelsDialog levelsDialog;
    Opt::Calibration::Result levelsResult;
    Opt::Calibration::Settings levelsSettings;   // what the proposal was measured with
    bool levelsSettingsUnchanged() const;
    void updateLevelsProposal();
    juce::ComboBox oversamplingBox;   // songsmithstudio#19: Off, 2x or 4x, in the title bar left of Bypass
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAttachment;
    // audio-plugins#386: Dither, on the configuration row immediately left of Oversampling, as in the Maximiser.
    juce::Label ditherLabel;
    juce::ComboBox ditherBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ditherAttachment;
    // audio-plugins#421: the LA-2A's rear Limit response control, under Peak Reduction, the knob whose side chain it shapes.
    OptSensitivityKnob sensitivityKnob;   // audio-plugins#434: a knob, shown as "Sensitivity" (the parameter is still Limit Response)
    juce::TooltipWindow tooltips { this, 600 };

    // Latency and the optional Processing Load readout, in the strip below the controls.
    std::unique_ptr<Songsmith::Diagnostics::Bar> diagnostics;

    // A transparent hit target over the painted title; hovering it shows what the plugin does.
    Songsmith::Guidance::TitleHint titleHint { JucePlugin_Name };


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsmithOpticalLevellerEditor)
};
