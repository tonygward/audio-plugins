#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include "SongsmithColours.h"
#include "SongsmithType.h"

// audio-plugins#445: how every adjustable numeric knob shows its value and takes a typed one, in one place.
//
//   Normal: the value is a plain label that blends into the panel (no box).
//   Double-click it (or click, where a plugin's own readout still opens on one click): the label is replaced, in place, by a small
//   recessed editor, selected for typing. Enter commits, Escape cancels, and losing focus commits a valid value and puts the old one
//   back if what was typed is not one. Opening or closing the editor never moves anything: the editor sits inside the label's own
//   bounds, sized to the text it can show (sign, digits and unit, with a little padding), not to the room the label has.
//
// ValueReadout is the label and its compact editor. KnobValueField binds one to a Slider with the plugin's own value text. The shared
// look and feel gives every slider's built-in value box a ValueReadout (createSliderTextBox), so Songsmith EQ's Gain, the compressors'
// knobs, the Maximiser's dial and every Output trim all behave the same.
namespace Songsmith::UI
{
    class ValueReadout : public juce::Label
    {
    public:
        static constexpr int editorPadding = 7, editorMinWidth = 30, editorHeightPadding = 6;

        ValueReadout()
        {
            setJustificationType (juce::Justification::centred);
            setFont (juce::Font (numbers (Type::control)));
            setColour (juce::Label::textColourId, Colours::text);
            setColour (juce::Label::backgroundWhenEditingColourId, Colours::recess);
            setColour (juce::Label::textWhenEditingColourId, Colours::text);
            setColour (juce::Label::outlineWhenEditingColourId, Colours::edge);
            setMinimumHorizontalScale (1.0f);
            setEditable (false, true, false);   // double-click types; Enter commits; Escape cancels; losing focus commits
        }

        // audio-plugins#445: asked before an edited text is taken; false puts the old text back and tells nobody (a slider's own value box would
        // otherwise read "loud" as 0). Empty: everything is taken (the knob's own field decides, as KnobValueField does).
        std::function<bool (const juce::String&)> acceptText;

        // Every text the field can show (the lowest value, the highest and the current one, as formatted), so the editor is as wide
        // as the widest of them and does not change size while digits do. Empty: just what the label shows now.
        std::function<juce::StringArray()> expectedTexts;

        // The editor's bounds inside this label: as wide as the widest expected text and a little padding, centred, and as high as
        // the text and a little padding. Never bigger than the label, so nothing outside it is covered.
        juce::Rectangle<int> getEditorBounds() const
        {
            const auto font = getLookAndFeel().getLabelFont (const_cast<ValueReadout&> (*this));
            auto texts = expectedTexts ? expectedTexts() : juce::StringArray();
            texts.add (getText());
            float widest = 0.0f;
            for (const auto& t : texts)
            {
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (font, t, 0.0f, 0.0f);
                widest = juce::jmax (widest, glyphs.getBoundingBox (0, -1, false).getWidth());
            }
            const int width = juce::jlimit (juce::jmin (editorMinWidth, getWidth()), getWidth(), (int) std::ceil (widest) + 2 * editorPadding);
            const int height = juce::jmin (getHeight(), (int) std::ceil (font.getHeight()) + editorHeightPadding);
            return juce::Rectangle<int> (width, height).withCentre (getLocalBounds().getCentre());
        }

    protected:
        void editorShown (juce::TextEditor* editor) override
        {
            textBeforeEditing = getText();
            juce::Label::editorShown (editor);
        }

        void textWasEdited() override
        {
            if (acceptText && ! acceptText (getText()))
            {
                setText (textBeforeEditing, juce::dontSendNotification);
                return;
            }
            juce::Label::textWasEdited();
        }

    public:
        void resized() override
        {
            juce::Label::resized();
            if (auto* editor = getCurrentTextEditor())
                editor->setBounds (getEditorBounds());
        }

    private:
        juce::String textBeforeEditing;
    };

    // audio-plugins#445: whether text typed into a slider's own value box is something to try: it holds a number, or it is the name of one of a
    // stepped slider's steps. Anything else ("loud") is refused rather than read as 0.
    inline bool sliderTextLooksUsable (juce::Slider& slider, const juce::String& raw)
    {
        const auto text = raw.trim();
        if (text.isEmpty())
            return false;
        if (text.containsAnyOf ("0123456789"))
            return true;
        const double interval = slider.getInterval();
        if (interval >= 1.0 && (slider.getMaximum() - slider.getMinimum()) / interval <= 24.0)
            for (double v = slider.getMinimum(); v <= slider.getMaximum() + 1.0e-9; v += interval)
                if (slider.getTextFromValue (v).trim().equalsIgnoreCase (text))
                    return true;
        return false;
    }

    // A readout bound to a Slider. The slider's own parameter attachment does the rest: a typed value goes through setValue, so it is
    // one automation gesture, the knob and the display follow, and a preset or host change updates the text.
    class KnobValueField : public ValueReadout
    {
    public:
        using Formatter = std::function<juce::String (float)>;
        // Typed text to a value in the slider's units: false if the text is not a usable value.
        using Parser = std::function<bool (const juce::String&, double&)>;

        KnobValueField (juce::Slider& s, Formatter format, const juce::String& knobName)
            : slider (s), formatter (std::move (format))
        {
            setTitle (knobName + " value");
            setTooltip (knobName + ": double-click the number to type an exact value, then press Enter. Escape keeps the old value.");
            onTextChange = [this] { if (! commitText (getText())) refresh(); };
            expectedTexts = [this]
            {
                juce::StringArray t;
                t.add (formatter ((float) slider.getMinimum()));
                t.add (formatter ((float) slider.getMaximum()));
                t.add (formatter ((float) slider.getValue()));
                return t;
            };
            // Keep whatever the plugin already does when the knob moves, and keep the text in step with it.
            const auto previous = slider.onValueChange;
            slider.onValueChange = [this, previous] { if (previous) previous(); refresh(); };
            refresh();
        }

        void refresh()
        {
            if (! isBeingEdited())
                setText (formatter ((float) slider.getValue()), juce::dontSendNotification);
        }

        juce::String getValueText() const { return formatter ((float) slider.getValue()); }

        // A plugin whose text is not plain numbers (the Optical Leveller's "Flat") supplies its own reading.
        Parser parse;

        // Reads typed text and sets the knob, as the musician would by typing and pressing Enter. Returns false, changing nothing,
        // for text that is not a usable value; a number outside the knob's range stops at the end of the range, never wraps; a
        // stepped knob takes the nearest step.
        bool commitText (const juce::String& text)
        {
            double value = slider.getValue();
            if (parse ? ! parse (text, value) : ! readValue (text, value))
                return false;
            if (! std::isfinite (value))
                return false;
            value = juce::jlimit (slider.getMinimum(), slider.getMaximum(), value);
            slider.setValue (value, juce::sendNotificationSync);
            setText (formatter ((float) slider.getValue()), juce::dontSendNotification);   // shows the snapped, clamped value
            return true;
        }

        // The steps of a stepped knob, if it is one (a whole-number interval over a short range): its value for each step.
        bool isStepped() const
        {
            const double steps = slider.getInterval() > 0.0 ? (slider.getMaximum() - slider.getMinimum()) / slider.getInterval() : 1.0e9;
            return slider.getInterval() >= 1.0 && steps <= 24.0;
        }

    private:
        // The first number in a text, with its sign: "-3.5 dB" is -3.5; "4:1" is 4.
        static bool firstNumber (const juce::String& text, double& out)
        {
            auto p = text.getCharPointer();
            while (*p != 0 && ! (juce::CharacterFunctions::isDigit (*p) || ((*p == '-' || *p == '+' || *p == '.') && juce::CharacterFunctions::isDigit (*(p + 1)))))
                ++p;
            if (*p == 0)
                return false;
            const auto start = p;
            if (*p == '-' || *p == '+')
                ++p;
            int dots = 0;
            while (juce::CharacterFunctions::isDigit (*p) || (*p == '.' && dots++ == 0))
                ++p;
            out = juce::String (start, p).getDoubleValue();
            return std::isfinite (out);
        }

        bool readValue (const juce::String& raw, double& value) const
        {
            const auto text = raw.trim().replace (juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")), "-");
            if (text.isEmpty())
                return false;

            if (isStepped())
            {
                // A step's own name ("Auto", "4:1") is read exactly; otherwise the nearest step by the number in its name.
                const int steps = juce::roundToInt ((slider.getMaximum() - slider.getMinimum()) / slider.getInterval());
                for (int i = 0; i <= steps; ++i)
                {
                    const double v = slider.getMinimum() + i * slider.getInterval();
                    if (formatter ((float) v).trim().equalsIgnoreCase (text))
                    {
                        value = v;
                        return true;
                    }
                }
                double typed = 0.0;
                if (! firstNumber (text, typed))
                    return false;
                double best = slider.getValue(), bestDistance = 1.0e30;
                for (int i = 0; i <= steps; ++i)
                {
                    const double v = slider.getMinimum() + i * slider.getInterval();
                    double named = 0.0;
                    if (firstNumber (formatter ((float) v), named) && std::abs (named - typed) < bestDistance)
                    {
                        bestDistance = std::abs (named - typed);
                        best = v;
                    }
                }
                if (bestDistance > 1.0e29)
                    return false;
                value = best;
                return true;
            }

            double typed = 0.0;
            if (! firstNumber (text, typed))
                return false;
            // A knob whose text is a scaled value (a 0 to 1 parameter shown as 0 to 100 %): the typed number is in the shown scale.
            {
                double shownMin = 0.0, shownMax = 0.0;
                const double lo = slider.getMinimum(), hi = slider.getMaximum();
                if (hi != lo && firstNumber (formatter ((float) lo), shownMin) && firstNumber (formatter ((float) hi), shownMax)
                    && std::abs (shownMax - shownMin) > 1.0e-9)
                {
                    const double k = (shownMax - shownMin) / (hi - lo);
                    const bool linear = std::abs (shownMin - (lo * k + (shownMin - lo * k))) < 1.0e-9 && std::abs (k - 1.0) > 1.0e-6
                                        && std::abs (shownMin - lo * k) < 1.0e-6 * juce::jmax (1.0, std::abs (shownMax));   // zero offset: only a pure scale
                    if (linear && std::abs (k) > 1.0e-3 && std::abs (k) < 1.0e4)
                    {
                        value = typed / k;
                        return true;
                    }
                }
            }
            // Frequencies: "2.5k" and "2.5 kHz" mean 2500 Hz; a bare number is in the unit the knob shows now ("kHz" or "Hz").
            const bool shownInKilohertz = formatter ((float) slider.getValue()).containsIgnoreCase ("khz");
            const bool typedKilo = text.containsIgnoreCase ("khz") || (text.endsWithIgnoreCase ("k"));
            const bool typedLetters = text.containsAnyOf ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ%");
            if (typedKilo || (shownInKilohertz && ! typedLetters && std::abs (typed) < 100.0 && slider.getMaximum() >= 1000.0))
                typed *= 1000.0;
            value = typed;
            return true;
        }

        juce::Slider& slider;
        Formatter formatter;
    };
}
