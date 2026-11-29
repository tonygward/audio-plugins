#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "../../shared/Source/SongsmithLookAndFeel.h"

// Look of the Songsmith Optical Leveller editor: an original dark-panel design informed by the hardware's
// two-knob control layout (not a copy of its faceplate). Everything is drawn as vectors in design units, so it
// scales cleanly to any interface size and display density.
namespace Opt::UI
{
    namespace Colours
    {
        // The shared Songsmith neutrals (shared/Source/SongsmithColours.h)...
        inline const juce::Colour panel      = Songsmith::UI::Colours::panel;
        inline const juce::Colour panelLight = Songsmith::UI::Colours::panelLight;
        inline const juce::Colour recess     = Songsmith::UI::Colours::recess;
        inline const juce::Colour text       = Songsmith::UI::Colours::text;
        inline const juce::Colour textDim    = Songsmith::UI::Colours::textDim;
        // ...the leveller's accent (a soft sky blue), and colours only the meter uses.
        inline const juce::Colour accent     { 0xff7fb2e5 };
        // The grey of the textured faceplate (OPT-02): lit from the top, deeper at the bottom.
        inline const juce::Colour plateTop    { 0xff9a9ea5 };
        inline const juce::Colour plateBottom { 0xff868a91 };
        // Ink for the words and numbers printed on the plate (songsmithstudio#19): dark, so they read on the lighter grey (4.5:1 or more).
        inline const juce::Colour plateInk    { 0xff15171a };
        inline const juce::Colour plateInkDim { 0xff1a1c20 };
        inline const juce::Colour meterFace  { 0xfff1e6c8 };
        inline const juce::Colour meterInk   { 0xff2a2620 };
        inline const juce::Colour meterRed   { 0xffb8402e };
    }

    // The shared Songsmith typeface and type scale (shared/Source/SongsmithType.h).
    using Songsmith::UI::Weight;
    using Songsmith::UI::typeface;
    using Songsmith::UI::font;
    using Songsmith::UI::numbers;
    namespace Type = Songsmith::UI::Type;

    // audio-plugins#391: each model has its own faceplate, and the knob caps and the Output section follow it. Original designs,
    // not copies of any hardware faceplate.
    //   Silver:      light brushed silver with dark ink (the faceplate every earlier version had).
    //   Grey:        a darker, hammered grey finish (a fine mottled texture instead of the brushed grain), with light ink.
    //   Solid State: black anodised, brushed, with light ink.
    enum class Texture { brushed, hammered };

    struct ModelLook
    {
        juce::Colour plateTop, plateBottom;   // the plate's shading, lit from the top
        juce::Colour ink, inkDim;             // words, numbers and the knob pointers printed on it (4.5:1 or more on the plate)
        Texture texture = Texture::brushed;
    };

    inline ModelLook lookFor (int model)
    {
        switch (model)
        {
            case 1:  return { juce::Colour (0xff565c64), juce::Colour (0xff464a51), juce::Colour (0xfff0f1f3), juce::Colour (0xffd8dbdf), Texture::hammered };
            case 2:  return { juce::Colour (0xff2e3034), juce::Colour (0xff1f2023), juce::Colour (0xffeceef0), juce::Colour (0xffc4c7cc), Texture::brushed };
            default: return { Colours::plateTop, Colours::plateBottom, Colours::plateInk, Colours::plateInkDim, Texture::brushed };
        }
    }

    // Fonts, buttons, knobs and combo boxes come from the shared Songsmith::UI::LookAndFeelBase.
    class LookAndFeel : public Songsmith::UI::LookAndFeelBase
    {
    public:
        LookAndFeel() : LookAndFeelBase (Colours::accent)
        {
            setColour (juce::Label::textColourId, Colours::text);
            setModel (0);
        }

        // audio-plugins#391: the model in use, so the knob caps and pointers follow its faceplate.
        void setModel (int model)
        {
            modelIndex = juce::jlimit (0, 2, model);
            look = lookFor (modelIndex);
            // audio-plugins#386: the pointer is in the plate's ink on the metal caps, so the position reads clearly.
            setColour (juce::Slider::rotarySliderFillColourId, look.ink);
        }

        int getModel() const noexcept { return modelIndex; }
        const ModelLook& getLook() const noexcept { return look; }

        // audio-plugins#386, #391: the knob caps are spun metal in the faceplate's own colour: lit from the top left, fine
        // concentric machining rings, a bevelled rim. Silver caps on Silver, grey on Grey, black on Solid State.
        void drawKnobCap (juce::Graphics& g, juce::Rectangle<float> cap, juce::Slider& s) override
        {
            const auto c = cap.getCentre();
            const float r = cap.getWidth() * 0.5f;
            const float alpha = s.isEnabled() ? 1.0f : 0.6f;

            // A soft drop shadow, then the rim (a darker bevel), then the face.
            g.setColour (juce::Colours::black.withAlpha (0.35f * alpha));
            g.fillEllipse (cap.translated (1.0f, 1.5f));
            g.setGradientFill (juce::ColourGradient (look.plateTop.brighter (0.35f), c.x - r, c.y - r,
                                                     look.plateBottom.darker (0.45f), c.x + r, c.y + r, false));
            g.fillEllipse (cap);
            const auto face = cap.reduced (juce::jmax (1.5f, r * 0.09f));
            g.setGradientFill (juce::ColourGradient (look.plateTop.brighter (0.22f), c.x - r * 0.6f, c.y - r * 0.7f,
                                                     look.plateBottom.darker (0.18f), c.x + r * 0.6f, c.y + r * 0.8f, true));
            g.fillEllipse (face);

            // Concentric machining rings, lighter and darker in turn, so the cap reads as metal.
            const float fr = face.getWidth() * 0.5f;
            for (float k = 0.18f; k < 0.98f; k += 0.075f)
            {
                const bool light = ((int) (k * 100.0f) / 7) % 2 == 0;
                g.setColour ((light ? juce::Colours::white : juce::Colours::black).withAlpha ((light ? 0.07f : 0.06f) * alpha));
                g.drawEllipse (juce::Rectangle<float> (fr * 2.0f * k, fr * 2.0f * k).withCentre (c), 0.7f);
            }
            // A sheen across the top left, as metal catches the light.
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f * alpha), c.x - fr * 0.5f, c.y - fr * 0.6f,
                                                     juce::Colours::transparentWhite, c.x + fr * 0.2f, c.y + fr * 0.2f, true));
            g.fillEllipse (face);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.drawEllipse (cap, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.25f * alpha));
            g.drawEllipse (face, 0.6f);
        }

    private:
        int modelIndex = 0;
        ModelLook look;
    };
}
