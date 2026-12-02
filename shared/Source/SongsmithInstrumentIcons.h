#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The instrument line drawings: Songsmith EQ's (EQ-38) in one place, so every plugin that names an instrument draws the same
// picture (audio-plugins#432). Scalable vector strokes in a 20 x 20 box; no font glyphs, files or DSP dependencies. The caller sets
// the colour. Songsmith EQ's Frequency Guide keeps the same order.
namespace Songsmith::UI
{
    enum class InstrumentIcon : int
    {
        acousticGuitar = 0, nylonGuitar, electricGuitar, bassGuitar, vocal, kickDrum, snareDrum, toms, drumBus, anyInstrument
    };
    inline constexpr int numInstrumentIcons = 10;

    inline void drawInstrumentIcon (juce::Graphics& g, int index, juce::Rectangle<float> bounds)
    {
        if (index < 0 || index >= numInstrumentIcons)
            return;
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::scale (bounds.getWidth() / 20.0f, bounds.getHeight() / 20.0f)
                            .translated (bounds.getX() * 20.0f / bounds.getWidth(),
                                         bounds.getY() * 20.0f / bounds.getHeight()));
        auto stroke = [&] (float x1, float y1, float x2, float y2)
        {
            g.drawLine (x1, y1, x2, y2, 1.4f);
        };
        if (index <= 3)  // Steel, nylon, electric and bass guitars
        {
            juce::Path body;
            if (index <= 1)
            {
                body.addEllipse (3.0f, 9.0f, 8.0f, 9.0f);
                body.addEllipse (5.5f, 6.8f, 5.0f, 6.0f);
            }
            else
            {
                body.startNewSubPath (3.0f, 16.5f);
                body.lineTo (3.0f, 9.0f);
                body.lineTo (7.5f, 11.0f);
                body.lineTo (10.0f, 7.0f);
                body.lineTo (12.5f, 13.5f);
                body.lineTo (9.0f, 18.0f);
                body.closeSubPath();
            }
            g.strokePath (body, juce::PathStrokeType (1.2f));
            stroke (9.0f, 8.0f, 14.5f, 2.0f);
            stroke (14.5f, 2.0f, 17.0f, 3.0f);
            stroke (15.0f, 2.0f, 17.5f, 4.0f);
            if (index <= 1)
            {
                g.drawEllipse (6.7f, 10.5f, 2.7f, 2.7f, 1.0f);
                stroke (5.0f, 15.0f, 9.0f, 15.0f);
                if (index == 1) // Classical: wider bridge and tie block
                    stroke (4.0f, 16.6f, 10.0f, 16.6f);
            }
            else
            {
                stroke (5.0f, 14.5f, 9.5f, 14.5f);
                if (index == 3) // Bass: long string path and two pickups
                    stroke (6.0f, 12.0f, 10.0f, 12.0f);
                else
                    g.fillEllipse (5.0f, 9.5f, 1.8f, 1.8f);
            }
        }
        else if (index == 4) // Vocal: microphone and stand
        {
            g.drawRoundedRectangle (7.0f, 2.0f, 6.0f, 10.0f, 3.0f, 1.4f);
            juce::Path cradle;
            cradle.addCentredArc (10.0f, 10.0f, 5.2f, 5.0f, 0.0f,
                                  juce::MathConstants<float>::pi,
                                  juce::MathConstants<float>::twoPi, true);
            g.strokePath (cradle, juce::PathStrokeType (1.4f));
            stroke (10.0f, 14.0f, 10.0f, 18.0f);
            stroke (6.0f, 18.0f, 14.0f, 18.0f);
        }
        else if (index == 5) // Kick: large drum with pedal
        {
            g.drawEllipse (3.0f, 3.0f, 14.0f, 14.0f, 1.5f);
            g.drawEllipse (6.0f, 6.0f, 8.0f, 8.0f, 1.0f);
            stroke (13.0f, 17.0f, 18.0f, 19.0f);
        }
        else if (index == 6) // Snare: shallow drum and sticks
        {
            g.drawEllipse (3.0f, 8.0f, 14.0f, 4.0f, 1.4f);
            stroke (3.0f, 10.0f, 3.0f, 15.0f);
            stroke (17.0f, 10.0f, 17.0f, 15.0f);
            stroke (3.0f, 15.0f, 17.0f, 15.0f);
            stroke (3.0f, 3.0f, 10.0f, 8.0f);
            stroke (17.0f, 3.0f, 10.0f, 8.0f);
        }
        else if (index == 7) // Toms: two drum heads
        {
            g.drawEllipse (1.5f, 5.0f, 8.0f, 5.0f, 1.3f);
            g.drawEllipse (10.5f, 5.0f, 8.0f, 5.0f, 1.3f);
            stroke (1.5f, 7.5f, 1.5f, 14.0f);
            stroke (9.5f, 7.5f, 9.5f, 14.0f);
            stroke (10.5f, 7.5f, 10.5f, 14.0f);
            stroke (18.5f, 7.5f, 18.5f, 14.0f);
            stroke (1.5f, 14.0f, 9.5f, 14.0f);
            stroke (10.5f, 14.0f, 18.5f, 14.0f);
        }
        else if (index == 8) // Drum bus: three channels joined to a mix bus
        {
            for (int y : { 4, 10, 16 })
            {
                g.drawEllipse (2.0f, (float) y - 1.5f, 3.0f, 3.0f, 1.2f);
                stroke (5.0f, (float) y, 12.0f, (float) y);
            }
            stroke (12.0f, 4.0f, 12.0f, 16.0f);
            stroke (12.0f, 10.0f, 17.0f, 10.0f);
        }
        else // Any instrument: recognisable universal waveform
        {
            juce::Path wave;
            wave.startNewSubPath (1.5f, 10.0f);
            wave.lineTo (4.0f, 10.0f);
            wave.lineTo (6.0f, 5.0f);
            wave.lineTo (8.5f, 15.0f);
            wave.lineTo (11.5f, 3.0f);
            wave.lineTo (14.0f, 13.0f);
            wave.lineTo (16.0f, 10.0f);
            wave.lineTo (18.5f, 10.0f);
            g.strokePath (wave, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}
