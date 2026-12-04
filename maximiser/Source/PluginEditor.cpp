#include "PluginEditor.h"
#include "../../shared/Source/SongsmithGrain.h"

namespace
{
    // The controls are laid out in the top contentHeight; the diagnostics strip sits below them.
    constexpr int designW = Max::EditorLayout::designWidth, designH = Max::EditorLayout::contentHeight;

    // The same fine brushed-metal grain as the Analog Compressor, fitted to the Maximiser's faceplate.
    // Vector paths built once with a fixed seed, so the texture is identical every time, scales with the
    // editor and is never regenerated when the meters repaint.
    struct Grain : Songsmith::UI::BrushedGrain
    {
        Grain() : BrushedGrain (juce::Rectangle<float>::leftTopRightBottom (10.0f, (float) Songsmith::UI::titleBarHeight
                                                                                    + (float) Max::EditorLayout::optionsRowHeight + 2.0f,
                                                                         (float) designW - 10.0f, (float) Max::EditorLayout::designHeight - 6.0f)) {}
    };
}

SongsmithMaximiserAudioProcessorEditor::SongsmithMaximiserAudioProcessorEditor (SongsmithMaximiserAudioProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    // Read the saved size first: setting the resize limits below resizes the window (and resized()
    // would otherwise overwrite the saved width with the minimum).
    const int savedWidth = Max::EditorLayout::constrainWidth (proc.editorWidth.load());

    setLookAndFeel (&lookAndFeel);
    content.setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g) { paintContent (g); };
    content.onResize = [this] { layoutContent(); };

    auto setupLabel = [this] (juce::Label& l, const juce::String& text, juce::Justification just = juce::Justification::centred)
    {
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (just);
        l.setFont (juce::Font (MaxColours::font (MaxColours::Type::control, MaxColours::Weight::Medium)));
        l.setColour (juce::Label::textColourId, MaxColours::label);
        l.setInterceptsMouseClicks (false, false);
        content.addAndMakeVisible (l);
    };

    setupLabel (thresholdLabel, "Threshold");
    setupLabel (ceilingLabel, "Output Ceiling");
    setupLabel (releaseLabel, "Release");
    setupLabel (inLabel, "Input");
    setupLabel (grLabel, "Gain Reduction");
    setupLabel (grValue, "0.0 dB");
    grValue.setFont (juce::Font (MaxColours::numbers (MaxColours::Type::control)));
    grValue.setColour (juce::Label::textColourId, MaxColours::text);
    setupLabel (peakLabel, "Peak", juce::Justification::centredRight);
    setupLabel (ditherLabel, "Dither", juce::Justification::centredRight);
    setupLabel (gainLabel, {});
    gainLabel.setColour (juce::Label::textColourId, MaxColours::text);
    gainLabel.setFont (juce::Font (MaxColours::numbers (MaxColours::Type::control)));

    // Threshold and Out Ceiling: driven by hand so Link only follows the user (see faderMoved).
    auto setupFader = [this] (juce::Slider& s, juce::Colour colour, const char* id, bool isThreshold)
    {
        auto* param = proc.apvts.getParameter (id);
        s.setRange (param->getNormalisableRange().start, param->getNormalisableRange().end, 0.01);
        s.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
        s.setNumDecimalPlacesToDisplay (1);
        s.setTextValueSuffix (" dB");
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 22);
        s.setColour (juce::Slider::trackColourId, colour);
        s.setColour (juce::Slider::textBoxOutlineColourId, MaxColours::panelEdge);
        s.onValueChange = [this, isThreshold] { faderMoved (isThreshold); };
        s.onDragStart = [this, isThreshold]
        {
            if (gestureDepth++ == 0)
            {
                proc.apvts.getParameter (isThreshold ? Max::thresholdId : Max::ceilingId)->beginChangeGesture();
                if (proc.linkThresholdCeiling.load())
                    proc.apvts.getParameter (isThreshold ? Max::ceilingId : Max::thresholdId)->beginChangeGesture();
            }
        };
        s.onDragEnd = [this, isThreshold]
        {
            if (--gestureDepth == 0)
            {
                proc.apvts.getParameter (Max::thresholdId)->endChangeGesture();
                proc.apvts.getParameter (Max::ceilingId)->endChangeGesture();
            }
            gestureDepth = juce::jmax (0, gestureDepth);
            juce::ignoreUnused (isThreshold);
        };
        content.addAndMakeVisible (s);
        s.sendLookAndFeelChange();   // audio-plugins#445: its value box was made before the editor's look and feel reached it; ask again, so it is the suite's readout
    };
    setupFader (thresholdSlider, MaxColours::threshold, Max::thresholdId, true);
    setupFader (ceilingSlider, MaxColours::ceiling, Max::ceilingId, false);
    thresholdSlider.setTooltip ("Threshold: how hard the sound is pushed into the limiter. Lower it to make the sound louder; the gain is Output Ceiling minus Threshold");
    ceilingSlider.setTooltip ("Output Ceiling: the highest level the output may reach (sample or true peak, see Peak)");

    linkButton.setClickingTogglesState (true);
    linkButton.setToggleState (proc.linkThresholdCeiling.load(), juce::dontSendNotification);
    linkButton.setTooltip ("Link: moving Threshold or Output Ceiling moves the other by the same amount, keeping the gain the same");
    linkButton.onClick = [this] { proc.linkThresholdCeiling.store (linkButton.getToggleState()); };
    content.addAndMakeVisible (linkButton);

    releaseSlider.setColour (juce::Slider::rotarySliderFillColourId, MaxColours::accent);
    releaseSlider.setColour (juce::Slider::textBoxOutlineColourId, MaxColours::panelEdge);
    releaseSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 22);
    releaseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, Max::releaseId, releaseSlider);
    releaseSlider.setDoubleClickReturnValue (true, (double) Max::defaultReleaseMs);
    releaseSlider.textFromValueFunction = [] (double ms)
    {
        return juce::String (ms, ms < 1.0 ? 3 : (ms < 10.0 ? 2 : (ms < 100.0 ? 1 : 0))) + " ms";
    };
    releaseSlider.valueFromTextFunction = [] (const juce::String& text) { return text.retainCharacters ("0123456789.").getDoubleValue(); };
    releaseSlider.updateText();
    content.addAndMakeVisible (releaseSlider);
    releaseSlider.sendLookAndFeelChange();   // audio-plugins#445: as the faders above

    autoReleaseButton.setClickingTogglesState (true);
    autoReleaseButton.setTooltip ("Auto Release: fast recovery after short peaks, slower and steadier on dense material");
    autoReleaseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, Max::autoReleaseId, autoReleaseButton);
    content.addAndMakeVisible (autoReleaseButton);

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip ("Bypass: the sound passes through untouched");
    Songsmith::UI::styleBypassButton (bypassButton);   // the suite's Bypass red
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, Max::bypassId, bypassButton);
    content.addAndMakeVisible (bypassButton);

    peakModeBox.addItemList (Max::getPeakModeNames(), 1);
    peakModeBox.setTooltip ("True peak (the default) also limits the peaks between samples, which is what streaming and broadcast checks measure. Sample peak limits only the samples and uses less processing power. Neither adds latency");
    peakModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, Max::peakModeId, peakModeBox);
    content.addAndMakeVisible (peakModeBox);

    ditherBox.addItemList (Max::getDitherNames(), 1);
    ditherBox.setTooltip ("Dither: adds a very quiet noise before the output is rounded to 16 or 24 bits, so quiet fades stay smooth. Use it only for the final export; leave it off otherwise");
    ditherAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, Max::ditherId, ditherBox);
    content.addAndMakeVisible (ditherBox);

    // songsmithstudio#15: the limiter can run at 2 or 4 times the rate. The wording and the width rule are the suite's (SongsmithDropdown.h).
    oversamplingBox.addItemList (Songsmith::UI::Dropdown::oversamplingItems(), 1);
    oversamplingBox.setTooltip ("Oversampling: runs the limiter at a higher rate inside the plugin, for a cleaner top end and more accurate peaks "
                                "when limiting hard. It uses more processing power and adds a little delay, which your recording software makes up for. "
                                "Off is fine for most work.");
    oversamplingBox.setTitle ("Oversampling");
    oversamplingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, Max::oversamplingId, oversamplingBox);
    content.addAndMakeVisible (oversamplingBox);

    // songsmithstudio#18: Set Levels, the Analog Compressor's and Optical Leveller's dialog with a Target LUFS
    // (named Set Levels like theirs since audio-plugins#379).
    setLevelButton.setTitle ("Set Levels");
    setLevelButton.setTooltip ("Set Levels: play your song, type the loudness you want in LUFS, and the plugin suggests a Threshold that "
                               "brings the output to it, keeping peaks under the Output Ceiling. Nothing changes until you press Apply, "
                               "and Undo restores the old setting.");
    setLevelButton.onClick = [this] { levelsDialog.beginSetup(); };   // audio-plugins#435: the choices first; Start Listening listens
    content.addAndMakeVisible (setLevelButton);
    levelsDialog.setFeatureName ("Set Levels");
    levelsDialog.setAccent (MaxColours::accent);
    levelsDialog.setExtraMessageHeight (60);   // room for the measured, target and result figures, and a caution when needed
    levelsDialog.applyTooltip = "Apply: set Threshold to the suggestion. Undo restores the old setting.";
    levelsDialog.finishTooltip = "Finish Listening: stop listening and measure what you played. Nothing changes until you press Apply.";
    levelsDialog.enableTarget ("Target LUFS",
                               "Target LUFS: the average loudness you want the output to have, measured over what you play. "
                               + Max::SetLevel::minus() + "14 is a useful reference for some streaming, not a rule. "
                               "Click the number to type a value, then press Enter.",
                               proc.setLevelTargetLufs.load(),
                               [] (double v) { return Max::SetLevel::lufsText (v); },
                               [] (const juce::String& t, double& v) { return Max::SetLevel::parseTarget (t, v); });
    levelsDialog.setTargetCheck ([] (const juce::String& t) { return Max::SetLevel::targetProblem (t); });
    levelsDialog.enableSetup (Max::SetLevel::levelProfile());
    levelsDialog.getSetup().setGuidanceHeight (68);   // the excerpt-is-not-the-whole-song advice needs a few more lines
    levelsDialog.onSetupOpening = [this] { levelsDialog.setTargetValue (proc.setLevelTargetLufs.load()); };
    levelsDialog.onStart = [this] { beginListening(); };
    levelsDialog.onFinish = [this] { finishListening(); };
    levelsDialog.onApply = [this] { applyProposal(); };
    levelsDialog.onCancel = [this] { cancelLevels(); };
    levelsDialog.onTargetEdited = [this] (double v)
    {
        proc.setLevelTargetLufs.store (v);   // kept for next time, and saved with the session
        if (levelsDialog.getStage() == Songsmith::UI::SetLevelsDialog::Stage::proposal && levelsSamples > 0)
            startAnalysis();
    };

    // Factory starting points: loading one sets the parameters (Bypass and Link stay as they are). SUI-18: the preset selector sits in
    // the title bar after the product name. audio-plugins#402: the suite's menu (Save, Save As, Delete, Reveal preset folder; Starting
    // Points; your presets), as in Songsmith EQ.
    {
        Songsmith::UI::PresetMenu::Hooks h;
        h.numFactory = [] { return (int) Max::getStartingPoints().size(); };
        h.factoryName = [] (int i) { return juce::String (Max::getStartingPoints()[(size_t) i].name); };
        h.loadFactory = [this] (int i) { proc.applyStartingPoint (i); };
        h.groups = [] { return Max::menuGroups(); };
        h.isFactoryName = [] (const juce::String& n) { return Max::isStartingPointName (n); };
        h.undoStep = [this] (const juce::String& name, std::function<void()> f) { proc.history.runStep (name, f); };
        h.afterChange = [this] { syncFromParameters(); refreshHistoryButtons(); };
        h.tooltip = "Preset: choose a conservative starting point, or one of your own. Dither stays off in all of them. Loading one keeps the window size.";
        presetMenu = std::make_unique<Songsmith::UI::PresetMenu::Controller<Songsmith::UserPresets>> (startingPointBox, proc.presets, *this, std::move (h));
    }
    content.addAndMakeVisible (startingPointBox);

    setWantsKeyboardFocus (true);
    undoButton.setTitle ("Undo");
    redoButton.setTitle ("Redo");
    undoButton.onClick = [this] { proc.history.undo(); syncFromParameters(); refreshHistoryButtons(); };
    redoButton.onClick = [this] { proc.history.redo(); syncFromParameters(); refreshHistoryButtons(); };
    content.addAndMakeVisible (undoButton);
    content.addAndMakeVisible (redoButton);
    refreshHistoryButtons();
    // Keyboard order follows the title bar, left to right: preset, Undo, Redo, Bypass.
    startingPointBox.setExplicitFocusOrder (1);
    undoButton.setExplicitFocusOrder (2);
    redoButton.setExplicitFocusOrder (3);
    bypassButton.setExplicitFocusOrder (4);

    inputMeter.setTooltip ("Input peak (click to reset)");
    reductionMeter.setTooltip ("Gain Reduction: how much the limiter is turning the level down right now, 0 to 24 dB. "
                               "This is the reduction alone; the Output Ceiling is separate");
    outputMeter.setTitle ("Output level");
    outputMeter.setTooltip ("Output level for each channel, after the limiter, Dither and Bypass. "
                            "The number under the clip warning is the highest sample level held for 1.5 seconds: negative means below 0 dBFS, "
                            "positive means over it and is red. The warning lights when a sample reaches 0 dBFS and stays lit while "
                            "sound continues. This is sample peak, not true peak, and it is separate from the Integrated LUFS loudness. "
                            "Click to clear the held number");
    for (auto* m : { (juce::Component*) &inputMeter, (juce::Component*) &reductionMeter, (juce::Component*) &outputMeter })
        content.addAndMakeVisible (*m);

    // Loudness section. A Songsmith addition (the L1 had none). It only hears audio as it plays through.
    using Just = juce::Justification;

    auto setupReading = [&] (juce::Label& caption, ReadoutLabel& value, juce::Label& unit, const char* name, float valueSize,
                             MaxColours::Weight valueWeight, const juce::String& tip)
    {
        setupLabel (caption, name, Just::centredLeft);
        setupLabel (value, juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")), Just::centredLeft);
        value.setFont (juce::Font (MaxColours::numbers (valueSize, valueWeight)));
        value.setColour (juce::Label::textColourId, MaxColours::text);
        setupLabel (unit, "LUFS", Just::centredLeft);
        unit.setFont (juce::Font (MaxColours::font (MaxColours::Type::hint)));
        value.setInterceptsMouseClicks (true, false);   // click the number to start again
        value.onClick = [this] { resetLoudness(); };
        value.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        for (auto* c : { (juce::Component*) &caption, (juce::Component*) &value, (juce::Component*) &unit })
            if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (c))
                t->setTooltip (tip);
        value.setInterceptsMouseClicks (true, false);
    };
    // MAX-09: one reading only. The tooltip is guidance, not a rule: no platform has a universal target.
    const juce::String integratedTip = juce::String (juce::CharPointer_UTF8 (
        "Integrated LUFS is the average perceived loudness of everything played since the last reset. "
        "Play the whole song through for a representative reading. "
        "Around \xe2\x88\x92" "14 LUFS is a useful reference for some streaming masters, not a rule: "
        "different music can sound best louder or quieter. Avoid clipping and judge by ear. "
        "Click the number or Reset to start measuring again; this also happens each time the host starts playing from a stop."));
    setupReading (integratedCaption, integratedValue, integratedUnit, "Integrated LUFS", MaxColours::Type::title, MaxColours::Weight::SemiBold,
                  integratedTip);
    integratedCaption.setJustificationType (juce::Justification::centred);   // audio-plugins#379: centred in the group between the faders
    integratedValue.setJustificationType (juce::Justification::centredRight); // the number right beside its unit
    integratedValue.setTitle ("Integrated LUFS");   // read out by screen readers
    integratedValue.setWantsKeyboardFocus (true);   // so the tooltip and a reset by keyboard are reachable
    integratedValue.setHelpText (integratedTip);
    loudnessResetButton.setTooltip ("Reset: start measuring Integrated LUFS again. This also happens each time the host starts playing from a stop");
    loudnessResetButton.onClick = [this] { resetLoudness(); };
    content.addAndMakeVisible (loudnessResetButton);

    diagnostics = std::make_unique<Songsmith::Diagnostics::Bar> (proc, proc.loadMeter, JucePlugin_Name);
    diagnostics->setBeforeAfter (&proc.beforeAfter);   // songsmithstudio#7
    content.addAndMakeVisible (*diagnostics);

    content.addAndMakeVisible (titleHint);   // SUI-17: the plugin name explains the plugin
    content.addChildComponent (levelsDialog);   // last: it floats over everything else while Set Level is open

    showLoudness();
    syncFromParameters();

    setResizable (true, true);
    setResizeLimits (Max::EditorLayout::minWidth, Max::EditorLayout::heightFor (Max::EditorLayout::minWidth),
                     Max::EditorLayout::maxWidth, Max::EditorLayout::heightFor (Max::EditorLayout::maxWidth));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Max::EditorLayout::designWidth / Max::EditorLayout::designHeight);

    setSize (savedWidth, Max::EditorLayout::heightFor (savedWidth));
    constructed = true;

    lastTimerTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz (30);
}

SongsmithMaximiserAudioProcessorEditor::~SongsmithMaximiserAudioProcessorEditor()
{
    stopTimer();
    stopAnalysis();
    proc.levelCapture.stop();
    diagnostics.reset();   // also stops the audio thread timing the blocks
    content.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void SongsmithMaximiserAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (MaxColours::background);
}

void SongsmithMaximiserAudioProcessorEditor::resized()
{
    contentScale = (float) getWidth() / (float) Max::EditorLayout::designWidth;
    content.setBounds (0, 0, Max::EditorLayout::designWidth, Max::EditorLayout::designHeight);
    content.setTransform (juce::AffineTransform::scale (contentScale));
    if (constructed)
        proc.editorWidth.store (getWidth());
}

//==============================================================================
void SongsmithMaximiserAudioProcessorEditor::layoutContent()
{
    // Title bar (SUI-18, the same in every plugin): name | preset | Undo | Redo ... Bypass (far right).
    {
        const auto header = Songsmith::UI::Header::layout (
            Songsmith::UI::Header::rowIn ((int) Songsmith::UI::titleInset, designW - 16 - (int) Songsmith::UI::titleInset,
                                          (int) Songsmith::UI::titleBarHeight),
            JucePlugin_Name);
        titleBounds = header.title;
        titleHint.setBounds (header.title);   // SUI-17: exactly over the painted name; the preset starts 16 units after it
        startingPointBox.setBounds (header.preset);
        undoButton.setBounds (header.undo);
        redoButton.setBounds (header.redo);
        bypassButton.setBounds (header.bypass);
    }

    // audio-plugins#379: Dither | Oversampling sit on their own flat row directly under the title bar, right-aligned with
    // Bypass, Oversampling the rightmost (songsmithstudio#21), sized and spaced like the EQ's second row. Every dropdown is
    // as wide as its longest item plus the chevron and padding, and no wider (songsmithstudio#15).
    {
        const int rowY = (int) Songsmith::UI::titleBarHeight + 3, rowH = Max::EditorLayout::optionsRowHeight - 6;
        const int right = bypassButton.getRight();
        // place() sizes each box for its font at this height; then they are moved into line from the right.
        const int osWidth = Songsmith::UI::Dropdown::place (oversamplingBox, 0, rowY, rowH);
        const int ditherWidth = Songsmith::UI::Dropdown::place (ditherBox, 0, rowY, rowH);
        const int osX = right - osWidth, ditherX = osX - 8 - ditherWidth;
        oversamplingBox.setTopLeftPosition (osX, rowY);
        ditherBox.setTopLeftPosition (ditherX, rowY);
        ditherLabel.setBounds (ditherX - 4 - 56, rowY, 56, rowH);
    }

    // Main row: Input | Threshold | (Link, Set Levels, Integrated LUFS) | Output Ceiling | Release | Gain Reduction | Output,
    // below the Dither | Oversampling row. The meter and fader captions have room for two lines, so no word is shortened.
    const int top = (int) Songsmith::UI::titleBarHeight + Max::EditorLayout::optionsRowHeight + 10, labelH = 34, bottom = designH - 24;
    const int meterTop = top + labelH + 4, faderBottom = bottom;

    inLabel.setBounds (8, top, 64, labelH);
    inputMeter.setBounds (28, meterTop, 24, bottom - meterTop - 26);

    thresholdLabel.setBounds (76, top, 100, labelH);
    thresholdSlider.setBounds (86, meterTop, 80, faderBottom - meterTop);

    // audio-plugins#379: the centre group between the two faders. audio-plugins#401 moved Set Levels to the bottom: top to bottom,
    // Link (near the top, where the faders start), the Integrated LUFS reading and its Reset, then Set Levels beneath them.
    constexpr int centreX = 172, centreW = 150;
    const auto centred = [&] (int w, int y, int h) { return juce::Rectangle<int> (centreX + (centreW - w) / 2, y, w, h); };
    linkButton.setBounds (centred (56, meterTop + 12, 28));
    integratedCaption.setBounds (centred (centreW, linkButton.getBottom() + 22, 20));
    integratedValue.setBounds (centred (120, integratedCaption.getBottom() + 4, 32).withWidth (76));
    integratedUnit.setBounds (integratedValue.getRight() + 2, integratedValue.getY() + 8, 42, 20);
    loudnessResetButton.setBounds (centred (84, integratedValue.getBottom() + 8, 26));
    setLevelButton.setBounds (centred (120, loudnessResetButton.getBottom() + 22, 26));   // audio-plugins#405: compact

    ceilingLabel.setBounds (centreX + centreW + 2, top, 100, labelH);
    ceilingSlider.setBounds (ceilingLabel.getX() + 10, meterTop, 80, faderBottom - meterTop);

    // SUI-23: the far-right meter column, as in the Songsmith Compressor: the Output meter at the very edge (full
    // height), the Gain Reduction bar beside it with its number below, its bar starting level with the meter's bars.
    const int colTop = (int) Songsmith::UI::titleBarHeight + Max::EditorLayout::optionsRowHeight + 8, colBottom = designH - 12, colHeight = colBottom - colTop;
    const int meterX = designW - 16 - Songsmith::UI::OutputMeterDisplay::preferredWidth;
    outputMeter.setBounds (meterX, colTop, Songsmith::UI::OutputMeterDisplay::preferredWidth, colHeight);
    {
        const int barsTop = colTop + 46, barsBottom = colTop + colHeight - (int) Songsmith::UI::OutputMeterDisplay::bottomRow;
        constexpr int grWidth = 88, grBarWidth = 26;
        const int grX = meterX - 14 - grWidth;
        grLabel.setBounds (grX, colTop + 4, grWidth, 36);
        reductionMeter.setBounds (grX + (grWidth - grBarWidth) / 2, barsTop, grBarWidth, barsBottom - barsTop);
        grValue.setBounds (grX, barsBottom + 2, grWidth, (int) Songsmith::UI::OutputMeterDisplay::bottomRow - 4);
    }

    // Release and its settings, centred in the space between Output Ceiling and the meter column (audio-plugins#379).
    const int shift = 590 - (ceilingSlider.getRight() + Max::EditorLayout::controlsWidth) / 2;   // the group is laid out centred on 590, less shift
    const int releaseTop = top + 24;
    releaseLabel.setBounds (500 - shift, top + (labelH - 20) / 2, 180, 20);   // on the same line as the other captions
    releaseSlider.setBounds (515 - shift, releaseTop + 4, 150, 150);
    autoReleaseButton.setBounds (530 - shift, releaseSlider.getBottom() + 14, 120, 28);
    gainLabel.setBounds (490 - shift, autoReleaseButton.getBottom() + 22, 200, 22);

    // Peak decides what the Output Ceiling measures: under Release and the gain readout.
    const int boxX = 556 - shift, rowY = gainLabel.getBottom() + 12;
    peakLabel.setBounds (500 - shift, rowY, boxX - (500 - shift) - 4, 26);
    Songsmith::UI::Dropdown::place (peakModeBox, boxX, rowY, 26);

    levelsDialog.setBounds (0, 0, designW, designH);
    levelsDialog.setPanelAnchor (setLevelButton.getBounds());

    diagnostics->setBounds (0, designH, designW, Max::EditorLayout::footerHeight);
}

void SongsmithMaximiserAudioProcessorEditor::paintContent (juce::Graphics& g)
{
    const auto area = juce::Rectangle<float> ((float) designW, (float) Max::EditorLayout::designHeight);
    Songsmith::UI::LookAndFeelBase::drawPanel (g, area);

    // Faceplate: a subtle brushed grain and a lit inner edge (kept faint so captions stay legible).
    {
        static const Grain grain;
        g.setColour (juce::Colours::white.withAlpha (0.03f));
        g.fillPath (grain.light);
        g.setColour (juce::Colours::black.withAlpha (0.06f));
        g.fillPath (grain.dark);

        const float plateTop = (float) Songsmith::UI::titleBarHeight + (float) Max::EditorLayout::optionsRowHeight + 4.0f;
        const auto plate = juce::Rectangle<float> (6.0f, plateTop, (float) designW - 12.0f, area.getHeight() - plateTop - 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (plate, 8.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.drawRoundedRectangle (plate.translated (1.0f, 1.0f), 8.0f, 1.0f);
    }
    Songsmith::UI::LookAndFeelBase::drawTitleBar (g, area.withHeight (Songsmith::UI::titleBarHeight));

    Songsmith::UI::drawTitle (g, titleBounds.toFloat(), JucePlugin_Name, MaxColours::text, MaxColours::accent);

    // SUI-23: a fine vertical line sets the meter column apart from the controls (the separate loudness column and its
    // line went in audio-plugins#379).
    g.setColour (MaxColours::panelEdge);
    g.drawVerticalLine (Max::EditorLayout::controlsWidth, (float) Songsmith::UI::titleBarHeight
                                                          + (float) Max::EditorLayout::optionsRowHeight + 16.0f, (float) designH - 16.0f);

    // The Link bracket between the two faders while linked.
    if (linkButton.getToggleState())
    {
        g.setColour (MaxColours::accent.withAlpha (0.6f));
        const float y = (float) linkButton.getBounds().getCentreY();
        g.drawLine ((float) thresholdSlider.getRight() - 16.0f, y, (float) linkButton.getX(), y, 1.5f);
        g.drawLine ((float) linkButton.getRight(), y, (float) ceilingSlider.getX() + 16.0f, y, 1.5f);
    }
}

//==============================================================================
void SongsmithMaximiserAudioProcessorEditor::setParameter (const char* id, float value)
{
    auto* param = proc.apvts.getParameter (id);
    const bool ownGesture = gestureDepth == 0;
    if (ownGesture) param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 (value));
    if (ownGesture) param->endChangeGesture();
}

void SongsmithMaximiserAudioProcessorEditor::faderMoved (bool isThreshold)
{
    if (updatingFaders)
        return;

    const juce::ScopedValueSetter<bool> guard (updatingFaders, true);
    const float t = proc.getThresholdDb(), c = proc.getCeilingDb();
    const float newValue = (float) (isThreshold ? thresholdSlider : ceilingSlider).getValue();

    if (proc.linkThresholdCeiling.load())
    {
        const auto moved = Max::moveLinked (t, c, newValue, isThreshold);
        setParameter (Max::thresholdId, moved.threshold);
        setParameter (Max::ceilingId, moved.ceiling);
    }
    else
    {
        setParameter (isThreshold ? Max::thresholdId : Max::ceilingId, newValue);
    }

    // Show what the parameters ended up as (a linked move may have stopped at a range end).
    thresholdSlider.setValue (proc.getThresholdDb(), juce::dontSendNotification);
    ceilingSlider.setValue (proc.getCeilingDb(), juce::dontSendNotification);
}

void SongsmithMaximiserAudioProcessorEditor::syncFromParameters()
{
    const juce::ScopedValueSetter<bool> guard (updatingFaders, true);
    if (! thresholdSlider.isMouseButtonDown())
        thresholdSlider.setValue (proc.getThresholdDb(), juce::dontSendNotification);
    if (! ceilingSlider.isMouseButtonDown())
        ceilingSlider.setValue (proc.getCeilingDb(), juce::dontSendNotification);
    if (linkButton.getToggleState() != proc.linkThresholdCeiling.load())
        linkButton.setToggleState (proc.linkThresholdCeiling.load(), juce::dontSendNotification);

    const float gain = proc.getCeilingDb() - proc.getThresholdDb();
    gainLabel.setText ("Gain below threshold " + juce::String (gain >= 0.0f ? "+" : "") + juce::String (gain, 1) + " dB",
                       juce::dontSendNotification);
}

void SongsmithMaximiserAudioProcessorEditor::updateMeters (double elapsedSeconds)
{
    inputMeter.push (Max::gainToDb (SongsmithMaximiserAudioProcessor::readAndReset (proc.inputPeak)), elapsedSeconds);
    SongsmithMaximiserAudioProcessor::readAndReset (proc.outputPeak);   // the all-channel peak is kept for the tests; the meter uses per-channel ones
    reductionMeter.push (SongsmithMaximiserAudioProcessor::readAndReset (proc.gainReductionDb), elapsedSeconds);
    grValue.setText (juce::String (reductionMeter.getBallistics().getLevel(), 1) + " dB", juce::dontSendNotification);

    {
        auto& m = proc.outputMeter;   // exactly as the Songsmith Compressor feeds it
        m.readAndReset();
        m.clipped.store (false, std::memory_order_relaxed);
        outputMeter.update (m.readAndResetChannel (0), m.readAndResetChannel (1),
                            m.channels.load (std::memory_order_relaxed),
                            m.clipLatched.load (std::memory_order_relaxed),
                            juce::Time::getMillisecondCounterHiRes() * 0.001, elapsedSeconds);
    }

    proc.updateLoudness();
    showLoudness();
}

void SongsmithMaximiserAudioProcessorEditor::showLoudness()
{
    const auto& readings = proc.getLoudnessReadings();
    integratedValue.setText (Max::Loudness::format (readings.getIntegrated()), juce::dontSendNotification);
}

void SongsmithMaximiserAudioProcessorEditor::resetLoudness()
{
    proc.resetLoudness();   // a step finished a moment later belongs to the new pass
    showLoudness();
}

void SongsmithMaximiserAudioProcessorEditor::refreshHistoryButtons()
{
    Songsmith::UI::Header::refreshHistoryButtons (undoButton, redoButton, proc.history);
}

bool SongsmithMaximiserAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const bool used = Songsmith::UI::Header::handleHistoryKey (key, proc.history);
    if (used)
    {
        syncFromParameters();
        refreshHistoryButtons();
    }
    return used;
}

void SongsmithMaximiserAudioProcessorEditor::timerCallback()
{
    updateSetLevel();
    refreshHistoryButtons();
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    updateMeters (juce::jlimit (0.0, 0.5, now - lastTimerTime));
    lastTimerTime = now;
    syncFromParameters();
    content.repaint (linkButton.getBounds().expanded (80, 0));
}

//==============================================================================
// Set Level (songsmithstudio#18). Listening only copies the input; the measuring runs on its own thread once listening has
// finished, and nothing changes until Apply. Apply writes Threshold as one Undo step and closes the panel at once.
void SongsmithMaximiserAudioProcessorEditor::beginListening()
{
    stopAnalysis();
    levelsResult = {};
    levelsSamples = 0;
    levelsDialog.setTargetValue (proc.setLevelTargetLufs.load());
    proc.levelCapture.start();
    levelsDialog.beginListening ("Waiting for audio. Start playing your song, then press Finish Listening.");
}

void SongsmithMaximiserAudioProcessorEditor::updateSetLevel()
{
    levelsDialog.tick();
    using Stage = Songsmith::UI::SetLevelsDialog::Stage;
    if (levelsDialog.getStage() == Stage::listening)
    {
        auto& cap = proc.levelCapture;
        if (! cap.isActive() && cap.getSamples() > 0)
            finishListening();   // the buffer is full: that is enough
        else
            levelsDialog.updateListening (cap.hasHeardSound(),
                cap.hasHeardSound() ? "Listening: " + juce::String (cap.getSeconds(), 1) + " seconds. Play the whole song, or a typical "
                                      "part of it (up to " + juce::String (juce::roundToInt (cap.getMaxSeconds())) + " seconds), then press Finish Listening."
                                    : juce::String ("Waiting for audio. Start playing your song, then press Finish Listening."));
    }
    if (levelsJob != nullptr && levelsJob->done.load())
        takeAnalysisResult();
}

void SongsmithMaximiserAudioProcessorEditor::finishListening()
{
    using Stage = Songsmith::UI::SetLevelsDialog::Stage;
    if (levelsDialog.getStage() != Stage::listening)
        return;
    auto& cap = proc.levelCapture;
    cap.stop();
    levelsSamples = cap.getSamples();
    levelsChannels = cap.getNumChannels();
    levelsRate = cap.getSampleRate();
    for (int c = 0; c < 2; ++c)
    {
        const float* src = cap.channel (c);
        levelsAudio[c].assign (src, src + levelsSamples);
    }
    startAnalysis();
}

void SongsmithMaximiserAudioProcessorEditor::startAnalysis()
{
    stopAnalysis();
    levelsSettings = proc.getSetLevelSettings();
    levelsResult = {};
    levelsDialog.showProposal ("Measuring what you played" + juce::String::charToString (0x2026), false);
    levelsJob = std::make_unique<AnalysisJob> (*this, levelsSettings, levelsDialog.getTargetValue());
    levelsJob->startThread();
}

void SongsmithMaximiserAudioProcessorEditor::stopAnalysis()
{
    if (levelsJob != nullptr)
    {
        levelsJob->signalThreadShouldExit();
        levelsJob->stopThread (5000);
        levelsJob.reset();
    }
}

void SongsmithMaximiserAudioProcessorEditor::waitForSetLevelAnalysis()
{
    if (levelsJob != nullptr)
        takeAnalysisResult();
}

void SongsmithMaximiserAudioProcessorEditor::takeAnalysisResult()
{
    levelsJob->waitForThreadToExit (-1);
    levelsResult = levelsJob->result;
    levelsJob.reset();
    using S = Max::SetLevel::Status;
    if (levelsResult.status == S::stopped)
        return;
    if (levelsResult.status == S::silent || levelsResult.status == S::tooShort)
        levelsDialog.showNotice (Max::SetLevel::messageFor (levelsResult));   // nothing to measure: press Set Level again
    else
        levelsDialog.showProposal (Max::SetLevel::messageFor (levelsResult), levelsResult.usable());   // a target out of reach can be retyped here
}

void SongsmithMaximiserAudioProcessorEditor::applyProposal()
{
    using Stage = Songsmith::UI::SetLevelsDialog::Stage;
    if (levelsDialog.getStage() != Stage::proposal || ! levelsResult.usable() || levelsJob != nullptr)
        return;
    if (proc.getSetLevelSettings() != levelsSettings)   // never write over a change the musician or host automation made meanwhile
    {
        levelsDialog.showNotice ("A setting changed since measuring, so nothing was applied. Press Set Level to try again.");
        return;
    }
    const float threshold = levelsResult.thresholdDb;
    proc.history.runStep ("set level", [&]
    {
        auto* p = proc.apvts.getParameter (Max::thresholdId);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (threshold));
        p->endChangeGesture();
    });
    levelsResult = {};
    levelsDialog.closeNow();   // Apply is the confirmation: the panel closes at once, and the fader shows the new Threshold
    syncFromParameters();
    refreshHistoryButtons();
}

void SongsmithMaximiserAudioProcessorEditor::cancelLevels()
{
    proc.levelCapture.stop();
    stopAnalysis();
    levelsResult = {};
    levelsDialog.closeNow();   // Cancel changes nothing
}
