#include "PluginEditor.h"
#include "../../shared/Source/SongsmithGrain.h"

using namespace BusComp;
using namespace BusComp::UI;

namespace
{
    constexpr int designWidth = EditorLayout::designWidth, contentHeight = EditorLayout::contentHeight, footerHeight = EditorLayout::footerHeight;
    constexpr int designHeight = EditorLayout::designHeight;

    juce::String dbText (float v) { return (v > 0.005f ? "+" : "") + juce::String (v, 1) + " dB"; }
    juce::String dialText (float v) { return (v > 0.005f ? "+" : "") + juce::String (juce::roundToInt (v * 2.0f) * 0.5f, 1) + " dB"; }

    std::vector<std::pair<float, juce::String>> stepMarks (const juce::StringArray& names)
    {
        std::vector<std::pair<float, juce::String>> m;
        for (int i = 0; i < names.size(); ++i)
            m.push_back ({ (float) i, names[i].upToFirstOccurrenceOf (" ", false, false) });   // the unit is in the value text below
        return m;
    }

    BusKnob::Formatter stepText (const juce::StringArray& names)
    {
        return [names] (float v) { return names[juce::jlimit (0, names.size() - 1, juce::roundToInt (v))]; };
    }

    // Layout, in design units (EditorLayout::designWidth x EditorLayout::designHeight). songsmithstudio#10: the control panel at the left
    // (Threshold and Make-up Gain on top, Attack, Release and Ratio below), the metering zone at the right.
    // audio-plugins#371: the needle gain reduction meter, with its numeric readout under it, centred down the metering zone.
    // audio-plugins#393: Set Levels and its target sit in a row under the readout, so the three are centred together.
    constexpr int meterHeight = 190, readoutHeight = 28, levelsRowHeight = 26, levelsRowGap = 6;
    constexpr int rs = EditorLayout::rowShift;   // everything on the panels sits this much lower, under the configuration row
    const juce::Rectangle<int> meterArea { EditorLayout::wellX + 16, EditorLayout::wellY + (EditorLayout::wellHeight - meterHeight - readoutHeight - levelsRowGap - levelsRowHeight) / 2, 240, meterHeight };
    const juce::Rectangle<int> levelsRow { meterArea.getX(), meterArea.getBottom() + readoutHeight + levelsRowGap, meterArea.getWidth(), levelsRowHeight };
    constexpr int setLevelsWidth = 100, targetCaptionWidth = 50, targetFieldWidth = 76;
    const juce::Rectangle<int> thresholdArea { 36, 70 + rs, 250, 190 }, makeupArea { 302, 70 + rs, 250, 190 };
    const juce::Rectangle<int> attackArea { 36, 270 + rs, 172, 150 }, releaseArea { 208, 270 + rs, 172, 150 }, ratioArea { 380, 270 + rs, 172, 150 };

    // audio-plugins#393: the metering zone has the control panel's brushed grain too, so the two zones read as one console.
    struct WellGrain : Songsmith::UI::BrushedGrain
    {
        WellGrain() : BrushedGrain (juce::Rectangle<float> ((float) EditorLayout::wellX, (float) EditorLayout::wellY,
                                                            (float) (EditorLayout::wellRight - EditorLayout::wellX), (float) EditorLayout::wellHeight)) {}
    };

    // The control panel's fine brushed-metal grain (shared with the other plugins). Built once; the same grain every time.
    struct Grain : Songsmith::UI::BrushedGrain
    {
        Grain() : BrushedGrain (juce::Rectangle<float> ((float) EditorLayout::panelX, (float) EditorLayout::panelY,
                                                        (float) EditorLayout::panelWidth, (float) EditorLayout::panelHeight)) {}
    };

    void drawScrew (juce::Graphics& g, juce::Point<float> c, float slotAngle)
    {
        const float r = 4.6f;
        g.setGradientFill (juce::ColourGradient (Colours::panelLight.brighter (0.35f), c.x - r, c.y - r,
                                                 Colours::recess, c.x + r, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
        g.setColour (Colours::recess.withAlpha (0.9f));
        g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, 0.8f);
        g.drawLine ({ c.getPointOnCircumference (r - 1.2f, slotAngle), c.getPointOnCircumference (r - 1.2f, slotAngle + juce::MathConstants<float>::pi) }, 1.3f);
    }
}

//==============================================================================
BusKnob::BusKnob (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& n,
                  std::vector<std::pair<float, juce::String>> scaleMarks, Formatter format, float size)
    : name (n), marks (std::move (scaleMarks)), formatter (std::move (format)), dialSize (size),
      attachment (state, paramId, slider)
{
    auto* p = state.getParameter (paramId);
    slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    slider.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
    slider.setMouseDragSensitivity (220);
    slider.setTitle (name);
    slider.getProperties().set (Songsmith::UI::LookAndFeelBase::valueArcProperty, false);   // the printed scale shows the value
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void BusKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (22);
    r.removeFromBottom (24);
    const int side = juce::jmin (r.getWidth(), r.getHeight());
    const int size = juce::roundToInt ((float) side * dialSize);   // room for the printed scale
    slider.setBounds (juce::Rectangle<int> (size, size).withCentre (r.getCentre()));
}

void BusKnob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::text);
    g.setFont (font (Type::heading, Weight::SemiBold));
    g.drawText (name, r.removeFromTop (20.0f), juce::Justification::centred);

    g.setFont (numbers (Type::control));
    g.drawText (getValueText(), r.removeFromBottom (20.0f), juce::Justification::centred);

    // Printed scale around the knob.
    const auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    const float radius = sb.getWidth() * 0.5f;
    const auto params = slider.getRotaryParameters();
    const auto range = slider.getNormalisableRange();
    g.setFont (numbers (Type::caption, Weight::Medium));
    for (const auto& [value, label] : marks)
    {
        const float pos = (float) range.convertTo0to1 (value);
        const float angle = params.startAngleRadians + pos * (params.endAngleRadians - params.startAngleRadians);
        g.setColour (Colours::textDim);
        g.drawLine ({ c.getPointOnCircumference (radius + 2.0f, angle), c.getPointOnCircumference (radius + 6.0f, angle) }, 1.2f);
        const auto t = c.getPointOnCircumference (radius + 16.0f, angle);
        g.drawText (label, juce::Rectangle<float> (28.0f, 14.0f).withCentre (t), juce::Justification::centred);
    }
}

//==============================================================================
SongsmithBusCompressorEditor::SongsmithBusCompressorEditor (SongsmithBusCompressorProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p),
      thresholdKnob (p.apvts, thresholdId, "Threshold",
                     { { -15.0f, "-15" }, { -10.0f, "-10" }, { -5.0f, "-5" }, { 0.0f, "0" }, { 5.0f, "+5" }, { 10.0f, "+10" } }, [] (float v) { return dialText (v); }, 0.62f),
      ratioKnob (p.apvts, ratioId, "Ratio", stepMarks (ratioNames()), stepText (ratioNames())),
      attackKnob (p.apvts, attackId, "Attack", stepMarks (attackNames()), stepText (attackNames())),
      releaseKnob (p.apvts, releaseId, "Release", stepMarks (releaseNames()), stepText (releaseNames())),
      makeupKnob (p.apvts, makeupId, "Make-up Gain", { { 0.0f, "0" }, { 5.0f, "5" }, { 10.0f, "10" }, { 15.0f, "15" } }, [] (float v) { return dbText (v); }, 0.62f),
      bypassAttachment (p.apvts, bypassId, bypassButton)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    for (auto* knob : { &thresholdKnob, &ratioKnob, &attackKnob, &releaseKnob, &makeupKnob })
        content.addAndMakeVisible (*knob);

    thresholdKnob.slider.setTooltip ("Threshold: the level where the compressor starts turning the sound down. Turn it down and more of the sound is "
                                     "compressed. Double-click for the default.");
    ratioKnob.slider.setTooltip ("Ratio: how firmly the sound above the threshold is turned down. 2:1 is gentle, 4:1 is firm and 10:1 is very firm. "
                                 "Double-click for the default.");
    attackKnob.slider.setTooltip ("Attack: how quickly the compressor reacts to a loud sound. A slower attack lets more of the first hit through, "
                                  "so drums keep their punch. Double-click for the default.");
    releaseKnob.slider.setTooltip ("Release: how quickly the compressor lets go after a loud sound. Auto adjusts the speed to the music: quick after "
                                   "a short hit, slower after a long loud passage. Double-click for the default.");
    makeupKnob.slider.setTooltip ("Make-up Gain: the level added after compressing. Turn it up to bring the sound back to the level it had before. "
                                  "Double-click for the default.");

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip ("Bypass: the sound passes through untouched");
    bypassButton.setTitle ("Bypass");
    Songsmith::UI::styleBypassButton (bypassButton);   // the suite's Bypass red
    content.addAndMakeVisible (bypassButton);

    meter.setTooltip ("Gain Reduction: how much the compressor is turning the level down, in decibels. The needle rests at 0 on the right and swings left as the compressor works; 1 to 4 dB is typical gentle glue on a mix.");
    meter.setTitle ("Gain Reduction");
    content.addAndMakeVisible (meter);
    meterColumn.getOutput().setTooltip ("Output level of the left and right channels, after the compressor, Make-up Gain, Auto Gain, Output Trim and Bypass. The number under the warning is the highest sample level held for 1.5 seconds. "
                                        "This is sample peak, not true peak. Nothing to do unless the clip warning lights: then lower Make-up Gain or Output Trim. Click to clear the held number.");
    outputTrimAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, BusComp::outputTrimId, outputPanel.getTrim());
    autoGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, BusComp::autoGainId, outputPanel.getAutoGain());
    outputPanel.getTrim().textFromValueFunction = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; };
    outputPanel.getTrim().valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.-+").getDoubleValue(); };
    outputPanel.getTrim().setTextBoxIsEditable (true);
    outputPanel.getTrim().setRange (BusComp::minOutputTrimDb, BusComp::maxOutputTrimDb, 0.1);
    outputPanel.getTrim().updateText();
    outputPanel.setAutoGainExplanation ("It compares the loudness going in with the loudness coming out of the compressor, Make-up Gain included, and corrects the difference by up to 12 dB either way, so compressing harder is not judged better just because it is louder.");
    content.addAndMakeVisible (outputPanel);
    inputMeterDisplay.setTooltip ("Input level of the left and right channels, before the compressor. The number under the warning is the highest sample level held "
                                  "for 1.5 seconds. This is sample peak, not true peak. Nothing to do unless the clip warning lights: then lower the level coming in "
                                  "from the track. Click to clear the held number.");
    inputMeterDisplay.setTitle ("Input level");
    content.addAndMakeVisible (inputMeterDisplay);

    // audio-plugins#393: the metering zone and the Output section are in the control panel's brushed graphite, not a black box. The
    // meters' scales and numbers are printed in a light ink that reads on it (4.5:1 or more).
    outputPanel.setOnPlate (Colours::text, Colours::plateInkDim);
    inputMeterDisplay.setInk (Colours::text, Colours::plateInkDim);

    // audio-plugins#393: the configuration row under the title bar, outside the textured panels: Dither, then Oversampling under Bypass.
    ditherLabel.setText ("Dither", juce::dontSendNotification);
    ditherLabel.setFont (juce::Font (font (Type::heading, Weight::Medium)));
    ditherLabel.setColour (juce::Label::textColourId, Colours::textDim);
    ditherLabel.setJustificationType (juce::Justification::centredRight);
    ditherLabel.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (ditherLabel);
    ditherBox.addItemList (BusComp::ditherNames(), 1);
    ditherBox.setTitle ("Dither");
    ditherBox.setTooltip ("Dither: adds a very quiet noise before the output is rounded to 16 or 24 bits, so quiet fades stay smooth. "
                          "Use it only when this plugin is the last thing before your final export at that bit depth; leave it off otherwise. Off by default.");
    ditherAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, BusComp::ditherId, ditherBox);
    content.addAndMakeVisible (ditherBox);
    for (int i = 0; i < BusComp::oversamplingNames().size(); ++i)
        oversamplingBox.addItem (Songsmith::UI::Dropdown::oversamplingText (i), i + 1);
    oversamplingBox.setTitle ("Oversampling");
    oversamplingBox.setTooltip ("Oversampling: runs the compressor at two or four times the sample rate inside the plugin, so its fast gain changes add less "
                                "harshness to bright sounds. Off is how earlier versions sounded. It uses more processing power and adds a little delay, which "
                                "the plugin tells your recording program about. Nothing to do unless you want it.");
    oversamplingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, BusComp::oversamplingId, oversamplingBox);
    content.addAndMakeVisible (oversamplingBox);

    // audio-plugins#393: Set Levels under the needle meter, as in the Optical Leveller and Analog Compressor, with its target beside it.
    setLevelsButton.setTitle ("Set Levels");
    setLevelsButton.setTooltip ("Set Levels: play a typical part of your song and the plugin suggests a Threshold that gives the Target gain reduction on average. "
                                "Nothing changes until you press Apply, and Undo restores the old setting.");
    setLevelsButton.onClick = [this] { beginListening(); };
    content.addAndMakeVisible (setLevelsButton);
    targetCaption.setText ("Target", juce::dontSendNotification);
    targetCaption.setFont (juce::Font (font (Type::control, Weight::Medium)));
    targetCaption.setColour (juce::Label::textColourId, Colours::plateInkDim);
    targetCaption.setJustificationType (juce::Justification::centredRight);
    targetCaption.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (targetCaption);
    const juce::String targetTip ("Target Gain Reduction: how much Set Levels aims to turn the level down on average, in dB. -2.0 dB means 2 dB of reduction, "
                                  "gentle glue for a mix. Click to type a new value, then press Enter. Saved with the session.");
    targetField.setTitle ("Target Gain Reduction");
    targetField.setTooltip (targetTip);
    targetField.setFont (juce::Font (numbers (Type::control)));
    targetField.setJustificationType (juce::Justification::centred);
    targetField.setColour (juce::Label::textColourId, Colours::text);
    targetField.setColour (juce::Label::backgroundColourId, Colours::recess.withAlpha (0.9f));   // a recessed well: it can be typed into
    targetField.setColour (juce::Label::outlineColourId, juce::Colours::black.withAlpha (0.5f));
    targetField.setColour (juce::Label::backgroundWhenEditingColourId, Colours::recess);
    targetField.setColour (juce::Label::textWhenEditingColourId, Colours::text);
    targetField.setColour (juce::Label::outlineWhenEditingColourId, Songsmith::UI::Colours::edge);
    targetField.setEditable (false, true, false);
    targetField.onTextChange = [this]
    {
        double v = 0.0;
        if (Calibration::parseTarget (targetField.getText(), v))
            setTargetDb (v);
        else
            setTargetDb (proc.setLevelsTargetDb.load());   // not a number: keep the old value
    };
    content.addAndMakeVisible (targetField);
    levelsDialog.setAccent (Colours::accent);
    levelsDialog.applyTooltip = "Apply: set Threshold to the suggestion. Undo restores the old setting.";
    levelsDialog.finishTooltip = "Finish Listening: stop listening and see the suggested Threshold. Nothing changes until you press Apply.";
    levelsDialog.enableTarget ("Target Gain Reduction", targetTip, (double) proc.setLevelsTargetDb.load(),
                               [] (double v) { return Calibration::targetText (v); },
                               [] (const juce::String& t, double& v) { return Calibration::parseTarget (t, v); });
    levelsDialog.onFinish = [this] { finishListening(); };
    levelsDialog.onApply = [this] { applyProposal(); };
    levelsDialog.onCancel = [this] { cancelLevels(); };
    levelsDialog.onTargetEdited = [this] (double v) { setTargetDb (v); updateLevelsProposal(); };
    setTargetDb (proc.setLevelsTargetDb.load());

    // The window is resized by dragging the bottom-right corner; the size is saved with the session.
    setWantsKeyboardFocus (true);
    undoButton.setTitle ("Undo");
    redoButton.setTitle ("Redo");
    undoButton.onClick = [this] { proc.history.undo(); refreshHistoryButtons(); };
    redoButton.onClick = [this] { proc.history.redo(); refreshHistoryButtons(); };
    content.addAndMakeVisible (undoButton);
    content.addAndMakeVisible (redoButton);
    refreshHistoryButtons();
    // Keyboard order follows the title bar, left to right: preset, Undo, Redo, Bypass.
    presetBox.setExplicitFocusOrder (1);
    undoButton.setExplicitFocusOrder (2);
    redoButton.setExplicitFocusOrder (3);
    bypassButton.setExplicitFocusOrder (4);

    presetBox.setTitle ("Preset");
    presetBox.onChange = [this] { presetChosen(); };
    content.addAndMakeVisible (presetBox);
    rebuildPresetMenu();

    meter.ballistics.reset();

    diagnostics = std::make_unique<Songsmith::Diagnostics::Bar> (proc, proc.loadMeter, JucePlugin_Name);
    diagnostics->setBeforeAfter (&proc.beforeAfter);   // songsmithstudio#7
    content.addAndMakeVisible (*diagnostics);

    content.addAndMakeVisible (titleHint);   // the plugin name explains the plugin
    content.addChildComponent (levelsDialog);   // last: it floats over everything else while Set Levels is open

    layoutContent();

    // Drag-resizing keeps the design proportions. The saved width is read first: setting the limits resizes the window.
    const int savedWidth = proc.editorWidth.load();
    setResizable (true, true);
    setResizeLimits (EditorLayout::minWidth, EditorLayout::heightFor (EditorLayout::minWidth),
                     EditorLayout::maxWidth, EditorLayout::heightFor (EditorLayout::maxWidth));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) designWidth / (double) designHeight);
    const int width = EditorLayout::constrainWidth (savedWidth);
    setSize (width, EditorLayout::heightFor (width));
    constructed = true;
    syncSizeFromWidth();
    startTimerHz (30);
}

SongsmithBusCompressorEditor::~SongsmithBusCompressorEditor()
{
    stopTimer();
    diagnostics.reset();   // also stops the audio thread timing the blocks
    setLookAndFeel (nullptr);
}

// The window width is the truth; it is saved with the session.
void SongsmithBusCompressorEditor::syncSizeFromWidth()
{
    if (! constructed)
        return;
    proc.editorWidth.store (getWidth());
}

void SongsmithBusCompressorEditor::refreshHistoryButtons()
{
    Songsmith::UI::Header::refreshHistoryButtons (undoButton, redoButton, proc.history);
}

bool SongsmithBusCompressorEditor::keyPressed (const juce::KeyPress& key)
{
    const bool used = Songsmith::UI::Header::handleHistoryKey (key, proc.history);
    if (used)
        refreshHistoryButtons();
    return used;
}

void SongsmithBusCompressorEditor::resized()
{
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) designWidth,
                                                        (float) getHeight() / (float) designHeight));
    syncSizeFromWidth();
}

void SongsmithBusCompressorEditor::layoutContent()
{
    meter.setBounds (meterArea);
    outputPanel.setBounds (Songsmith::UI::OutputPanel::boundsFor (designWidth, (int) Songsmith::UI::titleBarHeight + 8 + rs, contentHeight - 12, true));
    inputMeterDisplay.setBounds (outputPanel.getX() - EditorLayout::inputMeterGap - (int) Songsmith::UI::OutputMeterDisplay::preferredWidth, outputPanel.getY(),
                                 (int) Songsmith::UI::OutputMeterDisplay::preferredWidth, outputPanel.getHeight());
    thresholdKnob.setBounds (thresholdArea);
    makeupKnob.setBounds (makeupArea);
    attackKnob.setBounds (attackArea);
    releaseKnob.setBounds (releaseArea);
    ratioKnob.setBounds (ratioArea);

    // Title bar (the same in every plugin): name | preset | Undo | Redo ... Bypass (far right).
    const auto header = Songsmith::UI::Header::layout (
        Songsmith::UI::Header::rowIn ((int) Songsmith::UI::titleInset, designWidth - 16 - (int) Songsmith::UI::titleInset,
                                      (int) Songsmith::UI::titleBarHeight),
        JucePlugin_Name);
    titleBounds = header.title;
    titleHint.setBounds (header.title);   // exactly over the painted name
    presetBox.setBounds (header.preset);
    undoButton.setBounds (header.undo);
    redoButton.setBounds (header.redo);
    bypassButton.setBounds (header.bypass);

    {   // audio-plugins#393: the configuration row: Oversampling right-aligned directly under Bypass, Dither just left of it.
        constexpr int rowY = EditorLayout::configRowY, rowH = EditorLayout::configRowHeight;
        const int osWidth = Songsmith::UI::Dropdown::place (oversamplingBox, 0, rowY, rowH);
        oversamplingBox.setTopLeftPosition (bypassButton.getRight() - osWidth, rowY);
        const int ditherWidth = Songsmith::UI::Dropdown::place (ditherBox, 0, rowY, rowH);
        const int ditherX = oversamplingBox.getX() - 8 - ditherWidth;
        ditherBox.setTopLeftPosition (ditherX, rowY);
        constexpr int ditherLabelWidth = 56;
        ditherLabel.setBounds (ditherX - 4 - ditherLabelWidth, rowY, ditherLabelWidth, rowH);
    }
    {   // audio-plugins#393: Set Levels and its Target, centred under the readout.
        const int width = setLevelsWidth + 8 + targetCaptionWidth + 4 + targetFieldWidth;
        int x = levelsRow.getCentreX() - width / 2;
        setLevelsButton.setBounds (x, levelsRow.getY(), setLevelsWidth, levelsRow.getHeight());
        x += setLevelsWidth + 8;
        targetCaption.setBounds (x, levelsRow.getY(), targetCaptionWidth, levelsRow.getHeight());
        x += targetCaptionWidth + 4;
        targetField.setBounds (x, levelsRow.getY() + 1, targetFieldWidth, levelsRow.getHeight() - 2);
    }
    levelsDialog.setBounds (0, 0, designWidth, contentHeight);
    levelsDialog.setPanelAnchor (setLevelsButton.getBounds());

    diagnostics->setBounds (0, contentHeight, designWidth, footerHeight);
}

juce::Rectangle<int> SongsmithBusCompressorEditor::getReadoutBounds() const noexcept
{
    return { meterArea.getX(), meterArea.getBottom() + 6, meterArea.getWidth(), 22 };
}

void SongsmithBusCompressorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
}

void SongsmithBusCompressorEditor::paintContent (juce::Graphics& g)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) designWidth, (float) designHeight);
    Songsmith::UI::LookAndFeelBase::drawPanel (g, r);

    // songsmithstudio#10: two zones. The control panel (graphite metal, lit from the top, with its grain, a lit edge and four screws) and the
    // recessed metering zone beside it. All vector, so it scales.
    {
        const auto panel = getControlPanelBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (Colours::consoleTop, panel.getX(), panel.getY(), Colours::consoleBottom, panel.getX(), panel.getBottom(), false));
        g.fillRoundedRectangle (panel, 10.0f);
        {
            juce::Graphics::ScopedSaveState state (g);
            juce::Path clip;
            clip.addRoundedRectangle (panel, 10.0f);
            g.reduceClipRegion (clip);
            static const Grain grain;
            grain.draw (g);
        }
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (panel.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawRoundedRectangle (panel.translated (0.0f, 1.0f).reduced (0.5f), 10.0f, 1.0f);
        const float inset = 12.0f;
        drawScrew (g, { panel.getX() + inset, panel.getY() + inset }, 0.4f);
        drawScrew (g, { panel.getRight() - inset, panel.getY() + inset }, 1.9f);
        drawScrew (g, { panel.getX() + inset, panel.getBottom() - inset }, 2.6f);
        drawScrew (g, { panel.getRight() - inset, panel.getBottom() - inset }, 0.9f);

        // A groove between the two rows of knobs.
        const float rowY = (float) attackArea.getY() - 4.0f;
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawLine (panel.getX() + 28.0f, rowY, panel.getRight() - 28.0f, rowY, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (panel.getX() + 28.0f, rowY + 1.0f, panel.getRight() - 28.0f, rowY + 1.0f, 1.0f);
    }
    {
        // audio-plugins#393: the metering zone is the same brushed graphite as the control panel (it was near-black), still sunk
        // a little into the surface so the two zones stay distinct; the meters' scales are in a light ink that reads on it.
        const auto well = getMeteringZoneBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (Colours::consoleTop.darker (0.08f), well.getX(), well.getY(), Colours::consoleBottom, well.getX(), well.getBottom(), false));
        g.fillRoundedRectangle (well, 10.0f);
        {
            juce::Graphics::ScopedSaveState state (g);
            juce::Path clip;
            clip.addRoundedRectangle (well, 10.0f);
            g.reduceClipRegion (clip);
            static const WellGrain grain;
            grain.draw (g);
        }
        // sunk into the surface: a dark upper edge and a lit lower edge
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (well.reduced (0.5f), 10.0f, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (well.getX() + 10.0f, well.getBottom() + 0.5f, well.getRight() - 10.0f, well.getBottom() + 0.5f, 1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), well.getX(), well.getY(), juce::Colours::transparentBlack, well.getX(), well.getY() + 16.0f, false));
        g.fillRoundedRectangle (well.withHeight (16.0f), 10.0f);
    }
    Songsmith::UI::LookAndFeelBase::drawTitleBar (g, r.withHeight (Songsmith::UI::titleBarHeight));
    Songsmith::UI::drawTitle (g, titleBounds.toFloat(), JucePlugin_Name, Colours::text, Colours::accent);

    // Numeric gain reduction under the needle (the needle has a quick rise and a smooth fall; this shows the value).
    g.setColour (Colours::text);
    g.setFont (numbers (Type::heading, Weight::Medium));
    g.drawText (gainReductionText (grDisplayDb),
                juce::Rectangle<float> ((float) meterArea.getX(), (float) meterArea.getBottom() + 6.0f, (float) meterArea.getWidth(), 22.0f),
                juce::Justification::centred);
}

juce::String SongsmithBusCompressorEditor::gainReductionText (float db)
{
    return "Gain Reduction " + juce::String (juce::jmax (0.0f, db), 1) + " dB";
}

void SongsmithBusCompressorEditor::advanceMeter (float seconds)
{
    levelsDialog.tick();   // audio-plugins#393: Set Levels
    if (levelsDialog.getStage() == Songsmith::UI::SetLevelsDialog::Stage::listening)
    {
        auto& cap = proc.levelCapture;
        if (! cap.isActive() && cap.getSamples() > 0)
            finishListening();   // the buffer filled up: that is enough
        else
            levelsDialog.updateListening (cap.hasHeardSound(),
                                          cap.hasHeardSound() ? "Listening: " + juce::String (cap.getSeconds(), 1) + " seconds. Play a typical part, then press Finish Listening."
                                                              : juce::String ("Waiting for audio. Start playing your song, then press Finish Listening."));
    }

    {   // The correction Auto Gain is applying is a measured fact, shown in the tooltip (the button is too small for it).
        juce::String ag ("It compares the loudness going in with the loudness coming out of the compressor, Make-up Gain included, and corrects the difference by up to 12 dB either way, so compressing harder is not judged better just because it is louder.");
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
    const float gr = proc.takeGainReductionDb();
    meter.setReading (gr, seconds);

    // The numeric readout: instant rise, about 300 ms fall.
    grDisplayDb = gr > grDisplayDb ? gr : grDisplayDb * 0.9f + gr * 0.1f;

    {
        auto& m = proc.outputMeter;
        m.readAndReset();   // the all-channel peak isn't shown; the per-channel ones are
        m.clipped.store (false, std::memory_order_relaxed);
        meterColumn.update (m.readAndResetChannel (0), m.readAndResetChannel (1), m.channels.load (std::memory_order_relaxed),
                            m.clipLatched.load (std::memory_order_relaxed), gr,
                            juce::Time::getMillisecondCounterHiRes() * 0.001, seconds);

        auto& in = proc.inputMeter;
        in.readAndReset();
        in.clipped.store (false, std::memory_order_relaxed);
        inputMeterDisplay.update (in.readAndResetChannel (0), in.readAndResetChannel (1), in.channels.load (std::memory_order_relaxed),
                                  in.clipLatched.load (std::memory_order_relaxed), juce::Time::getMillisecondCounterHiRes() * 0.001, seconds);
    }

    content.repaint (meterArea.getX(), meterArea.getY(), meterArea.getWidth(), meterArea.getHeight() + readoutHeight);
}

//==============================================================================
// Set Levels (audio-plugins#393, as in the Optical Leveller). Listening only copies sound; the analysis runs here, on the message
// thread, once the musician presses Finish Listening. Threshold is written only by Apply, as one Undo step.
void SongsmithBusCompressorEditor::setTargetDb (double reductionDb)
{
    const float v = juce::jlimit (Calibration::minTargetDb, Calibration::maxTargetDb, (float) reductionDb);
    proc.setLevelsTargetDb.store (v);
    targetField.setText (Calibration::targetText (v), juce::dontSendNotification);
    levelsDialog.setTargetValue (v);
}

bool SongsmithBusCompressorEditor::levelsSettingsUnchanged() const
{
    auto value = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    return std::abs (value (thresholdId) - levelsSettings.thresholdDial) < 0.005f
           && juce::roundToInt (value (ratioId)) == levelsSettings.ratioIndex
           && juce::roundToInt (value (attackId)) == levelsSettings.attackIndex
           && juce::roundToInt (value (releaseId)) == levelsSettings.releaseIndex;
}

void SongsmithBusCompressorEditor::beginListening()
{
    auto value = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    levelsSettings.thresholdDial = value (thresholdId);
    levelsSettings.ratioIndex = juce::roundToInt (value (ratioId));
    levelsSettings.attackIndex = juce::roundToInt (value (attackId));
    levelsSettings.releaseIndex = juce::roundToInt (value (releaseId));
    levelsResult = {};
    levelsDialog.setTargetValue (proc.setLevelsTargetDb.load());
    proc.levelCapture.start();
    levelsDialog.beginListening ("Waiting for audio. Start playing your song, then press Finish Listening.");
}

void SongsmithBusCompressorEditor::updateLevelsProposal()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::proposal)
        return;
    auto& cap = proc.levelCapture;
    const float* in[2] = { cap.channel (0), cap.channel (1) };
    levelsResult = Calibration::analyse (in, cap.getNumChannels(), cap.getSamples(), cap.getSampleRate(), levelsSettings,
                                         (float) levelsDialog.getTargetValue());
    levelsDialog.showProposal (Calibration::messageFor (levelsResult), levelsResult.usable());
}

void SongsmithBusCompressorEditor::finishListening()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::listening)
        return;
    proc.levelCapture.stop();
    if (! levelsSettingsUnchanged())
    {
        levelsResult = {};
        levelsDialog.showNotice ("Threshold, Ratio, Attack or Release changed while listening, so the result would not fit. Press Set Levels to try again.");
        return;
    }
    levelsDialog.showProposal ({}, false);   // switches to the proposal stage; the analysis fills the message
    updateLevelsProposal();
    if (! levelsResult.usable())
        levelsDialog.showNotice (Calibration::messageFor (levelsResult));   // silence or too short: nothing to apply
}

void SongsmithBusCompressorEditor::applyProposal()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::proposal || ! levelsResult.usable())
        return;
    if (! levelsSettingsUnchanged())   // never write over a change the musician or host automation made meanwhile
    {
        levelsDialog.showNotice ("Threshold, Ratio, Attack or Release changed since listening, so nothing was applied. Press Set Levels to try again.");
        return;
    }
    const auto result = levelsResult;
    proc.history.runStep ("set levels", [&]
    {
        auto* p = proc.apvts.getParameter (thresholdId);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (result.thresholdDial));
        p->endChangeGesture();
    });
    levelsResult = {};
    levelsDialog.closeNow();   // Apply is the confirmation: the panel closes at once, and the knob shows the new value
    refreshHistoryButtons();
}

void SongsmithBusCompressorEditor::cancelLevels()
{
    proc.levelCapture.stop();
    levelsResult = {};
    levelsDialog.closeNow();   // Cancel changes nothing
}

//==============================================================================
void SongsmithBusCompressorEditor::rebuildPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    const auto& factory = Presets::factory();
    presetBox.addSectionHeading ("Starting points");
    for (int i = 0; i < (int) factory.size(); ++i)
        presetBox.addItem (factory[(size_t) i].name, i + 1);

    userPresetFiles = proc.presets.getUserPresetFiles();
    if (! userPresetFiles.isEmpty())
    {
        presetBox.addSectionHeading ("Your presets");
        for (int i = 0; i < userPresetFiles.size(); ++i)
            presetBox.addItem (userPresetFiles[i].getFileNameWithoutExtension(), firstUserId + i);
    }
    presetBox.addSeparator();
    presetBox.addItem ("Save preset...", savePresetId);
    presetBox.addItem ("Open presets folder", openFolderId);

    presetBox.setText (proc.presets.currentName.isNotEmpty() ? proc.presets.currentName : juce::String ("Preset"),
                       juce::dontSendNotification);

    // The loaded starting point's listening cue is available on hover instead of as permanent text.
    juce::String tip ("Preset: choose a starting point or one of your own, or save the current settings. Loading a preset keeps the window size.");
    if (proc.presets.currentHint.isNotEmpty())
        tip << " " << proc.presets.currentHint;
    presetBox.setTooltip (tip);
}

void SongsmithBusCompressorEditor::presetChosen()
{
    const int id = presetBox.getSelectedId();
    if (id == 0)
        return;

    if (id == savePresetId)
    {
        savePresetAsync();
    }
    else if (id == openFolderId)
    {
        const auto folder = proc.presets.getUserFolder();
        folder.createDirectory();
        folder.startAsProcess();
    }
    else if (id >= firstUserId && id - firstUserId < userPresetFiles.size())
    {
        juce::String error;
        bool loaded = false;
        proc.history.runStep ("preset load", [&] { loaded = proc.presets.loadFile (userPresetFiles[id - firstUserId], error); });
        if (! loaded)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset", error);
    }
    else if (id >= 1 && id <= (int) Presets::factory().size())
    {
        proc.history.runStep ("preset load", [&] { proc.presets.loadFactory (id - 1); });
    }

    refreshHistoryButtons();
    rebuildPresetMenu();
    content.repaint();
}

void SongsmithBusCompressorEditor::savePresetAsync()
{
    saveDialog = std::make_unique<juce::AlertWindow> ("Save preset", "Name for the preset:", juce::MessageBoxIconType::NoIcon, this);
    // Starting points are read-only, so don't suggest saving over one's name.
    const auto suggested = Presets::isFactoryName (proc.presets.currentName) ? juce::String() : proc.presets.currentName;
    saveDialog->addTextEditor ("name", suggested, {});
    saveDialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveDialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<SongsmithBusCompressorEditor> (this)] (int result)
    {
        if (safe == nullptr)
            return;

        const auto name = safe->saveDialog != nullptr ? safe->saveDialog->getTextEditorContents ("name") : juce::String();
        safe->saveDialog.reset();

        if (result == 1)
        {
            if (safe->proc.presets.userPresetExists (name))
            {
                // Overwriting is allowed, but only on purpose.
                juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                                  .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                                  .withTitle ("Replace preset")
                                                  .withMessage ("A preset called \"" + name.trim() + "\" already exists. Replace it with the current settings?")
                                                  .withButton ("Replace", 1)
                                                  .withButton ("Cancel", 0)
                                                  .withAssociatedComponent (safe.getComponent()),
                                              [safe, name] (int choice)
                                              {
                                                  if (safe == nullptr || choice != 1)
                                                      return;
                                                  juce::String error;
                                                  if (! safe->proc.presets.saveAs (name, error))
                                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset", error);
                                                  safe->rebuildPresetMenu();
                                                  safe->content.repaint();
                                              });
                return;
            }

            juce::String error;
            if (! safe->proc.presets.saveAs (name, error))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset", error);
        }
        safe->rebuildPresetMenu();
        safe->content.repaint();
    }), false);
}
