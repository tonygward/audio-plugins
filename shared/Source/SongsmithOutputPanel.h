#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "SongsmithColours.h"
#include "SongsmithMeterColumn.h"
#include "SongsmithType.h"

// songsmithstudio#16: the one Output panel at the far right of every Songsmith plugin that changes the
// sound. One visually bounded box, headed "Output", holding (top to bottom) the meters (the shared
// MeterColumn: Gain Reduction where the plugin turns the level down, then the Output meter), a compact
// Output Trim knob, and the Auto Gain button immediately beside it.
//
// The panel owns the controls and the meters; the plugin attaches its own parameters to getTrim() and
// getAutoGain() (a SliderAttachment and a ButtonAttachment), so existing parameter IDs and sessions are
// untouched. songsmithstudio#24: a plugin can call setStacked (true) to put the Output Trim knob directly
// above Auto Gain instead of beside it (a narrower panel, stackedWidthFor, with a shorter meter); the
// Songsmith EQ does. A plugin with no Auto Gain yet calls setAutoGainAvailable (false) and the button is shown
// switched off with a tooltip saying so, never hidden, so the layout is the same suite-wide.
//
// audio-plugins#371: the suite-wide Output Trim convention. The knob keeps its editable dB value, but there is no
// permanently visible "Output Trim" caption under it: the knob says so in its hover tooltip and its accessible title,
// and the layout gives the space back (to the meter). setTrimNameVisible (true) brings the caption back for a plugin
// that has a reason to; none does today.
namespace Songsmith::UI
{
    class OutputPanel : public juce::Component
    {
    public:
        // Layout, in design units.
        static constexpr int margin = MeterColumn::margin;   // from the editor's right edge
        static constexpr int padding = 10;                   // inside the panel
        static constexpr int headerHeight = 24;
        static constexpr int trimSize = 56;                  // the knob, about Analog Desk's compact Range and Threshold knobs
        static constexpr int trimRowHeight = 92;             // knob, its value and its name
        static constexpr int autoGainWidth = 86, autoGainHeight = 26;
        static constexpr int rowGap = 8;
        static constexpr int contentGap = MeterColumn::contentGap;

        static constexpr int innerWidthFor (bool withGainReduction) noexcept
        {
            return juce::jmax (MeterColumn::widthFor (withGainReduction), trimSize + 16 + autoGainWidth);
        }

        static constexpr int widthFor (bool withGainReduction) noexcept
        {
            return innerWidthFor (withGainReduction) + 2 * padding;
        }

        // songsmithstudio#24: the stacked panel, with Output Trim above Auto Gain, is only as wide as the
        // widest of the meters, the knob and its value, and the Auto Gain button.
        static constexpr int stackedInnerWidthFor (bool withGainReduction) noexcept
        {
            return juce::jmax (MeterColumn::widthFor (withGainReduction), juce::jmax (trimSize + 16, autoGainWidth));
        }

        static constexpr int stackedWidthFor (bool withGainReduction) noexcept
        {
            return stackedInnerWidthFor (withGainReduction) + 2 * padding;
        }

        // The height the stacked controls take under the meters: knob, value and name, then Auto Gain.
        static constexpr int stackedControlsHeight = trimRowHeight + rowGap + autoGainHeight;

        // Where to put the panel: the right edge, from top to bottom.
        static juce::Rectangle<int> boundsFor (int designWidth, int top, int bottom, bool withGainReduction) noexcept
        {
            const int w = widthFor (withGainReduction);
            return { designWidth - margin - w, top, w, bottom - top };
        }

        // The plugin's own controls end here.
        static int contentRightEdge (int designWidth, bool withGainReduction) noexcept
        {
            return designWidth - margin - widthFor (withGainReduction) - contentGap;
        }

        explicit OutputPanel (bool withGainReduction) : meters (withGainReduction)
        {
            setTitle ("Output");
            addAndMakeVisible (meters);

            trim.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            trim.setTextBoxStyle (juce::Slider::TextBoxBelow, false, trimSize + 16, 18);
            trim.setTitle ("Output Trim");
            trim.setTooltip ("Output Trim: the last level change before the sound leaves the plugin, after Auto Gain. "
                             "Zero leaves the level as it is. Nothing to do unless the plugin is too loud or too quiet.");
            trim.setDoubleClickReturnValue (true, 0.0);
            addAndMakeVisible (trim);

            trimName.setText ("Output Trim", juce::dontSendNotification);
            trimName.setFont (juce::Font (font (Type::control, Weight::Medium)));
            trimName.setColour (juce::Label::textColourId, Colours::textDim);
            trimName.setJustificationType (juce::Justification::centred);
            trimName.setInterceptsMouseClicks (false, false);
            addChildComponent (trimName);   // audio-plugins#371: hidden by default; the knob's tooltip names it

            autoGain.setButtonText ("Auto Gain");
            autoGain.setTitle ("Auto Gain");
            autoGain.setClickingTogglesState (true);
            setAutoGainTooltip();
            addAndMakeVisible (autoGain);
        }

        // audio-plugins#445: the trim's value box is made when the knob is, before the editor's look and feel is in place; when the panel
        // joins the editor the knob asks for it again, so its value box is the suite's readout like every other knob's.
        void parentHierarchyChanged() override { trim.sendLookAndFeelChange(); }

        bool hasReduction() const noexcept { return meters.hasReduction(); }
        MeterColumn& getMeters() noexcept { return meters; }
        juce::Slider& getTrim() noexcept { return trim; }
        juce::Label& getTrimName() noexcept { return trimName; }
        juce::TextButton& getAutoGain() noexcept { return autoGain; }

        // songsmithstudio#24: Output Trim directly above Auto Gain (true) or Auto Gain beside it (false, the default).
        void setStacked (bool shouldStack)
        {
            if (stacked != shouldStack)
            {
                stacked = shouldStack;
                resized();
            }
        }

        bool isStacked() const noexcept { return stacked; }

        // audio-plugins#380, #371: show or hide the "Output Trim" caption under the knob's value; hidden by default. The
        // knob keeps its "Output Trim" tooltip and accessible title either way, and both layouts close the gap it leaves.
        void setTrimNameVisible (bool shouldShow)
        {
            if (trimName.isVisible() != shouldShow)
            {
                trimName.setVisible (shouldShow);
                resized();
            }
        }

        bool isTrimNameVisible() const noexcept { return trimName.isVisible(); }

        // audio-plugins#386, #391: the panel is printed on the plugin's faceplate instead of sitting on a dark box (the Optical
        // Leveller). The panel fills nothing, so the plate's own texture shows everywhere, the meters' surround included (a
        // shallow recess in the same texture, not a black window). The heading, the outline and the meters' scales and numbers
        // are in the plate's ink: dark on a light plate, light on a dark one. Call it again when the plate changes (a new model).
        void setOnPlate (juce::Colour plateInk, juce::Colour plateInkDim = {})
        {
            ink = plateInk;
            onPlate = true;
            meters.setInk (plateInk, plateInkDim.isTransparent() ? plateInk.withMultipliedAlpha (0.85f) : plateInkDim);
            // The trim's value sits in a recessed dark well, like the plugin's other value fields, so it reads on the plate.
            trim.setColour (juce::Slider::textBoxBackgroundColourId, Colours::recess.withAlpha (0.9f));
            trim.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::black.withAlpha (0.5f));
            trim.setColour (juce::Slider::textBoxTextColourId, Colours::text);
            repaint();
        }

        bool isOnPlate() const noexcept { return onPlate; }
        juce::Colour getHeadingColour() const noexcept { return onPlate ? ink : Colours::text; }

        // The shallow recess around the meters when the panel is on a plate.
        juce::Rectangle<int> getMeterWindowBounds() const { return meters.getBounds().expanded (6, 4); }

        // Auto Gain is off and cannot be switched on until the plugin has the processing for it.
        void setAutoGainAvailable (bool available)
        {
            autoGainAvailable = available;
            autoGain.setEnabled (available);
            setAutoGainTooltip();
        }

        // What Auto Gain does for this plugin, in one or two plain sentences (sentence case).
        void setAutoGainExplanation (const juce::String& sentence)
        {
            autoGainExplanation = sentence;
            setAutoGainTooltip();
        }

        // The panel's rectangles, so tests can check nothing overlaps and the order is right.
        juce::Rectangle<int> getMetersBounds() const { return meters.getBounds(); }
        juce::Rectangle<int> getTrimBounds() const   { return trimName.isVisible() ? trim.getBounds().getUnion (trimName.getBounds()) : trim.getBounds(); }
        juce::Rectangle<int> getAutoGainBounds() const { return autoGain.getBounds(); }

        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f);
            if (onPlate)
            {
                // An engraved outline on the plate: a dark line with a lit line just below it.
                g.setColour (juce::Colours::white.withAlpha (0.18f));
                g.drawRoundedRectangle (r.translated (0.0f, 1.0f).reduced (0.5f), 6.0f, 1.0f);
                g.setColour (ink.withAlpha (ink.getPerceivedBrightness() > 0.5f ? 0.22f : 0.45f));   // a light ink on a dark plate is softened
                g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

                // The meters' surround: a shallow recess in the plate's own texture (a soft shadow along the top edge and an
                // engraved outline), so the plate shows through and the model's colour carries into the Output section.
                const auto w = getMeterWindowBounds().toFloat();
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.16f), 0.0f, w.getY(),
                                                         juce::Colours::black.withAlpha (0.0f), 0.0f, w.getY() + 14.0f, false));
                g.fillRoundedRectangle (w, 5.0f);
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.drawRoundedRectangle (w, 5.0f, 1.0f);
                g.setColour (juce::Colours::white.withAlpha (0.22f));
                g.drawLine (w.getX() + 5.0f, w.getBottom() + 0.5f, w.getRight() - 5.0f, w.getBottom() + 0.5f, 1.0f);
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (Colours::panelLight.withAlpha (0.55f), 0.0f, r.getY(),
                                                         Colours::panel.withAlpha (0.55f), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (Colours::edge);
                g.drawRoundedRectangle (r, 6.0f, 1.0f);
            }

            g.setColour (getHeadingColour());
            g.setFont (juce::Font (font (Type::heading, Weight::SemiBold)));
            g.drawText ("Output", getLocalBounds().withHeight (headerHeight).reduced (padding, 0),
                        juce::Justification::centredLeft, false);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced (padding, 0);
            area.removeFromTop (headerHeight);
            area.removeFromBottom (padding);

            if (stacked)
            {
                // songsmithstudio#24: Auto Gain at the bottom, the Output Trim knob, its value and its name directly
                // above it on the same centre line; the meter takes what is left, so it is shorter than beside.
                const int centreX = area.getCentreX();
                auto button = area.removeFromBottom (autoGainHeight);
                autoGain.setBounds (juce::Rectangle<int> (juce::jmin (area.getWidth(), autoGainWidth), autoGainHeight)
                                        .withCentre ({ centreX, button.getCentreY() }));
                area.removeFromBottom (rowGap);
                const int knobRowHeight = trimName.isVisible() ? trimRowHeight : trimRowHeight - 18;   // the knob and its value
                auto knobArea = area.removeFromBottom (knobRowHeight);
                knobArea = knobArea.withSizeKeepingCentre (trimSize + 16, knobRowHeight);
                if (trimName.isVisible())
                    trimName.setBounds (knobArea.removeFromBottom (18));
                trim.setBounds (knobArea);
                area.removeFromBottom (rowGap);
                meters.setBounds (area.withTrimmedLeft (area.getWidth() - MeterColumn::widthFor (meters.hasReduction())));
                return;
            }

            const int rowHeight = trimName.isVisible() ? trimRowHeight : trimRowHeight - 18;   // without the caption, the meter gets the space
            auto lower = area.removeFromBottom (rowHeight);
            area.removeFromBottom (rowGap);
            meters.setBounds (area.withTrimmedLeft (area.getWidth() - MeterColumn::widthFor (meters.hasReduction())));

            // The trim knob at the left of the row, Auto Gain immediately beside it.
            auto knobArea = lower.removeFromLeft (trimSize + 16);
            trim.setBounds (knobArea.removeFromTop (trimRowHeight - 18));
            if (trimName.isVisible())
                trimName.setBounds (knobArea.withHeight (18));
            lower.removeFromLeft (rowGap - 8);
            autoGain.setBounds (lower.withSizeKeepingCentre (juce::jmin (lower.getWidth(), autoGainWidth), autoGainHeight)
                                     .withY (trim.getY() + (trimSize - autoGainHeight) / 2));
        }

    private:
        void setAutoGainTooltip()
        {
            juce::String tip = "Auto Gain: keeps the loudness the same with the plugin on as with it off, "
                               "so you can judge the sound rather than the volume. ";
            if (autoGainExplanation.isNotEmpty())
                tip += autoGainExplanation + " ";
            tip += autoGainAvailable ? "Output Trim is applied after it, so your own setting always has the last word. Off by default."
                                     : "Not available in this plugin yet.";
            autoGain.setTooltip (tip);
        }

        MeterColumn meters;
        juce::Slider trim;
        juce::Label trimName;
        juce::TextButton autoGain;
        bool autoGainAvailable = true;
        bool stacked = false;
        bool onPlate = false;
        juce::Colour ink;
        juce::String autoGainExplanation;
    };
}
