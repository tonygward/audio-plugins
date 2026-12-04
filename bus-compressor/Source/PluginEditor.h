#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "../../shared/Source/SongsmithPresetMenu.h"
#include "BusLookAndFeel.h"
#include "BusMeter.h"
#include "../../shared/Source/SongsmithGuidance.h"
#include "../../shared/Source/SongsmithMeterColumn.h"
#include "../../shared/Source/SongsmithOutputPanel.h"
#include "../../shared/Source/SongsmithDropdown.h"
#include "../../shared/Source/SongsmithSetLevels.h"

// A rotary control with its name above, a printed scale around it and a readable value below. It works for the
// stepped controls too: their scale marks are the steps, and their value text is the step's name.
class BusKnob : public juce::Component
{
public:
    using Formatter = std::function<juce::String (float)>;

    // 'size' is how much of the room the dial takes (the printed scale needs the rest): the two large controls use more.
    BusKnob (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& name,
             std::vector<std::pair<float, juce::String>> scaleMarks, Formatter format, float size = 0.58f);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::String getValueText() const { return formatter ((float) slider.getValue()); }

private:
    juce::String name;
    std::vector<std::pair<float, juce::String>> marks;
    Formatter formatter;
    float dialSize = 0.58f;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;

public:
    Songsmith::UI::KnobValueField valueField;   // audio-plugins#445: the value, a plain label; double-click to type one (a stepped knob takes the nearest step)
};

class SongsmithBusCompressorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SongsmithBusCompressorEditor (SongsmithBusCompressorProcessor&);
    ~SongsmithBusCompressorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // For tests: the title bar controls, in reading order.
    juce::Button& getUndoButton() noexcept { return undoButton; }
    juce::Button& getRedoButton() noexcept { return redoButton; }
    juce::Button& getBypassButton() noexcept { return bypassButton; }
    juce::ComboBox& getPresetBox() noexcept { return presetBox; }
    juce::Rectangle<int> getTitleBounds() const noexcept { return titleBounds; }
    float getContentScale() const noexcept { return (float) getWidth() / (float) BusComp::EditorLayout::designWidth; }
    juce::Component& getTitleHint() noexcept { return titleHint; }

    // For tests and screenshots.
    BusComp::UI::NeedleMeter& getMeter() noexcept { return meter; }
    Songsmith::UI::MeterColumn& getMeterColumn() noexcept { return meterColumn; }
    Songsmith::UI::OutputPanel& getOutputPanel() noexcept { return outputPanel; }
    juce::Rectangle<int> getControlPanelBounds() const noexcept { return { BusComp::EditorLayout::panelX, BusComp::EditorLayout::panelY, BusComp::EditorLayout::panelWidth, BusComp::EditorLayout::panelHeight }; }
    juce::Rectangle<int> getMeteringZoneBounds() const noexcept { return { BusComp::EditorLayout::wellX, BusComp::EditorLayout::wellY, BusComp::EditorLayout::wellRight - BusComp::EditorLayout::wellX, BusComp::EditorLayout::wellHeight }; }
    BusKnob& getThresholdKnob() noexcept { return thresholdKnob; }
    BusKnob& getRatioKnob() noexcept { return ratioKnob; }
    BusKnob& getAttackKnob() noexcept { return attackKnob; }
    BusKnob& getReleaseKnob() noexcept { return releaseKnob; }
    BusKnob& getMakeupKnob() noexcept { return makeupKnob; }
    juce::Rectangle<int> getDiagnosticsBounds() const { return diagnostics->getBounds(); }

    // audio-plugins#393: the configuration row (Dither, Oversampling under Bypass) and Set Levels under the needle meter.
    juce::ComboBox& getDitherBox() noexcept { return ditherBox; }
    juce::Label& getDitherLabel() noexcept { return ditherLabel; }
    juce::ComboBox& getOversamplingBox() noexcept { return oversamplingBox; }
    juce::Button& getSetLevelsButton() noexcept { return setLevelsButton; }
    juce::Label& getTargetField() noexcept { return targetField; }
    juce::Label& getTargetCaption() noexcept { return targetCaption; }
    Songsmith::UI::SetLevelsDialog& getSetLevelsDialog() noexcept { return levelsDialog; }
    juce::Rectangle<int> getReadoutBounds() const noexcept;   // the "Gain Reduction x dB" text under the needle
    void beginListening();
    void finishListening();
    void applyProposal();
    void cancelLevels();
    const BusComp::Calibration::Result& getLevelsResult() const noexcept { return levelsResult; }
    void advanceMeter (float seconds);

    // Text the editor paints (the wording tests read these).
    static juce::String gainReductionText (float db);   // the readout under the meter

private:
    void syncSizeFromWidth();
    void timerCallback() override { advanceMeter (1.0f / 30.0f); refreshHistoryButtons(); }
    void refreshHistoryButtons();
    void rebuildPresetMenu();
public:
    Songsmith::UI::PresetMenu::Controller<BusComp::Presets>& getPresetMenu() noexcept { return *presetMenu; }   // tests (audio-plugins#402)
private:
    void presetChosen();
    void savePresetAsync();
    void updateLevelsProposal();
    bool levelsSettingsUnchanged() const;
    void setTargetDb (double reductionDb);   // the field, the panel and the saved value, together

    // All controls live here, laid out in design units, then scaled as one.
    struct Content : juce::Component
    {
        explicit Content (SongsmithBusCompressorEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
        SongsmithBusCompressorEditor& owner;
    };
    void paintContent (juce::Graphics&);
    void layoutContent();

    SongsmithBusCompressorProcessor& proc;
    BusComp::UI::LookAndFeel lnf;
    Content content { *this };
    bool constructed = false;   // until then, resizing does not overwrite the saved window width
    juce::Rectangle<int> titleBounds;   // the product name, painted

    BusKnob thresholdKnob, ratioKnob, attackKnob, releaseKnob, makeupKnob;

    juce::TextButton bypassButton { "Bypass" };
    juce::AudioProcessorValueTreeState::ButtonAttachment bypassAttachment;

    BusComp::UI::NeedleMeter meter;
    // songsmithstudio#16: the suite's Output panel at the far right: Gain Reduction and Output, a compact Output Trim and Auto Gain.
    Songsmith::UI::OutputPanel outputPanel { true };
    Songsmith::UI::MeterColumn& meterColumn = outputPanel.getMeters();
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputTrimAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAttachment;
    juce::String lastAutoGainText;

    // audio-plugins#393: Dither and Oversampling on the configuration row under the title bar.
    juce::Label ditherLabel;
    juce::ComboBox ditherBox, oversamplingBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ditherAttachment, oversamplingAttachment;

    // audio-plugins#393: Set Levels under the needle meter, with its editable target beside it (2 dB of reduction by default).
    Songsmith::UI::SetLevelsButton setLevelsButton { "Set Levels" };
    juce::Label targetCaption, targetField;
    Songsmith::UI::SetLevelsDialog levelsDialog;
    BusComp::Calibration::Settings levelsSettings;   // what the proposal was measured with
    BusComp::Calibration::Result levelsResult;
    float grDisplayDb = 0.0f;

    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    Songsmith::UI::PresetMenu::PresetBox presetBox;   // audio-plugins#402: Up and Down step through the starting points
    std::unique_ptr<Songsmith::UI::PresetMenu::Controller<BusComp::Presets>> presetMenu;   // audio-plugins#402: after presetBox, so it goes first
    juce::TooltipWindow tooltips { this, 600 };

    // Latency and the optional Processing Load readout, in the strip below the controls.
    std::unique_ptr<Songsmith::Diagnostics::Bar> diagnostics;

    // A transparent hit target over the painted title; hovering it shows what the plugin does.
    Songsmith::Guidance::TitleHint titleHint { JucePlugin_Name };


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsmithBusCompressorEditor)
};
