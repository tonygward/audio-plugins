#pragma once

// audio-plugins#445 and #447: shared checks for every rotary knob, compiled into every plugin's test executable:
//   static SongsmithKnobTests<MyProcessor, MyEditor> sharedKnobTests { "MyPlugin" };
//
//   #445  every adjustable knob has a value readout that takes a typed value (double-click, Enter, Escape, losing focus), reads
//         negatives, decimals, units and steps, refuses what is not a number, clamps what is out of range, keeps the parameter
//         in step, and opens a compact editor inside the label's own bounds.
//   #447  every knob cap is drawn with the suite's straight-line finish (lines running out from the middle), never concentric rings.

#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <vector>
#include "../Source/SongsmithValueReadout.h"
#include "../Source/SongsmithLookAndFeel.h"

namespace Songsmith::UI::Testing
{
    // Every slider below a component, in the order the components were added.
    inline void collectSliders (juce::Component& parent, std::vector<juce::Slider*>& out)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* s = dynamic_cast<juce::Slider*> (child))
                out.push_back (s);
            collectSliders (*child, out);
        }
    }

    // The readout that belongs to a knob: the label its own slider owns (a built-in value box), or the suite's field its parent holds.
    inline ValueReadout* readoutFor (juce::Slider& s)
    {
        for (auto* child : s.getChildren())
            if (auto* r = dynamic_cast<ValueReadout*> (child))
                return r;
        if (auto* parent = s.getParentComponent())
            for (auto* child : parent->getChildren())
                if (auto* r = dynamic_cast<KnobValueField*> (child))
                    return r;
        return nullptr;
    }

    // JUCE's text editor acts on Enter, Escape and losing focus through a queued message, so the queue is run before anything is checked.
    // With a readout, it waits until that readout's editor has closed (up to about a second), which is the sign that JUCE has acted on the key,
    // however busy the machine is.
    inline void pump (ValueReadout* waitFor = nullptr)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
        for (int i = 0; i < 50 && waitFor != nullptr && waitFor->getCurrentTextEditor() != nullptr; ++i)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }

    // Types a value as the musician does: double-click, type, Enter. Returns the editor's bounds while it was open.
    inline juce::Rectangle<int> typeAndPressEnter (ValueReadout& readout, const juce::String& text)
    {
        readout.showEditor();
        auto* editor = readout.getCurrentTextEditor();
        if (editor == nullptr)
            return {};
        const auto bounds = editor->getBounds();
        editor->setText (text, false);
        editor->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
        pump (&readout);
        return bounds;
    }

    // Luminance (0 to 255) of a pixel.
    inline float luminance (const juce::Image& image, juce::Point<float> p)
    {
        const auto c = image.getPixelAt (juce::roundToInt (p.x), juce::roundToInt (p.y));
        return 0.299f * c.getRed() + 0.587f * c.getGreen() + 0.114f * c.getBlue();
    }

    // How rough a knob cap is going round it (A) and going out from the middle (B), in luminance steps between neighbouring samples.
    // Lines running out from the middle make A large and B small; concentric rings do the opposite; a plain cap has neither.
    struct CapRoughness { float aroundMiddle = 0.0f, outFromMiddle = 0.0f; };

    inline CapRoughness measureCap (juce::LookAndFeel& lf, int size)
    {
        juce::Slider knob (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        knob.setLookAndFeel (&lf);
        knob.setRange (0.0, 1.0);
        knob.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                  juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
        knob.getProperties().set (LookAndFeelBase::valueArcProperty, false);
        knob.setValue (0.0, juce::dontSendNotification);   // the pointer is at the lower left, away from where it is measured
        knob.setBounds (0, 0, size, size);
        const auto image = knob.createComponentSnapshot (knob.getLocalBounds(), false, 1.0f);
        knob.setLookAndFeel (nullptr);

        const auto c = juce::Point<float> ((float) size * 0.5f, (float) size * 0.5f);
        const float capR = ((float) size - 4.0f) * 0.5f * 0.86f;
        CapRoughness r;

        // Around, at 0.6 of the cap's radius, over the upper half (the pointer is not there).
        constexpr int around = 240;
        float previous = 0.0f, sum = 0.0f;
        for (int i = 0; i < around; ++i)
        {
            const float a = juce::degreesToRadians (-80.0f + 160.0f * (float) i / (float) (around - 1));
            const float v = luminance (image, c.getPointOnCircumference (capR * 0.6f, a));
            if (i > 0)
                sum += std::abs (v - previous);
            previous = v;
        }
        r.aroundMiddle = sum / (float) (around - 1);

        // Out, along the same stretch of the upper half, from 0.35 to 0.85 of the radius.
        constexpr int out = 48;
        sum = 0.0f;
        float total = 0.0f;
        for (int k = 0; k < 9; ++k)   // nine directions, averaged
        {
            const float a = juce::degreesToRadians (-60.0f + 15.0f * (float) k);
            float prev = 0.0f, s = 0.0f;
            for (int i = 0; i < out; ++i)
            {
                const float v = luminance (image, c.getPointOnCircumference (capR * (0.35f + 0.5f * (float) i / (float) (out - 1)), a));
                if (i > 0)
                    s += std::abs (v - prev);
                prev = v;
            }
            total += s / (float) (out - 1);
        }
        r.outFromMiddle = total / 9.0f;
        return r;
    }
}

template <class Processor, class Editor>
class SongsmithKnobTests final : public juce::UnitTest
{
public:
    explicit SongsmithKnobTests (const juce::String& category) : juce::UnitTest ("Shared Songsmith knobs: typed values and the straight-line finish (audio-plugins#445, #447)", category) {}

    void runTest() override
    {
        namespace T = Songsmith::UI::Testing;
        using namespace Songsmith::UI;

        Processor p;
        std::unique_ptr<Editor> editor (dynamic_cast<Editor*> (p.createEditor()));
        expect (editor != nullptr, "the editor opens");
        if (editor == nullptr)
            return;

        std::vector<juce::Slider*> sliders;
        T::collectSliders (*editor, sliders);
        std::vector<juce::Slider*> knobs;
        for (auto* s : sliders)
        {
            const auto style = s->getSliderStyle();
            if (style == juce::Slider::RotaryHorizontalVerticalDrag || style == juce::Slider::Rotary || style == juce::Slider::RotaryHorizontalDrag
                || style == juce::Slider::RotaryVerticalDrag)
                knobs.push_back (s);
        }

        beginTest ("Every adjustable knob has a value readout that is a plain label with a compact editor");
        {
            expectGreaterThan ((int) knobs.size(), 0, "the plugin has knobs");
            int checked = 0;
            for (auto* s : knobs)
            {
                const auto name = s->getTitle().isNotEmpty() ? s->getTitle() : juce::String ("a knob");
                auto* readout = T::readoutFor (*s);
                expect (readout != nullptr, name + " has a value readout");
                if (readout == nullptr)
                    continue;
                ++checked;
                if (s->isEnabled())
                    expect (readout->isEditable(), name + ": the value can be typed into");
                expect (readout->getText().isNotEmpty(), name + ": it shows its value");
            }
            expectGreaterThan (checked, 0);
        }

        beginTest ("Typing a value in each knob's readout sets it: its own text reads back, nonsense is refused, and the parameter follows");
        for (auto* s : knobs)
        {
            auto* readout = T::readoutFor (*s);
            if (readout == nullptr || ! s->isEnabled())
                continue;
            const auto name = s->getTitle().isNotEmpty() ? s->getTitle() : juce::String ("a knob");
            const double min = s->getMinimum(), max = s->getMaximum();

            // The knob's own text for a value in the middle of its range reads back to that value.
            double middle = s->snapValue (min + 0.37 * (max - min), juce::Slider::notDragging);
            s->setValue (middle, juce::sendNotificationSync);
            const auto shown = s->getTextFromValue (s->getValue());
            const double before = s->getValue();
            const auto other = s->snapValue (min + 0.62 * (max - min), juce::Slider::notDragging);
            s->setValue (other, juce::sendNotificationSync);
            const auto otherText = readout->getText();
            s->setValue (before, juce::sendNotificationSync);
            T::typeAndPressEnter (*readout, otherText);
            expectWithinAbsoluteError (s->getValue(), other, juce::jmax (1.0e-3, s->getInterval() * 0.51, (max - min) * 0.02),
                                       name + ": typing \"" + otherText + "\" sets that value (was \"" + shown + "\")");

            // Not a number: refused, and the old value and text stay.
            const double beforeBad = s->getValue();
            const auto textBefore = readout->getText();
            T::typeAndPressEnter (*readout, "loud");
            expectWithinAbsoluteError (s->getValue(), beforeBad, 1.0e-9, name + ": text that is not a number is refused");
            expectEquals (readout->getText(), textBefore, name + ": and the old text is shown again");

            // Escape cancels.
            readout->showEditor();
            if (auto* editor2 = readout->getCurrentTextEditor())
            {
                editor2->setText ("not going to be used", false);
                editor2->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                T::pump (readout);
            }
            expect (readout->getCurrentTextEditor() == nullptr, name + ": Escape closes the editor");
            expectWithinAbsoluteError (s->getValue(), beforeBad, 1.0e-9, name + ": and changes nothing");

            // Out of range: stops at the end of the range.
            T::typeAndPressEnter (*readout, "99999999");
            expect (s->getValue() <= max + 1.0e-6 && s->getValue() >= min - 1.0e-6, name + ": a number out of range stays in range");
        }

        beginTest ("The editor opens inside the label and is sized to the number, not to the room");
        for (auto* s : knobs)
        {
            auto* readout = T::readoutFor (*s);
            if (readout == nullptr || ! s->isEnabled())
                continue;
            const auto name = s->getTitle().isNotEmpty() ? s->getTitle() : juce::String ("a knob");
            const auto labelBounds = readout->getBounds();
            readout->showEditor();
            auto* ed = readout->getCurrentTextEditor();
            expect (ed != nullptr, name + ": double-clicking opens an editor");
            if (ed != nullptr)
            {
                const auto b = ed->getBounds();
                expect (readout->getLocalBounds().contains (b), name + ": the editor stays inside the label (" + b.toString() + " in " + readout->getLocalBounds().toString() + ")");
                expect (readout->getBounds() == labelBounds, name + ": opening it moves nothing");
                expect (b.getHeight() <= readout->getHeight(), name + ": and is no taller than the label");
                // As wide as the widest value it can show and a little padding, and no wider, so it is never an oversized generic box.
                const auto font = readout->getLookAndFeel().getLabelFont (*readout);
                auto texts = readout->expectedTexts ? readout->expectedTexts() : juce::StringArray();
                texts.add (readout->getText());
                float widest = 0.0f;
                for (const auto& text : texts)
                {
                    juce::GlyphArrangement glyphs;
                    glyphs.addLineOfText (font, text, 0.0f, 0.0f);
                    widest = juce::jmax (widest, glyphs.getBoundingBox (0, -1, false).getWidth());
                }
                expectLessOrEqual (b.getWidth(), juce::jmax (ValueReadout::editorMinWidth, (int) std::ceil (widest) + 2 * ValueReadout::editorPadding + 1),
                                   name + ": sized to its widest value (" + juce::String (widest, 1) + " px of text), not to the room");
                expectGreaterOrEqual (b.getWidth(), juce::jmin (ValueReadout::editorMinWidth, readout->getWidth()), name + ": but wide enough to type in");
                ed->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                T::pump (readout);
            }
            expect (readout->getBounds() == labelBounds, name + ": closing it moves nothing");
        }

        beginTest ("Every knob cap has the straight-line finish: lines run out from the middle, there are no concentric rings");
        {
            for (int size : { 150, 70 })
            {
                const auto r = T::measureCap (editor->getLookAndFeel(), size);
                logMessage ("  cap " + juce::String (size) + " px: around " + juce::String (r.aroundMiddle, 2) + ", out " + juce::String (r.outFromMiddle, 2));
                expectGreaterThan (r.aroundMiddle, r.outFromMiddle * 1.15f, "at " + juce::String (size) + " px the cap's grain runs out from the middle");
            }
        }
    }
};

//==============================================================================
// audio-plugins#445: the readout itself, with its text rules, on a bare slider (no plugin needed).
class SongsmithValueReadoutTests final : public juce::UnitTest
{
public:
    explicit SongsmithValueReadoutTests (const juce::String& category) : juce::UnitTest ("Shared Songsmith value readout (audio-plugins#445)", category) {}

    void runTest() override
    {
        namespace T = Songsmith::UI::Testing;
        using namespace Songsmith::UI;

        const auto dbText = [] (float v) { return (v > 0.05f ? "+" : "") + juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; };

        beginTest ("A decibel knob reads signs, decimals, units and the real minus sign; refuses words; clamps to its range");
        {
            juce::Slider s (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            s.setRange (-24.0, 24.0, 0.1);
            s.setValue (0.0, juce::dontSendNotification);
            KnobValueField f (s, dbText, "Gain");
            f.setBounds (0, 0, 110, 22);
            expectEquals (f.getText(), juce::String ("0.0 dB"), "plain label showing the value");
            expect (f.isEditable() && f.getCurrentTextEditor() == nullptr, "editable, and not open");

            expect (f.commitText ("+6")); expectWithinAbsoluteError (s.getValue(), 6.0, 1.0e-9);
            expect (f.commitText ("-3.5")); expectWithinAbsoluteError (s.getValue(), -3.5, 1.0e-9);
            expect (f.commitText ("-12.25 dB")); expectWithinAbsoluteError (s.getValue(), -12.25, 0.051, "snapped to the 0.1 dB step");
            expect (f.commitText (juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92") ) + "7.5 dB")); expectWithinAbsoluteError (s.getValue(), -7.5, 1.0e-9, "a real minus sign");
            expect (f.commitText ("250")); expectWithinAbsoluteError (s.getValue(), 24.0, 1.0e-9, "too high stops at the top");
            expect (f.commitText ("-250")); expectWithinAbsoluteError (s.getValue(), -24.0, 1.0e-9, "too low stops at the bottom");
            s.setValue (3.0, juce::dontSendNotification);
            f.refresh();
            for (auto* bad : { "", "   ", "loud", "dB", "--", "+" })
                expect (! f.commitText (bad), juce::String ("refused: \"") + bad + "\"");
            expectWithinAbsoluteError (s.getValue(), 3.0, 1.0e-9, "refusing changes nothing");
            expectEquals (f.getText(), dbText (3.0f));
        }

        beginTest ("The readout follows the knob, and a typed value is a single move of the slider (one gesture through the attachment)");
        {
            juce::Slider s (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            s.setRange (0.0, 100.0, 1.0);
            int moves = 0;
            s.onValueChange = [&moves] { ++moves; };   // the plugin's own callback is kept
            KnobValueField f (s, [] (float v) { return juce::String (juce::roundToInt (v)) + " %"; }, "Mix");
            s.setValue (40.0, juce::sendNotificationSync);
            expectEquals (f.getText(), juce::String ("40 %"), "the text follows the knob");
            expectEquals (moves, 1, "and the plugin's own callback still runs");
            expect (f.commitText ("75"));
            expectEquals (f.getText(), juce::String ("75 %"));
            expectEquals (moves, 2, "a typed value moves the knob once");
        }

        beginTest ("A stepped knob takes its step's own name, or the nearest step by the number in it");
        {
            juce::Slider s (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            s.setRange (0.0, 4.0, 1.0);
            const juce::StringArray release { "0.1 s", "0.3 s", "0.6 s", "1.2 s", "Auto" };
            KnobValueField f (s, [release] (float v) { return release[juce::jlimit (0, 4, juce::roundToInt (v))]; }, "Release");
            expect (f.isStepped());
            expect (f.commitText ("Auto")); expectEquals ((int) s.getValue(), 4, "a name is read exactly, in any case");
            expect (f.commitText ("auto")); expectEquals ((int) s.getValue(), 4);
            expect (f.commitText ("0.3")); expectEquals ((int) s.getValue(), 1, "a number picks the step that names it");
            expect (f.commitText ("1.1 s")); expectEquals ((int) s.getValue(), 3, "and the nearest one when it is between");
            expect (f.commitText ("0.6 s")); expectEquals ((int) s.getValue(), 2);
            expectEquals (f.getText(), juce::String ("0.6 s"), "the step's own text is shown");
            expect (! f.commitText ("fast"), "words that name no step are refused");
            expectEquals ((int) s.getValue(), 2);
        }

        beginTest ("A frequency knob reads \"2.5k\", \"2.5 kHz\" and a bare number in the unit it shows");
        {
            juce::Slider s (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            s.setRange (20.0, 20000.0, 1.0);
            s.setValue (3000.0, juce::dontSendNotification);
            KnobValueField f (s, [] (float hz) { return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz"; }, "Frequency");
            expect (f.commitText ("2.5k")); expectWithinAbsoluteError (s.getValue(), 2500.0, 1.0e-9);
            expect (f.commitText ("1.2 kHz")); expectWithinAbsoluteError (s.getValue(), 1200.0, 1.0e-9);
            s.setValue (3000.0, juce::dontSendNotification);
            expect (f.commitText ("4.5")); expectWithinAbsoluteError (s.getValue(), 4500.0, 1.0e-9, "a small bare number is in kHz while the knob shows kHz");
            expect (f.commitText ("800")); expectWithinAbsoluteError (s.getValue(), 800.0, 1.0e-9, "a bare 800 is Hz");
            expect (f.commitText ("90 Hz")); expectWithinAbsoluteError (s.getValue(), 90.0, 1.0e-9);
            expect (f.commitText ("1")); expectWithinAbsoluteError (s.getValue(), 20.0, 1.0e-9, "1 Hz stops at the lowest, 20 Hz");
        }

        beginTest ("A plugin's own reading can replace the default (a word such as Flat)");
        {
            juce::Slider s (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            s.setRange (0.0, 100.0, 1.0);
            s.setValue (55.0, juce::dontSendNotification);
            KnobValueField f (s, [] (float v) { return v < 0.5f ? juce::String ("Flat") : juce::String (juce::roundToInt (v)) + " %"; }, "Sensitivity");
            f.parse = [] (const juce::String& t, double& v)
            {
                if (t.trim().equalsIgnoreCase ("flat")) { v = 0.0; return true; }
                const auto digits = t.retainCharacters ("0123456789.");
                if (digits.isEmpty()) return false;
                v = digits.getDoubleValue();
                return true;
            };
            expect (f.commitText ("Flat")); expectEquals (f.getText(), juce::String ("Flat"));
            expect (f.commitText ("40")); expectEquals (f.getText(), juce::String ("40 %"));
            expect (! f.commitText ("high"));
        }

        beginTest ("The editor is compact and inside the label; Enter commits, Escape cancels, and losing focus commits");
        {
            juce::Slider s (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            s.setRange (-24.0, 24.0, 0.1);
            s.setValue (2.0, juce::dontSendNotification);
            KnobValueField f (s, dbText, "Gain");
            f.setBounds (10, 40, 160, 24);
            const auto label = f.getBounds();
            f.showEditor();
            auto* editor = f.getCurrentTextEditor();
            expect (editor != nullptr);
            if (editor != nullptr)
            {
                const auto b = editor->getBounds();
                expect (f.getLocalBounds().contains (b), "inside the label");
                expectLessThan (b.getWidth(), 100, "sized to \"+24.0 dB\" and a little padding, not to a 160 px label");
                expectGreaterThan (b.getWidth(), 40, "but wide enough for the widest value");
                expect (b.getCentreX() == f.getLocalBounds().getCentreX() || std::abs (b.getCentreX() - f.getLocalBounds().getCentreX()) <= 1, "centred where the text was");
                expect (b.getHeight() >= 16 && b.getHeight() <= 24, "about as tall as the text");
                expect (editor->getHighlightedRegion().getLength() == editor->getText().length(), "everything is selected, ready to type over");
                editor->setText ("-9", false);
                editor->keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
                T::pump (&f);
            }
            expect (f.getBounds() == label, "nothing moved");
            expectWithinAbsoluteError (s.getValue(), -9.0, 1.0e-9, "Enter commits");

            f.showEditor();
            if (auto* e = f.getCurrentTextEditor())
            {
                e->setText ("+20", false);
                e->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                T::pump (&f);
            }
            expectWithinAbsoluteError (s.getValue(), -9.0, 1.0e-9, "Escape cancels");
            expectEquals (f.getText(), dbText (-9.0f));

            f.showEditor();
            if (auto* e = f.getCurrentTextEditor())
            {
                e->setText ("+5.5", false);
                e->focusLost (juce::Component::focusChangedDirectly);   // clicking elsewhere
                T::pump (&f);
            }
            expect (f.getCurrentTextEditor() == nullptr, "losing focus closes the editor");
            expectWithinAbsoluteError (s.getValue(), 5.5, 1.0e-9, "and commits a valid value");

            f.showEditor();
            if (auto* e = f.getCurrentTextEditor())
            {
                e->setText ("rubbish", false);
                e->focusLost (juce::Component::focusChangedDirectly);
                T::pump (&f);
            }
            expectWithinAbsoluteError (s.getValue(), 5.5, 1.0e-9, "an invalid value is not taken when focus is lost");
            expectEquals (f.getText(), dbText (5.5f), "and the old text is back");
        }
    }
};
