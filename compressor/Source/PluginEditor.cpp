#include "PluginEditor.h"

namespace
{
    constexpr int designW = Comp::EditorLayout::designWidth, designH = Comp::EditorLayout::contentHeight;

    // The floating panel: seven knobs in a row, then the two buttons.
    constexpr int panelPad = 14, knobColumn = 86, knobCount = 7, labelH = 18, knobH = 96, buttonH = 28, panelGap = 8;
    constexpr int panelW = panelPad * 2 + knobColumn * knobCount;
    constexpr int panelH = 12 + labelH + knobH + panelGap + buttonH + 12;

    juce::String formatMs (double ms)
    {
        return juce::String (ms, ms < 1.0 ? 2 : (ms < 10.0 ? 1 : (ms < 100.0 ? 1 : 0))) + " ms";
    }
}

SongsmithCompressorAudioProcessorEditor::SongsmithCompressorAudioProcessorEditor (SongsmithCompressorAudioProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    // Read the saved size first: setting the resize limits below resizes the window.
    const int savedWidth = Comp::EditorLayout::constrainWidth (proc.editorWidth.load());

    setLookAndFeel (&lookAndFeel);
    content.setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g) { paintContent (g); };
    content.onResize = [this] { layoutContent(); };

    // The graph fills the window; the controls float over it.
    content.addAndMakeVisible (graph);
    graph.setThresholdDb (proc.getEngineParams().thresholdDb);
    graph.setTitle ("Level graph");

    pauseButton.setClickingTogglesState (true);
    pauseButton.setTooltip ("Pause: hold the graph as it is so you can look at it. Sound and meters carry on. Click again to continue");
    pauseButton.onClick = [this] { graph.setPaused (pauseButton.getToggleState()); };
    content.addAndMakeVisible (pauseButton);

    content.addAndMakeVisible (panel);
    panel.setAccent (CompColours::accent);
    panel.setTitle ("Compressor controls");
    panel.onUserMoved = [this]
    {
        const auto at = panel.getRelativePosition();
        proc.panelX.store (at.x);
        proc.panelY.store (at.y);
    };

    auto setupLabel = [this] (juce::Component& parent, juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::Font (CompColours::font (CompColours::Type::control, CompColours::Weight::Medium)));
        l.setColour (juce::Label::textColourId, CompColours::label);
        l.setInterceptsMouseClicks (false, false);
        parent.addAndMakeVisible (l);
    };
    setupLabel (panel, thresholdLabel, "Threshold");
    setupLabel (panel, ratioLabel, "Ratio");
    setupLabel (panel, attackLabel, "Attack");
    setupLabel (panel, releaseLabel, "Release");
    setupLabel (panel, kneeLabel, "Knee");
    setupLabel (panel, makeupLabel, "Makeup Gain");
    setupLabel (panel, mixLabel, "Mix");

    auto setupKnob = [this] (juce::Slider& s, const char* id, const juce::String& tip,
                             std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment,
                             std::function<juce::String (double)> text, std::function<double (const juce::String&)> parse)
    {
        s.setColour (juce::Slider::rotarySliderFillColourId, CompColours::accent);
        s.setColour (juce::Slider::textBoxOutlineColourId, CompColours::panelEdge);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 22);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
        auto* param = proc.apvts.getParameter (id);
        s.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
        s.textFromValueFunction = std::move (text);
        s.valueFromTextFunction = std::move (parse);
        s.setTooltip (tip);
        s.updateText();
        panel.addAndMakeVisible (s);
    };
    auto number = [] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getDoubleValue(); };

    setupKnob (thresholdSlider, Comp::thresholdId,
               "Threshold: the level above which the sound is turned down. Lower it to compress more of the sound. The dashed line on the graph shows it",
               thresholdAttachment, [] (double v) { return juce::String (v, 1) + " dB"; }, number);
    setupKnob (ratioSlider, Comp::ratioId,
               "Ratio: how firmly the sound above Threshold is turned down. Near 1 to 1 is very gentle; higher is firmer",
               ratioAttachment, [] (double v) { return juce::String (v, 2) + ":1"; }, number);
    setupKnob (attackSlider, Comp::attackId,
               "Attack: how quickly the turning down starts. A slower attack lets the start of each note through",
               attackAttachment, [] (double v) { return formatMs (v); }, number);
    setupKnob (releaseSlider, Comp::releaseId,
               "Release: how quickly the sound returns to full level. Too short can sound jumpy; too long can dull the beat",
               releaseAttachment, [] (double v) { return formatMs (v); }, number);
    setupKnob (kneeSlider, Comp::kneeId,
               "Knee: how gradually the turning down begins around Threshold. 0 is abrupt; larger is smoother",
               kneeAttachment, [] (double v) { return juce::String (v, 1) + " dB"; }, number);
    setupKnob (makeupSlider, Comp::makeupId,
               "Makeup Gain: raises the level after compression. Switched off while Auto Makeup is on",
               makeupAttachment, [] (double v) { return juce::String (v, 1) + " dB"; }, number);
    setupKnob (mixSlider, Comp::mixId,
               "Mix: blends the compressed sound with the original. Lower it to compress in parallel",
               mixAttachment, [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; }, number);

    autoMakeupButton.setClickingTogglesState (true);
    autoMakeupButton.setTooltip ("Auto Makeup: raises the level to make up for the compression, matched for a typical level of -18 dBFS. "
                                 "Switch it off to set Makeup Gain yourself");
    autoMakeupAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, Comp::autoMakeupId, autoMakeupButton);
    panel.addAndMakeVisible (autoMakeupButton);

    // songsmithstudio#23: one model dropdown replaces the Analog Warmth button and the model dropdown beside it. Clean is the Compressor's own
    // transparent sound (Analog Warmth off); Black, Blue, Anniversary and Lindell are the Analog Compressor's four models, run by the same shared
    // code (songsmithstudio#14). Choosing one changes only the Analog Warmth and model parameters, in one Undo step; Threshold, Ratio, Attack,
    // Release, Knee, Makeup Gain and Mix are never touched. An older session saved with Analog Warmth on and no model shows "Classic".
    modelBox.addItem ("Clean", 1);
    for (int i = 0; i < Songsmith::AnalogModels::numModels; ++i)
        modelBox.addItem (Songsmith::AnalogModels::modelLabelTable[i], i + 2);
    // audio-plugins#435: Set Levels, beside the Model dropdown at the left of the same row, nearest the Threshold knob it sets.
    setLevelsButton.setTitle ("Set Levels");
    setLevelsButton.setTooltip ("Set Levels: choose what you are compressing and a target, play the loudest section of your song, and the plugin suggests a Threshold "
                                "that gives that much gain reduction on the loudest peaks. Nothing changes until you press Apply, and Undo restores the old setting.");
    setLevelsButton.onClick = [this]
    {
        levelsDialog.setPanelAnchor (content.getLocalArea (&setLevelsButton, setLevelsButton.getLocalBounds()));   // the panel can be dragged
        levelsDialog.beginSetup();
    };
    panel.addAndMakeVisible (setLevelsButton);
    modelBox.setTitle ("Model");
    modelBox.setTextWhenNothingSelected ("Classic");
    modelBox.onChange = [this]
    {
        const int i = modelBox.getSelectedItemIndex();   // 0 Clean, 1 to 4 the models
        if (i >= 0)
            proc.chooseLook (i);
    };
    panel.addAndMakeVisible (modelBox);
    warmthModelAttachment = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (Comp::warmthModelId), [this] (float) { refreshLook(); });
    warmthSwitchAttachment = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter (Comp::warmthId), [this] (float) { refreshLook(); });
    refreshLook();

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip ("Bypass: the sound passes through untouched");
    Songsmith::UI::styleBypassButton (bypassButton);   // the suite's Bypass red
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, Comp::bypassId, bypassButton);
    content.addAndMakeVisible (bypassButton);

    // The preset selector sits in the title bar after the product name, as in the other plugins. audio-plugins#402: the suite's menu
    // (Save, Save As, Delete, Reveal preset folder; Starting Points by use; your presets), as in Songsmith EQ.
    {
        Songsmith::UI::PresetMenu::Hooks h;
        h.numFactory = [] { return (int) Comp::getPresets().size(); };
        h.factoryName = [] (int i) { return juce::String (Comp::getPresets()[(size_t) i].name); };
        h.loadFactory = [this] (int i) { proc.applyPreset (i); };
        h.groups = [] { return Comp::menuGroups(); };
        h.isFactoryName = [] (const juce::String& n) { return Comp::isFactoryName (n); };
        h.undoStep = [this] (const juce::String& name, std::function<void()> f) { proc.history.runStep (name, f); };
        h.afterChange = [this] { syncFromParameters(); refreshHistoryButtons(); };
        h.tooltip = "Preset: choose a starting point for a kind of sound, then adjust Threshold by ear, or one of your own. Loading one keeps the window size.";
        presetMenu = std::make_unique<Songsmith::UI::PresetMenu::Controller<Songsmith::UserPresets>> (presetBox, proc.presets, *this, std::move (h));
    }
    content.addAndMakeVisible (presetBox);

    setWantsKeyboardFocus (true);
    undoButton.setTitle ("Undo");
    redoButton.setTitle ("Redo");
    undoButton.onClick = [this] { proc.history.undo(); syncFromParameters(); refreshHistoryButtons(); };
    redoButton.onClick = [this] { proc.history.redo(); syncFromParameters(); refreshHistoryButtons(); };
    content.addAndMakeVisible (undoButton);
    content.addAndMakeVisible (redoButton);
    refreshHistoryButtons();
    presetBox.setExplicitFocusOrder (1);
    undoButton.setExplicitFocusOrder (2);
    redoButton.setExplicitFocusOrder (3);
    bypassButton.setExplicitFocusOrder (4);

    // audio-plugins#401: the configuration row under the title bar, outside the graph: Dither, then Oversampling under Bypass.
    configRow.setUp (content, proc.apvts, Comp::ditherId, Comp::oversamplingId,
                     Songsmith::ConfigRow::oversamplingTooltip ("compressor", "its fast gain changes and Analog Warmth add less harshness to bright sounds"));

    reductionMeter.setTooltip ("Gain Reduction: how much the compressor is turning the level down right now, 0 to 24 dB. "
                               "This is the reduction alone; Makeup Gain is separate and is not subtracted");
    outputMeter.setTooltip ("Output level for each channel, after compression, Makeup Gain, Analog Warmth, Auto Gain, Output Trim, Mix and Bypass. "
                            "The number under the clip warning is the highest sample level held for 1.5 seconds: negative means below 0 dBFS, "
                            "positive means over it and is red. The warning lights when a sample reaches 0 dBFS and stays lit while "
                            "sound continues. This is sample peak, not true peak. Click to clear the held number");
    outputTrimAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, Comp::outputTrimId, outputPanel.getTrim());
    autoGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, Comp::autoGainId, outputPanel.getAutoGain());
    outputPanel.getTrim().textFromValueFunction = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; };
    outputPanel.getTrim().valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.-+").getDoubleValue(); };
    outputPanel.getTrim().setTextBoxIsEditable (true);
    outputPanel.getTrim().setRange (Comp::minOutputTrimDb, Comp::maxOutputTrimDb, 0.1);
    outputPanel.getTrim().updateText();
    outputPanel.setAutoGainExplanation ("It compares the loudness going in with the loudness coming out of the compressor and corrects the difference by up to 12 dB either way. With Auto Makeup on, the level is already matched, so you rarely need both.");
    outputTrimTip = outputPanel.getTrim().getTooltip();   // audio-plugins#372: kept for when Auto Gain is off again
    content.addAndMakeVisible (outputPanel);

    diagnostics = std::make_unique<Songsmith::Diagnostics::Bar> (proc, proc.loadMeter, JucePlugin_Name);
    diagnostics->setBeforeAfter (&proc.beforeAfter);   // songsmithstudio#7
    content.addAndMakeVisible (*diagnostics);
    content.addAndMakeVisible (titleHint);   // the plugin name explains the plugin

    // audio-plugins#435: the Set Levels dialog floats over everything while it is open (added last, so it is on top).
    levelsDialog.setAccent (CompColours::accent);
    levelsDialog.applyTooltip = "Apply: set Threshold to the suggestion. Undo restores the old setting.";
    levelsDialog.finishTooltip = "Finish Listening: stop listening and see the suggested Threshold. Nothing changes until you press Apply.";
    levelsDialog.enableTarget ("Target Peak Gain Reduction",
                               "Target peak gain reduction: the most gain reduction you want on the loudest peaks, in dB. It is not the average and not the output level. "
                               "Click the number to type a value, then press Enter. Changing it here recalculates from what you played.",
                               (double) Comp::Calibration::defaultTargetDb,
                               [] (double v) { return Comp::Calibration::targetText (v); },
                               [] (const juce::String& t, double& v)
                               {
                                   return Songsmith::LevelTargets::parseReduction (t, 1.0, (double) Comp::Calibration::minTargetDb,
                                                                                   (double) Comp::Calibration::maxTargetDb, v).isEmpty();
                               });
    levelsDialog.setTargetCheck ([] (const juce::String& t)
    {
        double unused = 0.0;
        return Songsmith::LevelTargets::parseReduction (t, 1.0, (double) Comp::Calibration::minTargetDb, (double) Comp::Calibration::maxTargetDb, unused);
    });
    levelsDialog.enableSetup (Comp::Calibration::levelProfile());
    levelsDialog.getSetup().setGuidanceHeight (62);
    levelsDialog.onStart = [this] { beginListening(); };
    levelsDialog.onFinish = [this] { finishListening(); };
    levelsDialog.onApply = [this] { applyProposal(); };
    levelsDialog.onCancel = [this] { cancelLevels(); };
    levelsDialog.onTargetEdited = [this] (double) { updateLevelsProposal(); };
    content.addChildComponent (levelsDialog);

    // What the audio thread has already measured is old: start the graph from now.
    proc.graphFifo.clear();
    syncFromParameters();

    setResizable (true, true);
    setResizeLimits (Comp::EditorLayout::minWidth, Comp::EditorLayout::heightFor (Comp::EditorLayout::minWidth),
                     Comp::EditorLayout::maxWidth, Comp::EditorLayout::heightFor (Comp::EditorLayout::maxWidth));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Comp::EditorLayout::designWidth / Comp::EditorLayout::designHeight);

    setSize (savedWidth, Comp::EditorLayout::heightFor (savedWidth));
    constructed = true;

    lastTimerTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz (30);
}

SongsmithCompressorAudioProcessorEditor::~SongsmithCompressorAudioProcessorEditor()
{
    stopTimer();
    diagnostics.reset();   // also stops the audio thread timing the blocks
    content.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void SongsmithCompressorAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (CompColours::background);
}

void SongsmithCompressorAudioProcessorEditor::resized()
{
    contentScale = (float) getWidth() / (float) Comp::EditorLayout::designWidth;
    content.setBounds (0, 0, Comp::EditorLayout::designWidth, Comp::EditorLayout::designHeight);
    content.setTransform (juce::AffineTransform::scale (contentScale));
    if (constructed)
        proc.editorWidth.store (getWidth());
}

//==============================================================================
void SongsmithCompressorAudioProcessorEditor::layoutContent()
{
    // Title bar, the same in every plugin: name | preset | Undo | Redo ... Bypass (far right).
    {
        const auto header = Songsmith::UI::Header::layout (
            Songsmith::UI::Header::rowIn ((int) Songsmith::UI::titleInset, designW - 16 - (int) Songsmith::UI::titleInset,
                                          (int) Songsmith::UI::titleBarHeight),
            JucePlugin_Name);
        titleBounds = header.title;
        titleHint.setBounds (header.title);
        presetBox.setBounds (header.preset);
        undoButton.setBounds (header.undo);
        redoButton.setBounds (header.redo);
        bypassButton.setBounds (header.bypass);
        configRow.place (header.bypass.getRight(), Comp::EditorLayout::configRowY, Comp::EditorLayout::configRowHeight);   // audio-plugins#401
    }

    // Right edge: the suite's Output panel (songsmithstudio#16), full height at the far right: Gain Reduction and the Output meter,
    // then a compact Output Trim and Auto Gain.
    const int top = (int) Songsmith::UI::titleBarHeight + 8 + Comp::EditorLayout::rowShift, bottom = designH - 12, height = bottom - top;
    outputPanel.setBounds (Songsmith::UI::OutputPanel::boundsFor (designW, top, bottom, true));

    // The graph fills the rest.
    const juce::Rectangle<int> graphArea (16, top, Songsmith::UI::OutputPanel::contentRightEdge (designW, true) - 16, height);
    graph.setBounds (graphArea);
    pauseButton.setBounds (graphArea.getRight() - 70, graphArea.getY() + 6, 64, 24);

    // The floating panel: fixed size, kept whole inside the graph, and back where the musician left it.
    panel.setSize (panelW, panelH);
    panel.setLimits (graphArea.reduced (8));
    panel.setRelativePosition ({ proc.panelX.load(), proc.panelY.load() });

    const int knobTop = 12 + labelH;
    int x = panelPad;
    auto place = [&] (juce::Label& label, juce::Slider& knob)
    {
        label.setBounds (x, 12, knobColumn, labelH);
        knob.setBounds (x + 3, knobTop, knobColumn - 6, knobH);
        x += knobColumn;
    };
    place (thresholdLabel, thresholdSlider);
    place (ratioLabel, ratioSlider);
    place (attackLabel, attackSlider);
    place (releaseLabel, releaseSlider);
    place (kneeLabel, kneeSlider);
    place (makeupLabel, makeupSlider);
    place (mixLabel, mixSlider);

    // Auto Makeup sits under Makeup Gain, the knob it switches off.
    const int buttonTop = knobTop + knobH + panelGap;
    autoMakeupButton.setBounds (panelPad + knobColumn * 5 - 10, buttonTop, 112, buttonH);
    Songsmith::UI::Dropdown::place (modelBox, panelPad, buttonTop, buttonH);
    setLevelsButton.setBounds (modelBox.getRight() + 10, buttonTop, Songsmith::UI::SetLevelsButton::widthToFit ("Set Levels"), buttonH);
    levelsDialog.setBounds (0, 0, designW, designH);

    diagnostics->setBounds (0, designH, designW, Comp::EditorLayout::footerHeight);
}

void SongsmithCompressorAudioProcessorEditor::paintContent (juce::Graphics& g)
{
    const auto area = juce::Rectangle<float> ((float) designW, (float) Comp::EditorLayout::designHeight);
    Songsmith::UI::LookAndFeelBase::drawPanel (g, area);
    Songsmith::UI::LookAndFeelBase::drawTitleBar (g, area.withHeight (Songsmith::UI::titleBarHeight));
    Songsmith::UI::drawTitle (g, titleBounds.toFloat(), JucePlugin_Name, CompColours::text, CompColours::accent);
}

//==============================================================================
// Shows the model in use (Clean, a model, or "Classic"), its own tooltip, and gives the toolbox the model's colours. Called for every way the
// parameters can change: the dropdown, host automation, Undo and a restored session.
void SongsmithCompressorAudioProcessorEditor::refreshLook()
{
    const bool on = proc.isWarmthOn();
    const bool classic = on && proc.isWarmthClassic();
    const int model = proc.getWarmthModelIndex();
    shownLook = ! on ? 0 : classic ? -1 : model + 1;
    modelBox.setSelectedItemIndex (shownLook < 0 ? -1 : shownLook, juce::dontSendNotification);
    modelBox.setTooltip (shownLook == 0 ? juce::String ("Clean: the compressor with no analogue colour. Choose Black, Blue, Anniversary or Lindell for the Songsmith Analog Compressor's models of the same names. Your other settings do not change.")
                         : classic ? juce::String ("Classic: the Analog Warmth sound this session was saved with, from before the models were added. Choose a model to replace it.")
                                   : juce::String (Songsmith::AnalogModels::modelTooltipTable[juce::jlimit (0, Songsmith::AnalogModels::numModels - 1, model)]));

    // The toolbox takes the model's colours at once: its surface and outline, the knob rings and the lit buttons. The meters, the graph, the
    // title and everything outside the toolbox keep the Compressor's own look. Clean (and the classic sound) keep the Compressor's teal.
    const auto theme = Songsmith::UI::ModelTheme::forLook (shownLook < 0 ? 0 : shownLook);
    panel.setTheme (theme);
    panel.setTextured (on);   // COMP-03: any Analog Warmth sound gives the panel the faceplates' brushed grain
    for (auto* knob : { &thresholdSlider, &ratioSlider, &attackSlider, &releaseSlider, &kneeSlider, &makeupSlider, &mixSlider })
        knob->setColour (juce::Slider::rotarySliderFillColourId, theme.accent);
    lookAndFeel.setColour (juce::TextButton::buttonOnColourId, theme.accent.withAlpha (0.85f));
    lookAndFeel.setColour (juce::Slider::trackColourId, theme.accent);
    panel.sendLookAndFeelChange();
    panel.repaint();
}

juce::String SongsmithCompressorAudioProcessorEditor::outputTrimTipWhileAutoGain (double trimDb)
{
    juce::String tip ("Output Trim: greyed out while Auto Gain is on, because Auto Gain is setting the level for you. ");
    if (std::abs (trimDb) < 0.05)
        tip << "Nothing to do; switch Auto Gain off to set the level yourself.";
    else
        tip << "Your earlier setting of " << (trimDb > 0.0 ? "+" : "") << juce::String (trimDb, 1)
            << " dB still applies after Auto Gain, so the level does not jump. Switch Auto Gain off to change it.";
    return tip;
}

void SongsmithCompressorAudioProcessorEditor::syncFromParameters()
{
    // Makeup Gain does nothing while Auto Makeup is on, so it is greyed out (its tooltip says why).
    makeupSlider.setEnabled (! autoMakeupButton.getToggleState());
    graph.setThresholdDb (proc.getEngineParams().thresholdDb);

    // audio-plugins#372: while Auto Gain is on, the Output Trim knob is greyed out and cannot be turned, so Auto Gain and
    // a manual trim are not fighting over the level. The sound path is unchanged: a trim set before keeps applying after
    // Auto Gain (the suite's Output panel contract), so switching Auto Gain on or off never makes the level jump, and
    // host automation of Output Trim still works. The tooltip says why, and what the knob is still doing.
    auto& trim = outputPanel.getTrim();
    const bool autoGainOn = proc.isAutoGainOn();
    if (trim.isEnabled() == autoGainOn || trimTipValue != trim.getValue())
    {
        trim.setEnabled (! autoGainOn);
        trim.setAlpha (autoGainOn ? 0.45f : 1.0f);
        trimTipValue = trim.getValue();
        trim.setTooltip (autoGainOn ? outputTrimTipWhileAutoGain (trimTipValue) : outputTrimTip);
    }
}

void SongsmithCompressorAudioProcessorEditor::updateMeters (double elapsedSeconds)
{
    // The graph: every column the audio thread has finished since the last call, oldest first.
    Comp::GraphColumn columns[256];
    for (int n; (n = proc.graphFifo.popAll (columns, 256)) > 0;)
        for (int i = 0; i < n; ++i)
            graph.push (columns[i]);
    graph.refreshIfChanged();

    {   // The correction Auto Gain is applying is a measured fact, shown in the tooltip (the button is too small for it).
        juce::String ag ("It compares the loudness going in with the loudness coming out of the compressor and corrects the difference by up to 12 dB either way. With Auto Makeup on, the level is already matched, so you rarely need both.");
        if (proc.isAutoGainOn())
        {
            const float db = proc.getAutoGainAppliedDb();
            ag << " Right now it is adding " << (db > 0.05f ? "+" : "") << juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) << " dB.";
        }
        if (ag != lastAutoGainText)
        {
            lastAutoGainText = ag;
            outputPanel.setAutoGainExplanation (ag);
        }
    }

    // The Gain Reduction bar and its number (a positive amount: how much the level is turned down), and the output meter, exactly as the Songsmith EQ feeds it.
    {
        auto& m = proc.outputMeter;
        m.readAndReset();   // the all-channel peak isn't shown; the per-channel ones are
        m.clipped.store (false, std::memory_order_relaxed);
        outputPanel.getMeters().update (m.readAndResetChannel (0), m.readAndResetChannel (1),
                                        m.channels.load (std::memory_order_relaxed),
                                        m.clipLatched.load (std::memory_order_relaxed),
                                        SongsmithCompressorAudioProcessor::readAndReset (proc.gainReductionDb),
                                        juce::Time::getMillisecondCounterHiRes() * 0.001, elapsedSeconds);
    }
}

void SongsmithCompressorAudioProcessorEditor::refreshHistoryButtons()
{
    Songsmith::UI::Header::refreshHistoryButtons (undoButton, redoButton, proc.history);
}

bool SongsmithCompressorAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const bool used = Songsmith::UI::Header::handleHistoryKey (key, proc.history);
    if (used)
    {
        syncFromParameters();
        refreshHistoryButtons();
    }
    return used;
}

//==============================================================================
// Set Levels (audio-plugins#435).
Comp::Calibration::Settings SongsmithCompressorAudioProcessorEditor::currentLevelsSettings() const
{
    Comp::Calibration::Settings s;
    s.params = proc.getEngineParams();
    return s;
}

bool SongsmithCompressorAudioProcessorEditor::levelsSettingsUnchanged() const
{
    return currentLevelsSettings() == levelsSettings;
}

void SongsmithCompressorAudioProcessorEditor::beginListening()
{
    levelsSettings = currentLevelsSettings();
    levelsResult = {};
    proc.levelCapture.start();
    levelsDialog.beginListening ("Waiting for audio. Start playing your song, then press Finish Listening.");
}

void SongsmithCompressorAudioProcessorEditor::updateLevelsProposal()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::proposal)
        return;
    auto& cap = proc.levelCapture;
    const float* in[2] = { cap.channel (0), cap.channel (1) };
    levelsResult = Comp::Calibration::analyse (in, cap.getNumChannels(), cap.getSamples(), cap.getSampleRate(), levelsSettings,
                                               (float) levelsDialog.getTargetValue());
    levelsDialog.showProposal (Comp::Calibration::messageFor (levelsResult), levelsResult.usable());
}

void SongsmithCompressorAudioProcessorEditor::finishListening()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::listening)
        return;
    proc.levelCapture.stop();
    if (! levelsSettingsUnchanged())
    {
        levelsResult = {};
        levelsDialog.showNotice ("A setting changed while listening, so the result would not fit. Press Set Levels to try again.");
        return;
    }
    levelsDialog.showProposal ({}, false);   // switches to the proposal stage; the analysis fills the message
    updateLevelsProposal();
    if (! levelsResult.usable())
        levelsDialog.showNotice (Comp::Calibration::messageFor (levelsResult));   // silence or too short: nothing to apply
}

void SongsmithCompressorAudioProcessorEditor::applyProposal()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::proposal || ! levelsResult.usable())
        return;
    if (! levelsSettingsUnchanged())   // never write over a change the musician or host automation made meanwhile
    {
        levelsDialog.showNotice ("A setting changed since listening, so nothing was applied. Press Set Levels to try again.");
        return;
    }
    const auto result = levelsResult;
    proc.history.runStep ("set levels", [&]
    {
        auto* p = proc.apvts.getParameter (Comp::thresholdId);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (result.thresholdDb));
        p->endChangeGesture();
    });
    levelsResult = {};
    levelsDialog.closeNow();   // Apply is the confirmation: the panel closes at once, and the knob shows the new value
    syncFromParameters();
    refreshHistoryButtons();
}

void SongsmithCompressorAudioProcessorEditor::cancelLevels()
{
    proc.levelCapture.stop();
    levelsResult = {};
    levelsDialog.closeNow();   // Cancel changes nothing
}

void SongsmithCompressorAudioProcessorEditor::timerCallback()
{
    levelsDialog.tick();
    if (levelsDialog.getStage() == Songsmith::UI::SetLevelsDialog::Stage::listening)
    {
        auto& cap = proc.levelCapture;
        if (! cap.isActive() && cap.getSamples() > 0)
            finishListening();   // the buffer filled up: that is enough
        else
            levelsDialog.updateListening (cap.hasHeardSound(),
                                          cap.hasHeardSound() ? "Listening: " + juce::String (cap.getSeconds(), 1) + " seconds. Play the loudest section, then press Finish Listening."
                                                              : juce::String ("Waiting for audio. Start playing your song, then press Finish Listening."));
    }
    refreshHistoryButtons();
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    updateMeters (juce::jlimit (0.0, 0.5, now - lastTimerTime));
    lastTimerTime = now;
    syncFromParameters();
}
