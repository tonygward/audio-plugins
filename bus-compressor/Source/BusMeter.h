#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include "BusLookAndFeel.h"
#include "BusParams.h"

namespace BusComp::UI
{
    // audio-plugins#371: the gain reduction meter is an analogue needle on a backlit face, as on a classic console bus
    // compressor. The needle rests at 0 dB (no reduction) at the right and swings left as the compressor turns the level
    // down, to 20 dB at the left end of the scale.

    // How far along the scale a reading sits, 0 (no reduction, the right end) to 1 (20 dB, the left end). A square-root
    // scale, so the first few decibels, where a bus compressor spends most of its time, get the most room; the printed
    // marks use the same function, so the needle always points at the right number.
    inline float needleFraction (float db) noexcept
    {
        return std::sqrt (juce::jlimit (0.0f, meterMaxDb, db) / meterMaxDb);
    }

    // The needle's angle in radians from vertical: +needleSwing at 0 dB, -needleSwing at 20 dB.
    inline constexpr float needleSwing = 0.80f;

    inline float needleAngle (float db) noexcept
    {
        return needleSwing - 2.0f * needleSwing * needleFraction (db);
    }

    // The numbers printed on the scale.
    inline constexpr std::array<int, 7> meterScaleMarks { 0, 2, 4, 6, 10, 14, 20 };

    // How the needle reads: instant rise, then a smooth fall (about a fifth of a second to lose most of the reading), so a
    // short reduction is still visible. Independent of the audio and tested.
    class Ballistics
    {
    public:
        static constexpr float fallSeconds = 0.15f;

        void reset (float db = 0.0f) noexcept { value = db; }

        float advance (float targetDb, float seconds) noexcept
        {
            targetDb = juce::jlimit (0.0f, meterMaxDb, targetDb);
            if (targetDb >= value)
                value = targetDb;
            else
                value = targetDb + (value - targetDb) * std::exp (-seconds / fallSeconds);
            return value;
        }

        float position() const noexcept { return value; }

    private:
        float value = 0.0f;
    };

    class NeedleMeter : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        NeedleMeter() { setTitle ("Gain Reduction"); }

        void setReading (float db, float seconds)
        {
            ballistics.advance (db, seconds);
            repaint();
        }

        // Where the needle pivots and how long it is, in the component's coordinates (for tests and painting).
        juce::Rectangle<float> getFace() const { return getLocalBounds().toFloat().reduced (8.0f); }
        juce::Point<float> getPivot() const    { const auto f = getFace(); return { f.getCentreX(), f.getBottom() - 14.0f }; }
        float getRadius() const                { const auto f = getFace(); return juce::jmin (f.getHeight() - 24.0f, f.getWidth() * 0.5f / std::sin (needleSwing) - 6.0f); }
        juce::Point<float> getNeedleTip() const { return getPivot().getPointOnCircumference (getRadius() * 0.94f, needleAngle (ballistics.position())); }

        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (Colours::recess);
            g.fillRoundedRectangle (r, 6.0f);

            // The backlit face: warm at the bottom centre, a little darker at the edges, under a glass shadow at the top.
            const auto face = getFace();
            g.setGradientFill (juce::ColourGradient (Colours::meterFace, face.getCentreX(), face.getBottom(),
                                                     Colours::meterFace.darker (0.16f), face.getX(), face.getY(), true));
            g.fillRoundedRectangle (face, 4.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.22f), 0.0f, face.getY(),
                                                     juce::Colours::transparentBlack, 0.0f, face.getY() + 18.0f, false));
            g.fillRoundedRectangle (face.withHeight (18.0f), 4.0f);

            const auto pivot = getPivot();
            const float radius = getRadius();
            const float arcR = radius * 0.74f;

            // The scale: an ink arc from 0 to 10 dB, red from 10 to 20 dB (a lot of reduction for a bus).
            juce::Path arc;
            arc.addCentredArc (pivot.x, pivot.y, arcR, arcR, 0.0f, needleAngle (10.0f), needleAngle (0.0f), true);
            g.setColour (Colours::meterInk);
            g.strokePath (arc, juce::PathStrokeType (1.2f));
            juce::Path red;
            red.addCentredArc (pivot.x, pivot.y, arcR, arcR, 0.0f, needleAngle (meterMaxDb), needleAngle (10.0f), true);
            g.setColour (Colours::meterRed);
            g.strokePath (red, juce::PathStrokeType (3.0f));

            // Ticks for every decibel to 10, then every 2 dB; numbers on the main marks.
            for (int db = 0; db <= (int) meterMaxDb; db += db < 10 ? 1 : 2)
            {
                const float a = needleAngle ((float) db);
                const bool major = std::find (meterScaleMarks.begin(), meterScaleMarks.end(), db) != meterScaleMarks.end();
                g.setColour (db > 10 ? Colours::meterRed : Colours::meterInk);
                g.drawLine ({ pivot.getPointOnCircumference (arcR, a), pivot.getPointOnCircumference (arcR + (major ? 9.0f : 5.0f), a) }, major ? 1.4f : 1.0f);
            }
            g.setFont (numbers (Type::control, Weight::Medium));
            for (int db : meterScaleMarks)
            {
                const auto t = pivot.getPointOnCircumference (arcR + 20.0f, needleAngle ((float) db));
                g.setColour (db > 10 ? Colours::meterRed : Colours::meterInk);
                g.drawText (juce::String (db), juce::Rectangle<float> (28.0f, 16.0f).withCentre (t), juce::Justification::centred);
            }

            // The unit on the face, under the arc (the readout under the meter names it).
            g.setColour (Colours::meterInk.withAlpha (0.75f));
            g.setFont (font (Type::hint, Weight::SemiBold));
            g.drawText ("dB", juce::Rectangle<float> (face.getX(), pivot.y - arcR * 0.42f, face.getWidth(), 16.0f), juce::Justification::centred);

            // The needle, clipped to the face, with a soft shadow, then the pivot cap.
            {
                juce::Graphics::ScopedSaveState state (g);
                g.reduceClipRegion (face.toNearestInt());
                const float a = needleAngle (ballistics.position());
                const auto tip = pivot.getPointOnCircumference (radius * 0.94f, a);
                g.setColour (juce::Colours::black.withAlpha (0.18f));
                g.drawLine ({ pivot.translated (2.0f, 2.0f), tip.translated (2.0f, 2.0f) }, 1.8f);
                g.setColour (Colours::meterInk);
                g.drawLine ({ pivot, tip }, 1.6f);
            }
            g.setGradientFill (juce::ColourGradient (Colours::panelLight.brighter (0.3f), pivot.x - 6.0f, pivot.y - 6.0f,
                                                     Colours::recess, pivot.x + 6.0f, pivot.y + 6.0f, false));
            g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (pivot));
        }

        Ballistics ballistics;
    };
}
