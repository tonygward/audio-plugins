#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

// audio-plugins#431: small line drawings for switches, in the same single-weight rounded stroke as the listening ear and
// Songsmith EQ's instrument pictures (SongsmithInstrumentIcons.h): drawn in the text colour, in a square box, with no font glyphs.
// A plugin's look and feel draws one before a button's label when the button carries the "songsmithButtonIcon" property.
namespace Songsmith::UI
{
    enum class ButtonIcon : int
    {
        none = 0, power, gate, expander, fastAttack, softKnee, afterEqualiser, bell, bypass, autoGain
    };

    inline constexpr const char* buttonIconProperty = "songsmithButtonIcon";

    inline void setButtonIcon (juce::Component& c, ButtonIcon icon) { c.getProperties().set (buttonIconProperty, (int) icon); }

    inline ButtonIcon getButtonIcon (const juce::Component& c) noexcept
    {
        return (ButtonIcon) (int) c.getProperties().getWithDefault (buttonIconProperty, 0);
    }

    // 'on' matters for the Bell switch only: on is a bell (a peak that narrows), off is a shelf (a step up).
    inline void drawButtonIcon (juce::Graphics& g, ButtonIcon icon, juce::Rectangle<float> bounds, bool on)
    {
        if (icon == ButtonIcon::none)
            return;

        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::scale (bounds.getWidth() / 16.0f, bounds.getHeight() / 16.0f)
                            .translated (bounds.getX(), bounds.getY()));
        const juce::PathStrokeType stroke (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        juce::Path p;

        switch (icon)
        {
            case ButtonIcon::power:   // a ring open at the top with a bar through the gap
                p.addCentredArc (8.0f, 8.5f, 5.2f, 5.2f, 0.0f, 0.62f, juce::MathConstants<float>::twoPi - 0.62f, true);
                p.startNewSubPath (8.0f, 2.0f);
                p.lineTo (8.0f, 7.5f);
                break;
            case ButtonIcon::gate:    // a signal that is shut off while it is low, then passes: low, step up, high, step down, low
                p.startNewSubPath (1.5f, 12.5f);
                p.lineTo (5.0f, 12.5f);
                p.lineTo (5.0f, 3.5f);
                p.lineTo (11.0f, 3.5f);
                p.lineTo (11.0f, 12.5f);
                p.lineTo (14.5f, 12.5f);
                break;
            case ButtonIcon::expander: // the input and output curve of an expander: quiet sounds turned down more than loud ones
                p.startNewSubPath (1.5f, 13.5f);
                p.lineTo (7.0f, 12.0f);
                p.quadraticTo (9.5f, 11.0f, 11.0f, 7.5f);
                p.lineTo (14.5f, 2.0f);
                break;
            case ButtonIcon::fastAttack: // a lightning bolt
                p.startNewSubPath (9.5f, 1.5f);
                p.lineTo (3.5f, 9.0f);
                p.lineTo (7.5f, 9.0f);
                p.lineTo (6.0f, 14.5f);
                p.lineTo (12.5f, 6.5f);
                p.lineTo (8.5f, 6.5f);
                p.closeSubPath();
                break;
            case ButtonIcon::softKnee: // a line that bends gradually
                p.startNewSubPath (1.5f, 12.5f);
                p.lineTo (5.0f, 11.0f);
                p.cubicTo (8.5f, 9.5f, 9.0f, 7.0f, 11.0f, 5.0f);
                p.lineTo (14.5f, 3.0f);
                break;
            case ButtonIcon::afterEqualiser: // a bell, then an arrow into a block: the equaliser first
                p.startNewSubPath (0.8f, 12.0f);
                p.cubicTo (2.2f, 12.0f, 2.6f, 4.5f, 4.0f, 4.5f);
                p.cubicTo (5.4f, 4.5f, 5.8f, 12.0f, 7.2f, 12.0f);
                p.startNewSubPath (8.0f, 8.0f);
                p.lineTo (10.0f, 8.0f);
                p.startNewSubPath (9.0f, 6.5f);
                p.lineTo (10.5f, 8.0f);
                p.lineTo (9.0f, 9.5f);
                p.addRoundedRectangle (11.0f, 4.0f, 4.0f, 8.0f, 1.0f);
                break;
            case ButtonIcon::bell:
                if (on)   // a bell curve on a baseline
                {
                    p.startNewSubPath (1.0f, 12.5f);
                    p.cubicTo (4.5f, 12.5f, 5.0f, 3.0f, 8.0f, 3.0f);
                    p.cubicTo (11.0f, 3.0f, 11.5f, 12.5f, 15.0f, 12.5f);
                }
                else      // a shelf: low, a smooth step up, high
                {
                    p.startNewSubPath (1.0f, 11.5f);
                    p.lineTo (4.5f, 11.5f);
                    p.cubicTo (8.0f, 11.5f, 8.0f, 4.0f, 11.5f, 4.0f);
                    p.lineTo (15.0f, 4.0f);
                }
                break;
            case ButtonIcon::bypass:  // the signal goes over the top of a block instead of through it
                p.startNewSubPath (1.0f, 11.0f);
                p.lineTo (3.5f, 11.0f);
                p.lineTo (3.5f, 5.0f);
                p.lineTo (12.5f, 5.0f);
                p.lineTo (12.5f, 11.0f);
                p.lineTo (15.0f, 11.0f);
                p.startNewSubPath (13.5f, 9.5f);
                p.lineTo (12.5f, 11.0f);
                p.lineTo (11.5f, 9.5f);
                p.addRoundedRectangle (5.5f, 8.5f, 5.0f, 5.0f, 1.0f);
                break;
            case ButtonIcon::autoGain: // an up and a down arrow: the level corrected either way
                p.startNewSubPath (5.0f, 14.0f);
                p.lineTo (5.0f, 3.0f);
                p.startNewSubPath (2.5f, 5.5f);
                p.lineTo (5.0f, 2.5f);
                p.lineTo (7.5f, 5.5f);
                p.startNewSubPath (11.0f, 2.0f);
                p.lineTo (11.0f, 13.0f);
                p.startNewSubPath (8.5f, 10.5f);
                p.lineTo (11.0f, 13.5f);
                p.lineTo (13.5f, 10.5f);
                break;
            case ButtonIcon::none: break;
        }

        g.strokePath (p, stroke);
    }
}
