#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "CompLookAndFeel.h"
#include "CompMeter.h"
#include "DynamicsGraph.h"
#include "CompCalibration.h"
#include "../../shared/Source/SongsmithSetLevels.h"
#include "../../shared/Source/SongsmithDropdown.h"
#include "../../shared/Source/SongsmithGuidance.h"
#include "../../shared/Source/SongsmithFloatingPanel.h"
#include "../../shared/Source/SongsmithOutputMeter.h"
#include "../../shared/Source/SongsmithOutputPanel.h"

// Songsmith Compressor editor (COMP-02). A scrolling graph of the sound going in and coming out fills the window; a
// floating panel, which can be dragged like the Songsmith EQ's band panel, holds the controls; and on the right are the
// Gain Reduction bar and the same output meter as the Songsmith EQ. Everything sits in one content component laid out
// at the design size (960 x 508) and scaled as a whole, so the window can be resized (75 % to 300 %, fixed aspect)
// without anything getting cramped. Vector drawing and the embedded Inter font throughout.
class SongsmithCompressorAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SongsmithCompressorAudioProcessorEditor (SongsmithCompressorAudioProcessor&);
    ~SongsmithCompressorAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // For the tests.
    juce::Button& getUndoButton() noexcept        { return undoButton; }
    juce::Button& getRedoButton() noexcept        { return redoButton; }
    juce::Button& getBypassButton() noexcept      { return bypassButton; }
    juce::Button& getAutoMakeupButton() noexcept  { return autoMakeupButton; }
    juce::ComboBox& getModelBox() noexcept        { return modelBox; }   // songsmithstudio#23: Clean, Black, Blue, Anniversary, Lindell
    int getLook() const noexcept                  { return shownLook; }  // 0 Clean, 1 to 4 the models, -1 the classic sound of an older session
    juce::Button& getPauseButton() noexcept       { return pauseButton; }
    juce::ComboBox& getPresetBox() noexcept       { return presetBox; }
    // audio-plugins#401: the configuration row under Bypass: Dither, then Oversampling.
    juce::ComboBox& getDitherBox() noexcept       { return configRow.ditherBox; }
    juce::Label& getDitherLabel() noexcept        { return configRow.ditherLabel; }
    juce::ComboBox& getOversamplingBox() noexcept { return configRow.oversamplingBox; }
    juce::Slider& getThresholdSlider() noexcept   { return thresholdSlider; }
    juce::Slider& getRatioSlider() noexcept       { return ratioSlider; }
    juce::Slider& getAttackSlider() noexcept      { return attackSlider; }
    juce::Slider& getReleaseSlider() noexcept     { return releaseSlider; }
    juce::Slider& getKneeSlider() noexcept        { return kneeSlider; }
    juce::Slider& getMakeupSlider() noexcept      { return makeupSlider; }
    juce::Slider& getMixSlider() noexcept         { return mixSlider; }
    Songsmith::UI::GainReductionBar& getReductionMeter() noexcept { return reductionMeter; }
    Songsmith::UI::OutputMeterDisplay& getOutputMeter() noexcept { return outputMeter; }
    Songsmith::UI::OutputPanel& getOutputPanel() noexcept { return outputPanel; }
    Comp::DynamicsGraph& getGraph() noexcept      { return graph; }
    Songsmith::UI::FloatingPanel& getPanel() noexcept { return panel; }
    juce::Label& getReductionValue() noexcept     { return outputPanel.getMeters().getReductionValue(); }
    juce::Component& getContent() noexcept        { return content; }
    // audio-plugins#435: Set Levels, as in the Analog Compressor (a setup first, then listening, then Apply).
    juce::Button& getSetLevelsButton() noexcept   { return setLevelsButton; }
    Songsmith::UI::SetLevelsDialog& getSetLevelsDialog() noexcept { return levelsDialog; }
    const Comp::Calibration::Result& getLevelsResult() const noexcept { return levelsResult; }
    void finishListening();   // also what the buffer filling up does
    void applyProposal();
    void cancelLevels();
    juce::Component& getTitleHint() noexcept      { return titleHint; }
    juce::Rectangle<int> getTitleBounds() const noexcept { return titleBounds; }
    float getContentScale() const noexcept        { return contentScale; }

    // What the timer does: pull parameter changes made by the host into the controls, move what the audio thread
    // measured into the graph and the meters (elapsed = seconds since the last update).
    void syncFromParameters();
    void updateMeters (double elapsedSeconds);

    // audio-plugins#372: the Output Trim tooltip while Auto Gain has the knob greyed out (the wording tests read it).
    static juce::String outputTrimTipWhileAutoGain (double trimDb);

private:
    void timerCallback() override;
public:
    // For tests: the preset menu's behaviour (the same in every plugin).
    Songsmith::UI::PresetMenu::Controller<Songsmith::UserPresets>& getPresetMenu() noexcept { return *presetMenu; }
private:
    void layoutContent();
    void paintContent (juce::Graphics&);
    void refreshHistoryButtons();

    // Set Levels (audio-plugins#435). Listening only copies sound; the analysis runs on the message thread once the musician presses
    // Finish Listening, and Threshold is written only by Apply, as one Undo step.
    void beginListening();
    void updateLevelsProposal();
    bool levelsSettingsUnchanged() const;
    Comp::Calibration::Settings currentLevelsSettings() const;
    Songsmith::UI::SetLevelsButton setLevelsButton { "Set Levels" };
    Songsmith::UI::SetLevelsDialog levelsDialog;
    Comp::Calibration::Result levelsResult;
    Comp::Calibration::Settings levelsSettings;   // what the proposal was measured with

    SongsmithCompressorAudioProcessor& proc;   // not "processor": that would shadow AudioProcessorEditor::processor
    CompLookAndFeel lookAndFeel;

    struct Content final : juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        std::function<void()> onResize;
        void paint (juce::Graphics& g) override  { if (onPaint) onPaint (g); }
        void resized() override                 { if (onResize) onResize(); }
    } content;
    float contentScale = 1.0f;

    juce::TooltipWindow tooltips { &content, 600 };

    Comp::DynamicsGraph graph;
    juce::TextButton pauseButton { "Pause" };

    // The floating panel and everything in it.
    Songsmith::UI::FloatingPanel panel;
    juce::Slider thresholdSlider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider ratioSlider     { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider attackSlider    { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider releaseSlider   { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider kneeSlider      { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider makeupSlider    { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider mixSlider       { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label thresholdLabel, ratioLabel, attackLabel, releaseLabel, kneeLabel, makeupLabel, mixLabel;
    juce::TextButton autoMakeupButton { "Auto Makeup" };
    juce::ComboBox modelBox;   // songsmithstudio#23: the one model selector, replacing the Analog Warmth button and its model dropdown
    std::unique_ptr<juce::ParameterAttachment> warmthModelAttachment, warmthSwitchAttachment;
    int shownLook = 0;
    void refreshLook();   // the dropdown, its tooltip, and the toolbox colours, from the parameters (also for automation and restored sessions)

    juce::TextButton bypassButton { "Bypass" }, undoButton { "Undo" }, redoButton { "Redo" };
    Songsmith::UI::PresetMenu::PresetBox presetBox;   // audio-plugins#402: Up and Down step through the starting points
    std::unique_ptr<Songsmith::UI::PresetMenu::Controller<Songsmith::UserPresets>> presetMenu;   // audio-plugins#402: after presetBox, so it goes first
    Songsmith::ConfigRow::Controls configRow;   // audio-plugins#401
    juce::Rectangle<int> titleBounds;   // the product name, painted

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> thresholdAttachment, ratioAttachment, attackAttachment,
                                                                          releaseAttachment, kneeAttachment, makeupAttachment, mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoMakeupAttachment, bypassAttachment;

    // Right edge: the Gain Reduction bar (how much the compressor is turning the level down) and the Songsmith EQ's
    // output meter (sample peak, CLIP warning and the signed held peak).
    // songsmithstudio#16: the suite's Output panel: Gain Reduction, the Output meter, a compact Output Trim and Auto Gain.
    Songsmith::UI::OutputPanel outputPanel { true };
    Songsmith::UI::GainReductionBar& reductionMeter = outputPanel.getMeters().getReduction();
    Songsmith::UI::OutputMeterDisplay& outputMeter = outputPanel.getMeters().getOutput();
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputTrimAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAttachment;

    // audio-plugins#372: the Output Trim tooltip, and the one shown while Auto Gain has the knob greyed out.
    juce::String outputTrimTip;
    double trimTipValue = 0.0;
    juce::String lastAutoGainText;

    // Latency and the optional Processing Load readout, in the strip below the controls.
    std::unique_ptr<Songsmith::Diagnostics::Bar> diagnostics;

    // A transparent hit target over the painted title; hovering it shows what the plugin does.
    Songsmith::Guidance::TitleHint titleHint { JucePlugin_Name };

    double lastTimerTime = 0.0;
    bool constructed = false;   // resized() only saves the size once the saved one is applied

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongsmithCompressorAudioProcessorEditor)
};
