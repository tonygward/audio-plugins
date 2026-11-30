#pragma once

// audio-plugins#401: shared checks for the configuration row (Dither, then Oversampling, under Bypass) and for what the two
// controls do. Each plugin with the row calls these from its own tests, so every plugin is held to the same rules:
//
//   Songsmith::ConfigRowTests::checkProcessing<MyProcessor> (*this, "dither", "oversampling");
//   Songsmith::ConfigRowTests::checkLayout (*this, bypass, ditherLabel, ditherBox, oversamplingBox, firstPanelTop);

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <functional>
#include <memory>
#include "../Source/SongsmithDropdown.h"

namespace Songsmith::ConfigRowTests
{
    inline void setChoice (juce::AudioProcessor& p, const char* id, int index)
    {
        for (auto* prm : p.getParameters())
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (prm); c != nullptr && c->paramID == id)
                c->setValueNotifyingHost (c->convertTo0to1 ((float) index));
    }

    inline juce::AudioParameterChoice* choice (juce::AudioProcessor& p, const char* id)
    {
        for (auto* prm : p.getParameters())
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (prm); c != nullptr && c->paramID == id)
                return c;
        return nullptr;
    }

    // A 220 Hz sine at -12 dBFS on every channel, 'blocks' blocks of 256 samples at 48 kHz. Returns the left output.
    inline std::vector<float> run (juce::AudioProcessor& p, int blocks, std::vector<float>* input = nullptr, float amplitude = 0.25f, long startSample = 0)
    {
        constexpr int blockSize = 256;
        const int numCh = p.getTotalNumOutputChannels();
        juce::AudioBuffer<float> buffer (numCh, blockSize);
        juce::MidiBuffer midi;
        std::vector<float> out;
        long n = startSample;   // a later call can continue the same sine
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < blockSize; ++i, ++n)
            {
                const float x = amplitude * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (double) n / 48000.0);
                for (int c = 0; c < numCh; ++c)
                    buffer.setSample (c, i, x);
                if (input != nullptr)
                    input->push_back (x);
            }
            p.processBlock (buffer, midi);
            for (int i = 0; i < blockSize; ++i)
                out.push_back (buffer.getSample (0, i));
        }
        return out;
    }

    // What Dither and Oversampling do, through the plugin's own processBlock.
    template <typename Processor>
    void checkProcessing (juce::UnitTest& t, const char* ditherId, const char* oversamplingId)
    {
        t.beginTest ("audio-plugins#401: Dither and Oversampling are Off by default, have the suite's choices, and work");

        {
            Processor p;
            auto* d = choice (p, ditherId);
            auto* o = choice (p, oversamplingId);
            t.expect (d != nullptr && o != nullptr, "both are host parameters");
            if (d == nullptr || o == nullptr)
                return;
            t.expectEquals (d->getIndex(), 0, "Dither is Off by default");
            t.expectEquals (o->getIndex(), 0, "Oversampling is Off by default");
            t.expect (d->choices == juce::StringArray { "Off", "16-bit", "24-bit" }, "Dither: Off, 16-bit, 24-bit");
            t.expect (o->choices == juce::StringArray { "Off", "2x", "4x" }, "Oversampling: Off, 2x, 4x");
            t.expectEquals (d->getName (100), juce::String ("Dither"));
            t.expectEquals (o->getName (100), juce::String ("Oversampling"));
        }

        // Each Oversampling setting: the latency is reported, the output stays finite and close to the level it has with Off.
        int latencies[3] = {};
        double rms[3] = {};
        for (int os = 0; os < 3; ++os)
        {
            Processor p;
            setChoice (p, oversamplingId, os);
            p.prepareToPlay (48000.0, 256);
            latencies[os] = p.getLatencySamples();
            const auto out = run (p, 80);
            double sum = 0.0;
            bool finite = true;
            for (size_t i = out.size() / 2; i < out.size(); ++i)
            {
                finite = finite && std::isfinite (out[i]);
                sum += (double) out[i] * (double) out[i];
            }
            rms[os] = std::sqrt (sum / (double) (out.size() / 2));
            t.expect (finite, "finite output at Oversampling setting " + juce::String (os));
        }
        t.expectEquals (latencies[0], 0, "Off adds no delay");
        t.expect (latencies[1] > 0 && latencies[2] > latencies[1], "2x and 4x report their delay to the host, 4x the longer ("
                  + juce::String (latencies[1]) + ", " + juce::String (latencies[2]) + " samples)");
        for (int os = 1; os < 3; ++os)
            t.expectWithinAbsoluteError (juce::Decibels::gainToDecibels ((float) rms[os]), juce::Decibels::gainToDecibels ((float) rms[0]), 0.5f,
                                         "the level hardly changes at setting " + juce::String (os));

        // Bypass with 4x: the dry sound comes out exactly, delayed by the reported latency, so it lines up with the processed one.
        {
            Processor p;
            setChoice (p, oversamplingId, 2);
            if (auto* bypass = p.getBypassParameter())
                bypass->setValueNotifyingHost (1.0f);
            p.prepareToPlay (48000.0, 256);
            const int latency = p.getLatencySamples();
            std::vector<float> in;
            const auto out = run (p, 20, &in);
            bool aligned = true;
            for (size_t i = 2048; i < out.size(); ++i)
                aligned = aligned && out[i] == in[i - (size_t) latency];
            t.expect (aligned, "bypassed at 4x, the output is the input delayed by exactly " + juce::String (latency) + " samples");
        }

        // Changing Oversampling while playing fades out and back in: no jump bigger than the sine's own step.
        {
            Processor p;
            p.prepareToPlay (48000.0, 256);
            auto out = run (p, 20);
            for (int os : { 1, 2, 0 })
            {
                setChoice (p, oversamplingId, os);
                const auto more = run (p, 20, nullptr, 0.25f, (long) out.size());
                out.insert (out.end(), more.begin(), more.end());
            }
            float worst = 0.0f;
            size_t where = 0;
            for (size_t i = 1; i < out.size(); ++i)
                if (std::abs (out[i] - out[i - 1]) > worst)
                {
                    worst = std::abs (out[i] - out[i - 1]);
                    where = i;
                }
            t.expectLessThan (worst, 0.05f, "no click when Oversampling changes during playback (largest step at sample " + juce::String ((int) where)
                                                + " of " + juce::String ((int) out.size()) + ")");
        }

        // Dither at 16 bits: every output sample sits on the 16-bit grid, and silence becomes a very quiet noise (never louder than
        // two steps). Off leaves the output off the grid.
        {
            Processor p;
            setChoice (p, ditherId, 1);
            p.prepareToPlay (48000.0, 256);
            const auto out = run (p, 40);
            constexpr double step = 1.0 / 32768.0;
            bool onGrid = true;
            for (auto v : out)
                onGrid = onGrid && std::abs ((double) v / step - std::round ((double) v / step)) < 1.0e-3;
            t.expect (onGrid, "16-bit Dither rounds every sample to 16 bits");

            Processor q;
            setChoice (q, ditherId, 1);
            q.prepareToPlay (48000.0, 256);
            const auto quiet = run (q, 40, nullptr, 0.0f);
            float peak = 0.0f;
            int nonZero = 0;
            for (size_t i = quiet.size() / 2; i < quiet.size(); ++i)
            {
                peak = juce::jmax (peak, std::abs (quiet[i]));
                nonZero += quiet[i] != 0.0f ? 1 : 0;
            }
            t.expect (nonZero > 0, "silence becomes a very quiet noise (TPDF dither)");
            t.expectLessOrEqual (peak, (float) (2.0 * step), "never louder than two 16-bit steps");

            Processor off;
            off.prepareToPlay (48000.0, 256);
            const auto plain = run (off, 40);
            bool allOnGrid = true;
            for (auto v : plain)
                allOnGrid = allOnGrid && std::abs ((double) v / step - std::round ((double) v / step)) < 1.0e-3;
            t.expect (! allOnGrid, "with Dither Off the output is not rounded");
        }
    }

    // Where the row sits, in the editor's design coordinates. firstPanelTop is the top of the first textured panel below the row.
    inline void checkLayout (juce::UnitTest& t, const juce::Component& bypass, const juce::Label& ditherLabel, const juce::ComboBox& dither,
                             const juce::ComboBox& oversampling, int firstPanelTop, int contentWidth)
    {
        t.beginTest ("audio-plugins#401: Dither, then Oversampling, on their own row directly under Bypass, above the panels");

        const auto b = bypass.getBounds(), l = ditherLabel.getBounds(), d = dither.getBounds(), o = oversampling.getBounds();
        t.expectEquals (o.getRight(), b.getRight(), "Oversampling right-aligned under Bypass");
        t.expect (o.getY() >= b.getBottom(), "the row is below the title bar's Bypass");
        t.expect (o.getBottom() <= firstPanelTop, "and above the panels (" + juce::String (o.getBottom()) + " <= " + juce::String (firstPanelTop) + ")");
        t.expect (d.getRight() < o.getX(), "Dither is to the left of Oversampling");
        t.expect (l.getRight() <= d.getX(), "its label is to the left of Dither");
        t.expect (d.getY() == o.getY() && l.getY() == o.getY() && d.getHeight() == o.getHeight(), "one row, one height");
        t.expect (l.getX() >= 0 && o.getRight() <= contentWidth, "inside the editor");
        t.expectEquals (ditherLabel.getText(), juce::String ("Dither"));
        t.expect (dither.isVisible() && oversampling.isVisible() && ditherLabel.isVisible(), "all three are shown");

        // The text fits: each box is at least as wide as its longest item needs.
        for (auto* box : { &dither, &oversampling })
        {
            const auto font = box->getLookAndFeel().getComboBoxFont (const_cast<juce::ComboBox&> (*box));
            t.expect (box->getWidth() >= Songsmith::UI::Dropdown::widthFor (*box, font), box->getTitle() + " is wide enough for its text");
        }
        t.expectEquals (oversampling.getItemText (0), Songsmith::UI::Dropdown::oversamplingText (0));
        t.expectEquals (dither.getItemText (1), juce::String ("16-bit"));
    }
}
