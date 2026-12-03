#include "PluginEditor.h"
#include "../../shared/Source/SongsmithGrain.h"

using namespace Opt;
using namespace Opt::UI;

namespace
{
    constexpr int designWidth = EditorLayout::designWidth, contentHeight = EditorLayout::contentHeight, footerHeight = EditorLayout::footerHeight;
    constexpr int designHeight = EditorLayout::designHeight;

    juce::String dbText (float v) { return (v > 0.005f ? "+" : "") + juce::String (v, 1) + " dB"; }

    std::vector<std::pair<float, juce::String>> marks (std::initializer_list<int> values)
    {
        std::vector<std::pair<float, juce::String>> m;
        for (int v : values)
            m.push_back ({ (float) v, juce::String (v) });
        return m;
    }

    // Layout, in design units (EditorLayout::designWidth x EditorLayout::designHeight).
    // songsmithstudio#22: everything on the faceplate sits `fs` units lower, under the Model | Oversampling row.
    constexpr int fs = Opt::EditorLayout::modeRowShift;
    const juce::Rectangle<int> gainArea           { 24, 86 + fs, 210, 240 };
    const juce::Rectangle<int> meterArea          { 254, 64 + fs, 252, 160 };
    const juce::Rectangle<int> meterModes         { 254, 232 + fs, 252, 28 };
    const juce::Rectangle<int> modeArea           { 254, 296 + fs, 252, 36 };
    const juce::Rectangle<int> peakReductionArea  { 526, 86 + fs, 210, 240 };
    // audio-plugins#421: Limit Response in one row under Peak Reduction, as Set Levels is under Gain: the name, then a bar that shows the setting.
    // audio-plugins#434: Sensitivity is a compact knob in one row under Peak Reduction, as Set Levels is under Gain.
    constexpr int limitResponseHeight = Opt::EditorLayout::sensitivityRowHeight;
    constexpr int limitResponseY = 334 + fs;
    constexpr int setLevelsWidth = 110, setLevelsHeight = 24;
    constexpr int setLevelsX = 24 + (210 - setLevelsWidth) / 2, setLevelsY = 334 + fs;   // audio-plugins#405: centred under Gain, below its value readout (was under Peak Reduction)

    // songsmithstudio#22: the configuration row directly under the title bar, outside the faceplate, sized and spaced as the
    // Analog Compressor's: "Model" and the three model buttons at the left, Oversampling right-aligned with the Output panel.
    constexpr int modeRowY = (int) Songsmith::UI::titleBarHeight + 6, modeRowHeight = Opt::EditorLayout::modeRowHeight;
    constexpr int configMargin = 16, modelLabelWidth = 52, modelButtonGap = 4, modelButtonPadding = 28;
    constexpr int plateTop = (int) Songsmith::UI::titleBarHeight + 4 + fs;

    // What each model does, on its button's tooltip, as use-case suggestions. The hardware that inspired each, and what is
    // published and what is a Songsmith choice, is in docs/engine.md "Models".
    const char* const modelTips[] = {
        "Silver: the leveller as it has always sounded. It takes about 10 ms to act, smooth and even. A good place to start for vocals and bass.",
        "Grey: a little slower to act, about 15 ms, with a softer start. The gentlest levelling; try it when Silver sounds too busy.",
        "Solid State: a solid-state optical leveller that acts much faster, in under half a millisecond, and a little more firmly. Try it for punchier control of guitars, drums and bass." };

    const char* const compressTip = "Compress: gentle, smooth levelling. A good starting point for most vocals, bass and guitars.";
    const char* const limitTip = "Limit: much firmer control that flattens the loudest sound harder than Compress. It is a stronger setting of the same smooth action, not a hard ceiling. Useful for drums and very uneven playing; "
                                 "if it sounds too obvious, go back to Compress.";

    // The faceplate's fine brushed-metal grain (shared with the other plugins). Built once; the same grain every time.
    struct Grain : Songsmith::UI::BrushedGrain
    {
        Grain() : BrushedGrain (juce::Rectangle<float>::leftTopRightBottom (10.0f, (float) plateTop - 2.0f,
                                                                         (float) designWidth - 10.0f, (float) contentHeight - 6.0f)) {}
    };

    // audio-plugins#391: the Grey model's hammered finish, a fine mottle of lighter and darker dabs instead of the brushed grain.
    // Vector paths built once from a fixed seed, so it is the same every time and scales with the editor.
    struct Hammered
    {
        juce::Path light, dark;

        Hammered()
        {
            const auto area = juce::Rectangle<float>::leftTopRightBottom (10.0f, (float) plateTop - 2.0f, (float) designWidth - 10.0f, (float) contentHeight - 6.0f);
            juce::Random random (2028);
            for (float y = area.getY(); y < area.getBottom(); y += 7.0f)
                for (float x = area.getX(); x < area.getRight(); x += 7.0f)
                {
                    const float d = 2.5f + random.nextFloat() * 4.0f;
                    const float cx = x + random.nextFloat() * 7.0f, cy = y + random.nextFloat() * 7.0f;
                    if (cx + d > area.getRight() || cy + d > area.getBottom())
                        continue;
                    (random.nextBool() ? light : dark).addEllipse (cx, cy, d, d * (0.7f + random.nextFloat() * 0.6f));
                }
        }

        void draw (juce::Graphics& g) const
        {
            g.setColour (juce::Colours::white.withAlpha (0.045f));
            g.fillPath (light);
            g.setColour (juce::Colours::black.withAlpha (0.07f));
            g.fillPath (dark);
        }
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
juce::Rectangle<float> OptModeButton::iconArea (juce::Rectangle<int> b) noexcept
{
    return juce::Rectangle<float> (7.0f, ((float) b.getHeight() - 14.0f) * 0.5f, 17.0f, 14.0f);   // in the button's own coordinates
}

void OptModeButton::paintButton (juce::Graphics& g, bool isHighlighted, bool isDown)
{
    juce::TextButton::paintButton (g, isHighlighted, isDown);

    // The picture, in the button's own coordinates, left of the label.
    const auto area = iconArea (getLocalBounds());
    const auto on = getToggleState();
    const auto ink = findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);   // the same ink as the label

    // Axes: output up the side, input along the bottom.
    g.setColour (ink.withAlpha (0.45f));
    juce::Path axes;
    axes.startNewSubPath (area.getX(), area.getY());
    axes.lineTo (area.getX(), area.getBottom());
    axes.lineTo (area.getRight(), area.getBottom());
    g.strokePath (axes, juce::PathStrokeType (1.0f));

    // The response: rises evenly up to the threshold, then bends to a shallower slope.
    const float bendX = 0.45f, bendY = 0.45f;   // as fractions of the picture, from the bottom left
    const float after = bendY + (1.0f - bendX) * slopeAfterBend (limit);
    auto at = [&] (float x, float y) { return juce::Point<float> (area.getX() + area.getWidth() * x, area.getBottom() - area.getHeight() * y); };
    juce::Path line;
    line.startNewSubPath (at (0.0f, 0.0f));
    line.lineTo (at (bendX, bendY));
    line.lineTo (at (1.0f, after));
    g.setColour (ink);
    g.strokePath (line, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
OptSensitivityKnob::OptSensitivityKnob (juce::AudioProcessorValueTreeState& state, const char* paramId)
    : attachment (state, paramId, slider)
{
    title.setText ("Sensitivity", juce::dontSendNotification);
    title.setFont (juce::Font (font (Type::heading, Weight::Medium)));
    title.setJustificationType (juce::Justification::centredRight);
    title.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (title);

    slider.setTitle ("Sensitivity");
    slider.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
    slider.setMouseDragSensitivity (180);
    slider.setDoubleClickReturnValue (true, Opt::defaultLimitResponse);   // Flat
    slider.getProperties().set (Songsmith::UI::LookAndFeelBase::valueArcProperty, false);   // the printed scale shows the value
    slider.onValueChange = [this] { valueLabel.setText (getValueText(), juce::dontSendNotification); repaint(); };
    addAndMakeVisible (slider);

    valueLabel.setText (getValueText(), juce::dontSendNotification);
    valueLabel.setFont (juce::Font (numbers (Type::control)));
    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setColour (juce::Label::textColourId, Colours::text);
    valueLabel.setColour (juce::Label::backgroundColourId, Colours::recess.withAlpha (0.9f));
    valueLabel.setColour (juce::Label::backgroundWhenEditingColourId, Colours::recess);
    valueLabel.setColour (juce::Label::textWhenEditingColourId, Colours::text);
    valueLabel.setColour (juce::Label::outlineWhenEditingColourId, Songsmith::UI::Colours::edge);
    valueLabel.setEditable (false, true, false);
    valueLabel.setTitle ("Sensitivity value");
    valueLabel.setTooltip ("Sensitivity: click the number to type a value from 0 to 100, or Flat. Escape keeps the old value.");
    valueLabel.onTextChange = [this]
    {
        if (! applyTypedText (valueLabel.getText()))
            valueLabel.setText (getValueText(), juce::dontSendNotification);
    };
    addAndMakeVisible (valueLabel);
}

bool OptSensitivityKnob::applyTypedText (const juce::String& text)
{
    if (text.trim().equalsIgnoreCase ("flat"))
    {
        slider.setValue (0.0, juce::sendNotificationSync);
        valueLabel.setText (getValueText(), juce::dontSendNotification);
        return true;
    }
    const auto digits = text.retainCharacters ("0123456789.");
    if (! digits.containsAnyOf ("0123456789"))
        return false;
    const auto range = slider.getRange();
    slider.setValue (juce::jlimit (range.getStart(), range.getEnd(), digits.getDoubleValue()), juce::sendNotificationSync);
    valueLabel.setText (getValueText(), juce::dontSendNotification);
    return true;
}

void OptSensitivityKnob::resized()
{
    auto r = getLocalBounds();
    title.setBounds (r.removeFromLeft (titleWidth));
    valueLabel.setBounds (r.removeFromRight (readoutWidth).withSizeKeepingCentre (readoutWidth, 22));
    slider.setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (r.getCentre()));
}

void OptSensitivityKnob::paint (juce::Graphics& g)
{
    auto* optLnf = dynamic_cast<Opt::UI::LookAndFeel*> (&getLookAndFeel());
    const auto look = optLnf != nullptr ? optLnf->getLook() : Opt::UI::lookFor (0);
    const float alpha = isEnabled() ? 1.0f : 0.45f;

    // Printed scale: a tick at each mark, longer at Flat, and the two ends named underneath ("Flat" and "100").
    const auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    const float radius = sb.getWidth() * 0.5f;
    const auto params = slider.getRotaryParameters();
    for (float f : scaleFractions())
    {
        const float angle = params.startAngleRadians + f * (params.endAngleRadians - params.startAngleRadians);
        g.setColour ((f == 0.0f ? look.ink : look.inkDim).withMultipliedAlpha (alpha));
        g.drawLine ({ c.getPointOnCircumference (radius + 2.0f, angle), c.getPointOnCircumference (radius + (f == 0.0f ? 7.0f : 5.0f), angle) }, 1.2f);
    }
    g.setFont (numbers (Type::caption, Weight::Medium));
    g.setColour (look.inkDim.withMultipliedAlpha (alpha));
    for (const auto& [f, text] : { std::pair<float, const char*> { 0.0f, "Flat" }, { 1.0f, "100" } })
    {
        const float angle = params.startAngleRadians + f * (params.endAngleRadians - params.startAngleRadians);
        const auto p = c.getPointOnCircumference (radius + 9.0f, angle);
        g.drawText (text, juce::Rectangle<float> (28.0f, 13.0f).withCentre ({ p.x + (f == 0.0f ? -6.0f : 6.0f), p.y + 5.0f }), juce::Justification::centred);
    }
}

//==============================================================================
OptKnob::OptKnob (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& n,
                  std::vector<std::pair<float, juce::String>> scaleMarks, Formatter format)
    : name (n), marks (std::move (scaleMarks)), formatter (std::move (format)),
      attachment (state, paramId, slider)
{
    auto* p = state.getParameter (paramId);
    slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    slider.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
    slider.setMouseDragSensitivity (220);
    slider.setTitle (name);
    slider.getProperties().set (Songsmith::UI::LookAndFeelBase::valueArcProperty, false);   // the printed scale shows the value
    slider.onValueChange = [this] { valueLabel.setText (getValueText(), juce::dontSendNotification); repaint(); };
    addAndMakeVisible (slider);

    valueLabel.setText (getValueText(), juce::dontSendNotification);
    valueLabel.setFont (juce::Font (numbers (Type::control)));
    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setColour (juce::Label::textColourId, Colours::text);
    valueLabel.setColour (juce::Label::backgroundColourId, Colours::recess.withAlpha (0.9f));   // a recessed well: it can be typed into
    valueLabel.setColour (juce::Label::backgroundWhenEditingColourId, Colours::recess);
    valueLabel.setColour (juce::Label::textWhenEditingColourId, Colours::text);
    valueLabel.setColour (juce::Label::outlineWhenEditingColourId, Songsmith::UI::Colours::edge);
    valueLabel.setEditable (false, true, false);   // a click or double-click types a value; Enter applies it and Escape cancels
    valueLabel.setTitle (name + " value");
    valueLabel.setTooltip (name + ": click the number to type an exact value, then press Enter. Escape keeps the old value.");
    valueLabel.onTextChange = [this]
    {
        if (! applyTypedText (valueLabel.getText()))
            valueLabel.setText (getValueText(), juce::dontSendNotification);   // not a number: keep the old value
    };
    addAndMakeVisible (valueLabel);
}

bool OptKnob::applyTypedText (const juce::String& text)
{
    const auto digits = text.retainCharacters ("0123456789.-+");
    if (! digits.containsAnyOf ("0123456789"))
        return false;
    const auto range = slider.getRange();
    slider.setValue (juce::jlimit (range.getStart(), range.getEnd(), digits.getDoubleValue()), juce::sendNotificationSync);
    valueLabel.setText (getValueText(), juce::dontSendNotification);   // shows the snapped, clamped value
    return true;
}

void OptKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (22);
    valueLabel.setBounds (r.removeFromBottom (24).withSizeKeepingCentre (96, 22));
    const int side = juce::jmin (r.getWidth(), r.getHeight());
    const int size = side - juce::roundToInt ((float) side * 0.32f);   // room for the printed scale
    slider.setBounds (juce::Rectangle<int> (size, size).withCentre (r.getCentre()));
}

void OptKnob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // audio-plugins#391: the name and the scale are printed in the ink of the model's faceplate.
    auto* optLnf = dynamic_cast<Opt::UI::LookAndFeel*> (&getLookAndFeel());
    const auto look = optLnf != nullptr ? optLnf->getLook() : Opt::UI::lookFor (0);
    g.setColour (look.ink);
    g.setFont (font (Type::heading, Weight::SemiBold));
    g.drawText (name, r.removeFromTop (20.0f), juce::Justification::centred);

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
        g.setColour (look.inkDim);
        g.drawLine ({ c.getPointOnCircumference (radius + 2.0f, angle), c.getPointOnCircumference (radius + 6.0f, angle) }, 1.2f);
        const auto t = c.getPointOnCircumference (radius + 18.0f, angle);
        g.drawText (label, juce::Rectangle<float> (24.0f, 14.0f).withCentre (t), juce::Justification::centred);
    }
}

//==============================================================================
SongsmithOpticalLevellerEditor::SongsmithOpticalLevellerEditor (SongsmithOpticalLevellerProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p),
      gainKnob (p.apvts, gainId, "Gain", marks ({ 0, 10, 20, 30, 40 }), [] (float v) { return dbText (v); }),
      peakReductionKnob (p.apvts, peakReductionId, "Peak Reduction", marks ({ 0, 25, 50, 75, 100 }),
                         [] (float v) { return juce::String (v, 1); }),
      sensitivityKnob (p.apvts, limitResponseId),
      modeAttachment (*p.apvts.getParameter (modeId), [this] (float v) { modeIndex = juce::roundToInt (v); refreshButtons(); }),
      modelAttachment (*p.apvts.getParameter (modelId),
                       [this] (float v)
                       {
                           modelShown = juce::jlimit (0, SongsmithOptical::numModels - 1, juce::roundToInt (v));
                           refreshModel();
                       }),
      bypassAttachment (p.apvts, bypassId, bypassButton)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    content.addAndMakeVisible (gainKnob);
    content.addAndMakeVisible (peakReductionKnob);
    gainKnob.slider.setTooltip ("Gain: the level after levelling. Turn it up to bring the sound back to the level it had before. "
                                "Double-click for the default.");
    peakReductionKnob.slider.setTooltip ("Peak Reduction: how much levelling you get. Turn it up and more of the louder sound is turned down. "
                                         "Double-click for the default.");

    // Compress and Limit: one press selects that mode. Each press is one automation gesture.
    for (int i = 0; i < 2; ++i)
    {
        modeButtons[(size_t) i].setTooltip (i == 0 ? compressTip : limitTip);
        modeButtons[(size_t) i].setTitle (modeButtons[(size_t) i].getButtonText());
        modeButtons[(size_t) i].onClick = [this, i] { modeAttachment.setValueAsCompleteGesture ((float) i); };
        content.addAndMakeVisible (modeButtons[(size_t) i]);
    }

    for (int i = 0; i < SongsmithOptical::numModels; ++i)
    {
        auto& b = modelButtons[(size_t) i];
        b.setButtonText (Opt::modelNames()[i]);
        b.setTitle (Opt::modelNames()[i] + " model");
        b.setTooltip (modelTips[i]);
        b.setClickingTogglesState (false);   // refreshModel lights the one in use
        b.onClick = [this, i] { if (i != modelShown) modelAttachment.setValueAsCompleteGesture ((float) i); };
        content.addAndMakeVisible (b);
    }
    modelLabel.setText ("Model", juce::dontSendNotification);
    modelLabel.setFont (juce::Font (font (Type::heading, Weight::Medium)));
    modelLabel.setColour (juce::Label::textColourId, Colours::textDim);
    modelLabel.setJustificationType (juce::Justification::centredRight);
    modelLabel.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (modelLabel);

    for (int i = 0; i < Opt::oversamplingNames().size(); ++i)
        oversamplingBox.addItem (Songsmith::UI::Dropdown::oversamplingText (i), i + 1);
    oversamplingBox.setTitle ("Oversampling");
    oversamplingBox.setTooltip ("Oversampling: runs the leveller at two or four times the sample rate inside the plugin, so fast level changes are followed more precisely. "
                                "Off is how earlier versions sounded. It uses more processing power and adds a little delay, which the plugin tells your recording program about. Nothing to do unless you want it.");
    oversamplingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, oversamplingId, oversamplingBox);
    content.addAndMakeVisible (oversamplingBox);

    // audio-plugins#386: Dither, as in the Maximiser (the same names, tooltip and processing).
    ditherBox.addItemList (Opt::ditherNames(), 1);
    ditherBox.setTitle ("Dither");
    ditherBox.setTooltip ("Dither: adds a very quiet noise before the output is rounded to 16 or 24 bits, so quiet fades stay smooth. "
                          "Use it only when this plugin is the last thing before your final export at that bit depth; leave it off otherwise. Off by default.");
    ditherAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ditherId, ditherBox);
    content.addAndMakeVisible (ditherBox);
    ditherLabel.setText ("Dither", juce::dontSendNotification);
    ditherLabel.setFont (juce::Font (font (Type::heading, Weight::Medium)));
    ditherLabel.setColour (juce::Label::textColourId, Colours::textDim);
    ditherLabel.setJustificationType (juce::Justification::centredRight);
    ditherLabel.setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (ditherLabel);

    // audio-plugins#434: Sensitivity (the Limit Response parameter), a knob. Double-click returns it to Flat; it is greyed out for Solid State, which ignores it.
    sensitivityKnob.slider.setTooltip ("Sensitivity: adjusts sensitivity to high frequencies. Increase to make the compressor respond more strongly to sibilance, cymbals and bright instruments. "
                                       "Leave at Flat for traditional optical levelling. This recreates the Limit Response control on the back of the classic optical compressor, without directly altering the tone of the audio. "
                                       "It changes how much Peak Reduction you need. Double-click for Flat. Solid State ignores it.");
    sensitivityKnob.title.setTooltip (sensitivityKnob.slider.getTooltip());
    content.addAndMakeVisible (sensitivityKnob);

    setLevelsButton.setTitle ("Set Levels");
    setLevelsButton.setTooltip ("Set Levels: play a typical part of your song, choose how much gain reduction you want on average, and the plugin suggests a Peak Reduction setting. "
                                "Nothing changes until you press Apply, and Undo restores the old setting.");
    setLevelsButton.onClick = [this] { levelsDialog.beginSetup(); };   // audio-plugins#435: the choices first; Start Listening listens
    content.addAndMakeVisible (setLevelsButton);
    levelsDialog.setAccent (Colours::accent);
    levelsDialog.applyTooltip = "Apply: set Peak Reduction to the suggestion. Undo restores the old setting.";
    levelsDialog.finishTooltip = "Finish Listening: stop listening and see the suggested Peak Reduction. Nothing changes until you press Apply.";
    levelsDialog.enableTarget ("Target Average Gain Reduction",
                               "Target average gain reduction: how much the leveller should turn the level down on average, in dB. -3.0 dB means 3 dB of reduction. "
                               "It is a goal for the sound you play, not a fixed amount at every moment. It is not a change of volume: Gain is separate. Click the number to type a value.",
                               -(double) Opt::Calibration::defaultTargetDb,
                               [] (double v) { return Opt::Calibration::targetText (-v); },
                               [] (const juce::String& t, double& v) { if (! Opt::Calibration::parseTarget (t, v)) return false; v = -v; return true; });
    levelsDialog.setTargetCheck ([] (const juce::String& t)   // audio-plugins#435: never clamp a typed target quietly
    {
        double unused = 0.0;
        return Songsmith::LevelTargets::parseReduction (t, -1.0, (double) Opt::Calibration::minTargetDb, (double) Opt::Calibration::maxTargetDb, unused);
    });
    levelsDialog.enableSetup (Opt::Calibration::levelProfile());
    levelsDialog.onStart = [this] { beginListening(); };
    levelsDialog.onFinish = [this] { finishListening(); };
    levelsDialog.onApply = [this] { applyProposal(); };
    levelsDialog.onCancel = [this] { cancelLevels(); };
    levelsDialog.onTargetEdited = [this] (double) { updateLevelsProposal(); };

    bypassButton.setClickingTogglesState (true);
    bypassButton.setTooltip ("Bypass: the sound passes through untouched");
    bypassButton.setTitle ("Bypass");
    Songsmith::UI::styleBypassButton (bypassButton);   // the suite's Bypass red
    content.addAndMakeVisible (bypassButton);

    for (int m = 0; m < 2; ++m)
    {
        meterButtons[(size_t) m].onClick = [this, m] { setMeterMode (m); };
        meterButtons[(size_t) m].setTitle (meterButtons[(size_t) m].getButtonText());
        meterButtons[(size_t) m].setTooltip (m == 0 ? "Meter: how much the leveller is turning the level down"
                                                    : "Meter: the output level, with 0 on the scale at -18 dBFS");
        content.addAndMakeVisible (meterButtons[(size_t) m]);
    }
    content.addAndMakeVisible (meter);
    meterColumn.getOutput().setTooltip ("Output level of the left and right channels, after the leveller, Auto Gain, Output Trim and Bypass. The number under the warning is the highest sample level held for 1.5 seconds. "
                                        "This is sample peak, not true peak. Nothing to do unless the clip warning lights: then lower Gain or Output Trim. Click to clear the held number.");
    outputTrimAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, Opt::outputTrimId, outputPanel.getTrim());
    autoGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, Opt::autoGainId, outputPanel.getAutoGain());
    outputPanel.getTrim().textFromValueFunction = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; };
    outputPanel.getTrim().valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.-+").getDoubleValue(); };
    outputPanel.getTrim().setTextBoxIsEditable (true);
    outputPanel.getTrim().setRange (Opt::minOutputTrimDb, Opt::maxOutputTrimDb, 0.1);
    outputPanel.getTrim().updateText();
    outputPanel.setAutoGainExplanation ("It compares the loudness going in with the loudness coming out of the leveller, Gain included, and corrects the difference by up to 12 dB either way, so levelling harder is not judged better just because it is louder.");
    outputPanel.setOnPlate (Colours::plateInk);   // audio-plugins#386: the faceplate's texture, not a dark box
    content.addAndMakeVisible (outputPanel);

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
    // audio-plugins#402: the shared controller (made in rebuildPresetMenu) handles a choice.
    content.addAndMakeVisible (presetBox);
    rebuildPresetMenu();

    modeAttachment.sendInitialUpdate();
    modelAttachment.sendInitialUpdate();
    setMeterMode (proc.meterMode.load());
    meter.ballistics.reset (needleFraction (0.0f));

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

SongsmithOpticalLevellerEditor::~SongsmithOpticalLevellerEditor()
{
    stopTimer();
    diagnostics.reset();   // also stops the audio thread timing the blocks
    setLookAndFeel (nullptr);
}

// The window width is the truth; it is saved with the session.
void SongsmithOpticalLevellerEditor::syncSizeFromWidth()
{
    if (! constructed)
        return;
    proc.editorWidth.store (getWidth());
}

void SongsmithOpticalLevellerEditor::refreshHistoryButtons()
{
    Songsmith::UI::Header::refreshHistoryButtons (undoButton, redoButton, proc.history);
}

bool SongsmithOpticalLevellerEditor::keyPressed (const juce::KeyPress& key)
{
    const bool used = Songsmith::UI::Header::handleHistoryKey (key, proc.history);
    if (used)
        refreshHistoryButtons();
    return used;
}

void SongsmithOpticalLevellerEditor::resized()
{
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) designWidth,
                                                        (float) getHeight() / (float) designHeight));
    syncSizeFromWidth();
}

void SongsmithOpticalLevellerEditor::layoutContent()
{
    gainKnob.setBounds (gainArea);
    peakReductionKnob.setBounds (peakReductionArea);

    meter.setBounds (meterArea);
    outputPanel.setBounds (Songsmith::UI::OutputPanel::boundsFor (designWidth, plateTop + 4, contentHeight - 12, true));
    auto modes = meterModes;
    const int gainReductionWidth = 128, modeGap = 8;
    meterButtons[0].setBounds (modes.removeFromLeft (gainReductionWidth));
    modes.removeFromLeft (modeGap);
    meterButtons[1].setBounds (modes);

    auto row = modeArea;
    modeButtons[0].setBounds (row.removeFromLeft ((row.getWidth() - 8) / 2));
    row.removeFromLeft (8);
    modeButtons[1].setBounds (row);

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
    {   // songsmithstudio#22: Oversampling at the right of the configuration row, right-aligned with the Output panel.
        const int width = Songsmith::UI::Dropdown::place (oversamplingBox, 0, modeRowY, modeRowHeight);
        oversamplingBox.setTopLeftPosition (outputPanel.getRight() - width, modeRowY);
        // audio-plugins#386: Dither immediately left of Oversampling, its label left of it, as in the Maximiser.
        const int ditherWidth = Songsmith::UI::Dropdown::place (ditherBox, 0, modeRowY, modeRowHeight);
        const int ditherX = oversamplingBox.getX() - 8 - ditherWidth;
        ditherBox.setTopLeftPosition (ditherX, modeRowY);
        const int ditherLabelWidth = 56;
        ditherLabel.setBounds (ditherX - 4 - ditherLabelWidth, modeRowY, ditherLabelWidth, modeRowHeight);
    }
    modelLabel.setBounds (configMargin, modeRowY, modelLabelWidth, modeRowHeight);
    {
        int x = configMargin + modelLabelWidth + 4;
        for (auto& b : modelButtons)
        {
            const int w = Songsmith::UI::Dropdown::textWidth (b.getButtonText(), b.getLookAndFeel().getTextButtonFont (b, modeRowHeight)) + modelButtonPadding;
            b.setBounds (x, modeRowY, w, modeRowHeight);
            x += w + modelButtonGap;
        }
    }

    setLevelsButton.setBounds (setLevelsX, setLevelsY, setLevelsWidth, setLevelsHeight);
    sensitivityKnob.setBounds (peakReductionArea.getX(), limitResponseY, peakReductionArea.getWidth(), limitResponseHeight);
    levelsDialog.setBounds (0, 0, designWidth, contentHeight);
    levelsDialog.setPanelAnchor ({ setLevelsX, setLevelsY, setLevelsWidth, setLevelsHeight });

    diagnostics->setBounds (0, contentHeight, designWidth, footerHeight);
}

void SongsmithOpticalLevellerEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
}

void SongsmithOpticalLevellerEditor::paintContent (juce::Graphics& g)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) designWidth, (float) designHeight);
    Songsmith::UI::LookAndFeelBase::drawPanel (g, r);

    // Faceplate: the model's own colour and texture (audio-plugins#391), a lit inner edge and four screws. All vector, so it scales.
    const auto look = lnf.getLook();
    {
        const auto plate = juce::Rectangle<float> (6.0f, (float) plateTop, (float) designWidth - 12.0f,
                                                   (float) contentHeight - (float) plateTop - 6.0f);   // below the Model | Oversampling row
        g.setGradientFill (juce::ColourGradient (look.plateTop, 0.0f, plate.getY(), look.plateBottom, 0.0f, plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 8.0f);

        if (look.texture == Texture::hammered)
        {
            static const Hammered hammered;
            hammered.draw (g);
        }
        else
        {
            static const Grain grain;
            grain.draw (g);
        }
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (plate, 8.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawRoundedRectangle (plate.translated (1.0f, 1.0f), 8.0f, 1.0f);
        const float inset = 10.0f;
        drawScrew (g, { plate.getX() + inset, plate.getY() + inset }, 0.4f);
        drawScrew (g, { plate.getRight() - inset, plate.getY() + inset }, 1.9f);
        drawScrew (g, { plate.getX() + inset, plate.getBottom() - inset }, 2.6f);
        drawScrew (g, { plate.getRight() - inset, plate.getBottom() - inset }, 0.9f);
    }
    Songsmith::UI::LookAndFeelBase::drawTitleBar (g, r.withHeight (Songsmith::UI::titleBarHeight));
    Songsmith::UI::drawTitle (g, titleBounds.toFloat(), JucePlugin_Name, Colours::text, Colours::accent);

    // audio-plugins#386, #391: the Output panel is printed on the faceplate in the model's texture (no dark box, no black window).

    // Section rules between the knobs and the meter: engraved, a dark line with a lit one beside it.
    for (float x : { 244.0f, 516.0f })
    {
        g.setColour (juce::Colours::black.withAlpha (0.32f));
        g.drawLine (x, 70.0f + (float) fs, x, 336.0f + (float) fs, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawLine (x + 1.0f, 70.0f + (float) fs, x + 1.0f, 336.0f + (float) fs, 1.0f);
    }

    // Numeric gain reduction under the needle (the needle has VU ballistics; this shows the value).
    g.setColour (look.ink);
    g.setFont (numbers (Type::heading, Weight::Medium));
    g.drawText (gainReductionText (grDisplayDb),
                juce::Rectangle<float> ((float) meterArea.getX(), (float) meterModes.getBottom() + 6.0f, (float) meterArea.getWidth(), 20.0f),
                juce::Justification::centred);
}

juce::String SongsmithOpticalLevellerEditor::gainReductionText (float db)
{
    return "Gain Reduction " + juce::String (juce::jmax (0.0f, db), 1) + " dB";
}

// songsmithstudio#22: exactly one model button is lit, the model in use.
void SongsmithOpticalLevellerEditor::refreshModel()
{
    for (int i = 0; i < SongsmithOptical::numModels; ++i)
        modelButtons[(size_t) i].setToggleState (i == modelShown, juce::dontSendNotification);

    // audio-plugins#391: the faceplate, the knob caps and the Output section follow the model, at once.
    lnf.setModel (modelShown);
    const auto look = lnf.getLook();
    outputPanel.setOnPlate (look.ink, look.inkDim);
    // audio-plugins#434: Sensitivity is printed on the plate in its ink, and is greyed out while Solid State is in use (that model ignores it).
    sensitivityKnob.title.setColour (juce::Label::textColourId, look.ink);
    sensitivityKnob.setEnabled (modelShown != (int) SongsmithOptical::Model::solidState);
    sensitivityKnob.repaint();
    content.repaint();
}

void SongsmithOpticalLevellerEditor::refreshButtons()
{
    for (int i = 0; i < 2; ++i)
        modeButtons[(size_t) i].setToggleState (i == modeIndex, juce::dontSendNotification);
    content.repaint();
}

void SongsmithOpticalLevellerEditor::setMeterMode (int mode)
{
    mode = juce::jlimit (0, 1, mode);
    proc.meterMode.store (mode);
    for (int m = 0; m < 2; ++m)
        meterButtons[(size_t) m].setToggleState (m == mode, juce::dontSendNotification);
    meter.setModeLabel (meterModeName (mode));
}

void SongsmithOpticalLevellerEditor::advanceMeter (float seconds)
{
    levelsDialog.tick();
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

    const float gr = proc.takeGainReductionDb();
    const float outDb = proc.takeOutputRmsDb();
    meter.setReading (meterReadingVu (proc.meterMode.load(), gr, outDb), seconds);

    // The numeric readout: instant rise, about 300 ms fall.
    grDisplayDb = gr > grDisplayDb ? gr : grDisplayDb * 0.9f + gr * 0.1f;

    {   // The correction Auto Gain is applying is a measured fact, shown in the tooltip (the button is too small for it).
        juce::String ag ("It compares the loudness going in with the loudness coming out of the leveller, Gain included, and corrects the difference by up to 12 dB either way, so levelling harder is not judged better just because it is louder.");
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
    {
        auto& m = proc.outputMeter;
        m.readAndReset();   // the all-channel peak isn't shown; the per-channel ones are
        m.clipped.store (false, std::memory_order_relaxed);
        meterColumn.update (m.readAndResetChannel (0), m.readAndResetChannel (1), m.channels.load (std::memory_order_relaxed),
                            m.clipLatched.load (std::memory_order_relaxed), gr,
                            juce::Time::getMillisecondCounterHiRes() * 0.001, seconds);
    }

    content.repaint (meterArea.getX(), meterArea.getY(), meterArea.getWidth(), meterModes.getBottom() + 40 - meterArea.getY());
}

//==============================================================================
// Set Levels (songsmithstudio#19). Listening only copies sound; the analysis runs here, on the message thread, once the
// musician presses Finish Listening. Peak Reduction is written only by Apply, as one Undo step.
bool SongsmithOpticalLevellerEditor::levelsSettingsUnchanged() const
{
    const bool limit = juce::roundToInt (proc.apvts.getRawParameterValue (modeId)->load()) == 1;
    return limit == levelsSettings.limit
           && std::abs (proc.apvts.getRawParameterValue (peakReductionId)->load() - levelsSettings.peakReduction) < 0.005f
           && std::abs (proc.getLimitResponse() - levelsSettings.limitResponse) < 0.0005f;
}

void SongsmithOpticalLevellerEditor::beginListening()
{
    levelsSettings.limit = juce::roundToInt (proc.apvts.getRawParameterValue (modeId)->load()) == 1;
    levelsSettings.peakReduction = proc.apvts.getRawParameterValue (peakReductionId)->load();
    levelsSettings.gainDb = proc.apvts.getRawParameterValue (gainId)->load();
    levelsSettings.limitResponse = proc.getLimitResponse();   // audio-plugins#421
    levelsSettings.circuit = proc.circuitSideChain.load();   // audio-plugins#409: propose with the sound the plugin makes
    levelsResult = {};
    proc.levelCapture.start();
    levelsDialog.beginListening ("Waiting for audio. Start playing your song, then press Finish Listening.");
}

void SongsmithOpticalLevellerEditor::updateLevelsProposal()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::proposal)
        return;
    auto& cap = proc.levelCapture;
    const float* in[2] = { cap.channel (0), cap.channel (1) };
    levelsResult = Opt::Calibration::analyse (in, 2, cap.getSamples(), cap.getSampleRate(), levelsSettings,
                                              (float) -levelsDialog.getTargetValue());
    levelsDialog.showProposal (Opt::Calibration::messageFor (levelsResult), levelsResult.usable());
}

void SongsmithOpticalLevellerEditor::finishListening()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::listening)
        return;
    proc.levelCapture.stop();
    if (! levelsSettingsUnchanged())
    {
        levelsResult = {};
        levelsDialog.showNotice ("Peak Reduction or the mode changed while listening, so the result would not fit. Press Set Levels to try again.");
        return;
    }
    levelsDialog.showProposal ({}, false);   // switches to the proposal stage; the analysis fills the message
    updateLevelsProposal();
    if (! levelsResult.usable())
        levelsDialog.showNotice (Opt::Calibration::messageFor (levelsResult));   // silence or too short: nothing to apply
}

void SongsmithOpticalLevellerEditor::applyProposal()
{
    if (levelsDialog.getStage() != Songsmith::UI::SetLevelsDialog::Stage::proposal || ! levelsResult.usable())
        return;
    if (! levelsSettingsUnchanged())   // never write over a change the musician or host automation made meanwhile
    {
        levelsDialog.showNotice ("Peak Reduction or the mode changed since listening, so nothing was applied. Press Set Levels to try again.");
        return;
    }
    const auto result = levelsResult;
    proc.history.runStep ("set levels", [&]
    {
        auto* p = proc.apvts.getParameter (peakReductionId);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (result.peakReduction));
        p->endChangeGesture();
    });
    levelsResult = {};
    levelsDialog.closeNow();   // Apply is the confirmation: the panel closes at once, and the knob shows the new value
    refreshHistoryButtons();
}

void SongsmithOpticalLevellerEditor::cancelLevels()
{
    proc.levelCapture.stop();
    levelsResult = {};
    levelsDialog.closeNow();   // Cancel changes nothing
}

//==============================================================================
void SongsmithOpticalLevellerEditor::rebuildPresetMenu()
{
    // audio-plugins#402: the suite's preset menu (shared/Source/SongsmithPresetMenu.h), laid out as Songsmith EQ's: Save, Save As,
    // Delete and Reveal preset folder; Starting Points in one submenu per use; User Presets.
    if (presetMenu == nullptr)
    {
        Songsmith::UI::PresetMenu::Hooks h;
        h.numFactory = [] { return (int) Opt::Presets::factory().size(); };
        h.factoryName = [] (int i) { return juce::String (Opt::Presets::factory()[(size_t) i].name); };
        h.loadFactory = [this] (int i) { proc.presets.loadFactory (i); };
        h.groups = [] { return Opt::Presets::menuGroups(); };
        h.isFactoryName = [] (const juce::String& n) { return Opt::Presets::isFactoryName (n); };
        h.undoStep = [this] (const juce::String& name, std::function<void()> f) { proc.history.runStep (name, f); };
        h.afterChange = [this] { refreshHistoryButtons(); content.repaint(); };
        presetMenu = std::make_unique<Songsmith::UI::PresetMenu::Controller<Opt::Presets>> (presetBox, proc.presets, *this, std::move (h));
        return;
    }
    presetMenu->rebuild();
}

void SongsmithOpticalLevellerEditor::presetChosen()
{
    presetMenu->chosen();
}

void SongsmithOpticalLevellerEditor::savePresetAsync()
{
    presetMenu->saveAs();
}
