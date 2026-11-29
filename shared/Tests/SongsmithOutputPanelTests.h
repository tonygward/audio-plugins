#pragma once

// audio-plugins#371: the suite-wide Output Trim convention, checked in every plugin that has the shared Output panel.
// Wherever an Output Trim knob exists it keeps its knob, its editable dB value and its function, with no permanently
// visible "Output Trim" caption: the knob names itself in its hover tooltip and its accessible title, and the panel
// gives the caption's space back. Call from a test:
//   Songsmith::UI::Testing::checkOutputTrimConvention (*this, editor.getOutputPanel(), "default size");

#include <juce_core/juce_core.h>
#include "../Source/SongsmithOutputPanel.h"

namespace Songsmith::UI::Testing
{
    inline void checkOutputTrimConvention (juce::UnitTest& t, OutputPanel& panel, const juce::String& context)
    {
        auto& trim = panel.getTrim();
        t.expect (! panel.getTrimName().isVisible() && ! panel.isTrimNameVisible(), context + ": no visible Output Trim caption");
        t.expect (trim.isVisible() && trim.getWidth() > 0, context + ": the Output Trim knob is still there");
        t.expect (trim.getTooltip().startsWith ("Output Trim:"), context + ": the knob's tooltip names it");
        t.expectEquals (trim.getTitle(), juce::String ("Output Trim"), context + ": and so does its accessible title");
        t.expect (trim.getTextBoxPosition() == juce::Slider::TextBoxBelow && trim.isTextBoxEditable() && trim.getTextBoxWidth() > 0,
                  context + ": the dB value is still shown under the knob and can be typed into");
        t.expect (trim.getTextFromValue (0.0).contains ("dB"), context + ": the value is in dB");

        // The space the caption took is given back: nothing sits under the value box but the panel's own padding
        // (beside, Auto Gain is level with the knob), or Auto Gain one row gap below (stacked).
        const auto knob = trim.getBounds(), autoGain = panel.getAutoGainBounds();
        if (panel.isStacked())
            t.expectEquals (autoGain.getY() - knob.getBottom(), OutputPanel::rowGap, context + ": no gap where the caption was (stacked)");
        else
            t.expectEquals (panel.getHeight() - knob.getBottom(), OutputPanel::padding, context + ": no gap where the caption was");

        t.expect (! knob.intersects (autoGain) && ! knob.intersects (panel.getMetersBounds()) && ! autoGain.intersects (panel.getMetersBounds()),
                  context + ": no overlaps in the Output panel");
        t.expect (panel.getLocalBounds().contains (knob) && panel.getLocalBounds().contains (autoGain), context + ": nothing clipped by the panel");
    }
}
