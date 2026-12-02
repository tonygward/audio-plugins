#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "../../shared/Source/SongsmithLookAndFeel.h"
#include "../../shared/Source/SongsmithButtonIcons.h"

// Look of the Songsmith Analog Desk editor: an original dark-panel design informed by the way a channel strip is arranged
// (input and filters, equaliser, dynamics), not a copy of any faceplate. Everything is drawn as vectors in design units, so
// it scales cleanly to any interface size and display density.
namespace Desk::UI
{
    namespace Colours
    {
        // The shared Songsmith neutrals (shared/Source/SongsmithColours.h)...
        inline const juce::Colour panel      = Songsmith::UI::Colours::panel;
        inline const juce::Colour panelLight = Songsmith::UI::Colours::panelLight;
        inline const juce::Colour recess     = Songsmith::UI::Colours::recess;
        inline const juce::Colour text       = Songsmith::UI::Colours::text;
        inline const juce::Colour textDim    = Songsmith::UI::Colours::textDim;
        // ...and the Analog Desk's accent (a cool teal).
        inline const juce::Colour accent     { 0xff6fb6c8 };
    }

    // The shared Songsmith typeface and type scale (shared/Source/SongsmithType.h).
    using Songsmith::UI::Weight;
    using Songsmith::UI::typeface;
    using Songsmith::UI::font;
    using Songsmith::UI::numbers;
    namespace Type = Songsmith::UI::Type;

    // Fonts, buttons, knobs and combo boxes come from the shared Songsmith::UI::LookAndFeelBase.
    class LookAndFeel : public Songsmith::UI::LookAndFeelBase
    {
    public:
        LookAndFeel() : LookAndFeelBase (Colours::accent)
        {
            setColour (juce::Label::textColourId, Colours::text);
        }

        // audio-plugins#431: an equaliser band's colour, on the rim and a faint tint of the knob face (also at neutral gain, when the value arc is
        // not drawn). Set by the editor on each band's Gain, Frequency and Q knobs; the other knobs stay neutral.
        static constexpr const char* bandRimProperty = "deskBandRim";

        // The picture and its label are one group, centred; the group never touches the edge. A label that would not fit at the usual size is set
        // at the smaller one (12 px, the suite's smallest), so nothing is clipped or squeezed.
        static constexpr float iconSize = 13.0f, iconGap = 5.0f, sidePadding = 5.0f;

        struct IconLayout
        {
            juce::Font font;
            float textWidth = 0.0f, groupWidth = 0.0f;
            bool fits = false;
        };

        static float textWidthOf (const juce::String& text, const juce::Font& f)
        {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText (f, text, 0.0f, 0.0f);
            return glyphs.getBoundingBox (0, -1, false).getWidth();
        }

        IconLayout iconLayoutFor (const juce::TextButton& b)
        {
            IconLayout out;
            const auto text = b.getButtonText();
            for (const float size : { Type::control, Type::hint })
            {
                out.font = juce::Font (font (size, Weight::Medium));
                out.textWidth = textWidthOf (text, out.font);
                out.groupWidth = iconSize + (text.isEmpty() ? 0.0f : iconGap + out.textWidth);
                out.fits = out.groupWidth + 2.0f * sidePadding <= (float) b.getWidth();
                if (out.fits)
                    break;
            }
            return out;
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool down) override
        {
            const auto icon = Songsmith::UI::getButtonIcon (b);
            if (icon == Songsmith::UI::ButtonIcon::none)
            {
                LookAndFeelBase::drawButtonText (g, b, over, down);
                return;
            }

            const auto layout = iconLayoutFor (b);
            const auto colour = b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                                    .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f);
            const auto area = b.getLocalBounds().toFloat();
            const float left = area.getCentreX() - layout.groupWidth * 0.5f;
            g.setColour (colour);
            Songsmith::UI::drawButtonIcon (g, icon, { left, area.getCentreY() - iconSize * 0.5f, iconSize, iconSize }, b.getToggleState());
            if (b.getButtonText().isNotEmpty())
            {
                g.setFont (layout.font);
                g.drawText (b.getButtonText(), juce::Rectangle<float> (left + iconSize + iconGap, area.getY(), layout.textWidth + 2.0f, area.getHeight()),
                            juce::Justification::centredLeft, false);
            }
        }

        // A little tactile detail on every cap: fine machining that runs out from the middle like the grain of a turned aluminium knob (it is not
        // the horizontal brushed grain of the panel), and a knurled rim. Both are faint and sit under the pointer, which stays plain.
        void drawKnobCap (juce::Graphics& g, juce::Rectangle<float> cap, juce::Slider& s) override
        {
            LookAndFeelBase::drawKnobCap (g, cap, s);
            const auto c = cap.getCentre();
            const float capR = cap.getWidth() * 0.5f;

            // Fine radial machining: 90 hairlines, alternately lit and shaded, from a small hub to the rim.
            for (int i = 0; i < 90; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / 90.0f;
                g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (i % 2 == 0 ? 0.05f : 0.09f));
                g.drawLine ({ c.getPointOnCircumference (capR * 0.30f, a), c.getPointOnCircumference (capR * 0.88f, a) }, 0.6f);
            }
            // The knurled rim: short ticks round the edge.
            for (int i = 0; i < 48; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / 48.0f;
                g.setColour (juce::Colours::white.withAlpha (0.16f));
                g.drawLine ({ c.getPointOnCircumference (capR * 0.90f, a), c.getPointOnCircumference (capR * 0.99f, a) }, 0.9f);
                g.setColour (juce::Colours::black.withAlpha (0.30f));
                g.drawLine ({ c.getPointOnCircumference (capR * 0.90f, a + 0.03f), c.getPointOnCircumference (capR * 0.99f, a + 0.03f) }, 0.7f);
            }
            // The hub.
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawEllipse (juce::Rectangle<float> (capR * 0.6f, capR * 0.6f).withCentre (c), 0.8f);

            // The band's colour: a faint tint over the face and a ring inside the rim, so a band's three knobs read as a group at any setting.
            if ((bool) s.getProperties().getWithDefault (bandRimProperty, false))
            {
                const auto band = s.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (s.isEnabled() ? 1.0f : 0.4f);
                g.setColour (band.withAlpha (0.10f));
                g.fillEllipse (cap.reduced (capR * 0.1f));
                g.setColour (band.withAlpha (0.85f));
                g.drawEllipse (cap.reduced (capR * 0.07f), juce::jmax (1.4f, capR * 0.07f));
            }
        }
    };
}
