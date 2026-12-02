#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "SongsmithColours.h"
#include "SongsmithType.h"
#include "SongsmithInstrumentIcons.h"
#include "SongsmithLevelTargets.h"

// audio-plugins#432: the choices a Set Levels dialog shows before it listens, as one reusable block:
//
//   1. Instrument or use      a drop-down (not a grid of buttons) with Songsmith EQ's instrument pictures
//   2. Recommended range      for the one chosen
//   3. Target                 an editable number with its unit, filled from the choice; typing in it never changes the choice
//   4. Guidance               play the loudest part; the target is peak gain reduction, not output level
//
// The plugin puts its own Start Listening button under it (so the button, the ear and the cancel workflow stay the plugin's) and
// reads target(). The block draws nothing outside the bounds it is given.
namespace Songsmith::UI
{
    // The drop-down: a recessed field showing the chosen picture and name, and a menu of every choice with its picture and range.
    class InstrumentDropdown : public juce::TextButton
    {
    public:
        static constexpr int rowHeight = 28, pictureSize = 18, pictureColumn = 30;

        InstrumentDropdown() : juce::TextButton ("Instrument or use")
        {
            setTitle ("Instrument or use");
            setTooltip ("Choose what you are compressing. The recommended peak gain reduction and the target below change to match.");
            onClick = [this] { showMenu(); };
        }

        void setSelected (int index)
        {
            selected = juce::jlimit (0, (int) LevelTargets::choices().size() - 1, index);
            setButtonText (LevelTargets::choices()[(size_t) selected].name);
            repaint();
        }

        int getSelected() const noexcept { return selected; }

        // Opens the menu (also used by tests); picking an entry calls onSelect.
        void showMenu()
        {
            juce::PopupMenu menu;
            // A menu with no look and feel of its own is drawn with JUCE's default fonts (audio-plugins#430).
            menu.setLookAndFeel (&getLookAndFeel());
            const auto& list = LevelTargets::choices();
            for (size_t i = 0; i < list.size(); ++i)
                menu.addCustomItem ((int) i + 1, std::make_unique<Item> (list[i], (int) i == selected, getWidth(), accentColour), nullptr);

            juce::Component::SafePointer<InstrumentDropdown> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                                [safe] (int result)
                                {
                                    if (safe == nullptr || result <= 0)
                                        return;
                                    safe->setSelected (result - 1);
                                    if (safe->onSelect)
                                        safe->onSelect (result - 1);
                                });
        }

        std::function<void (int)> onSelect;
        void setAccent (juce::Colour c) { accentColour = c; repaint(); }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto area = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (Colours::recess.withAlpha (down ? 1.0f : 0.9f));
            g.fillRoundedRectangle (area, 4.0f);
            g.setColour (over || hasKeyboardFocus (false) ? accentColour.withAlpha (0.9f) : Colours::edge);
            g.drawRoundedRectangle (area, 4.0f, 1.0f);

            const auto& c = LevelTargets::choices()[(size_t) selected];
            g.setColour (Colours::text);
            drawInstrumentIcon (g, c.icon, { 9.0f, area.getCentreY() - pictureSize * 0.5f, (float) pictureSize, (float) pictureSize });
            g.setFont (juce::Font (font (Type::control)));
            g.drawText (c.name, juce::Rectangle<float> ((float) pictureColumn + 6.0f, 0.0f, area.getWidth() - (float) pictureColumn - 30.0f, area.getHeight()),
                        juce::Justification::centredLeft, true);

            // The chevron.
            const float cx = area.getRight() - 14.0f, cy = area.getCentreY();
            juce::Path chevron;
            chevron.startNewSubPath (cx - 4.0f, cy - 2.0f);
            chevron.lineTo (cx, cy + 2.0f);
            chevron.lineTo (cx + 4.0f, cy - 2.0f);
            g.setColour (Colours::textDim);
            g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

    private:
        // One menu entry: the picture, the name and, dimmer on the right, the recommended range.
        struct Item : juce::PopupMenu::CustomComponent
        {
            Item (const LevelTargets::Choice& choiceIn, bool tickedIn, int widthIn, juce::Colour accentIn)
                : choice (choiceIn), ticked (tickedIn), minWidth (widthIn), accentColour (accentIn) {}

            void getIdealSize (int& w, int& h) override { w = juce::jmax (minWidth, 300); h = rowHeight; }

            void paint (juce::Graphics& g) override
            {
                auto r = getLocalBounds();
                if (isItemHighlighted())
                {
                    g.setColour (accentColour.withAlpha (0.35f));
                    g.fillRect (r);
                }
                g.setColour (Colours::text);
                drawInstrumentIcon (g, choice.icon, { 9.0f, (float) r.getCentreY() - pictureSize * 0.5f, (float) pictureSize, (float) pictureSize });
                g.setFont (juce::Font (font (Type::control, ticked ? Weight::SemiBold : Weight::Regular)));
                g.drawText (choice.name, r.withTrimmedLeft (pictureColumn + 6).withTrimmedRight (86), juce::Justification::centredLeft, true);
                g.setColour (Colours::textDim);
                g.setFont (juce::Font (numbers (Type::hint)));
                g.drawText (LevelTargets::rangeText (choice), r.removeFromRight (82), juce::Justification::centredRight, false);
            }

            LevelTargets::Choice choice;
            bool ticked;
            int minWidth;
            juce::Colour accentColour;
        };

        int selected = LevelTargets::defaultIndex();
        juce::Colour accentColour { 0xff7fb2e5 };
    };

    class LevelTargetSetup : public juce::Component
    {
    public:
        static constexpr int dropdownLabelHeight = 16, dropdownHeight = 28, rangeHeight = 18, targetRowHeight = 30, errorHeight = 18,
                             guidanceHeight = 50, gap = 6;
        static constexpr int preferredHeight = dropdownLabelHeight + dropdownHeight + gap + rangeHeight + gap + targetRowHeight + errorHeight
                                               + guidanceHeight;

        LevelTargetSetup()
        {
            setTitle ("Set Levels choices");
            setFocusContainerType (juce::Component::FocusContainerType::focusContainer);

            style (instrumentCaption, Type::control, Weight::Medium, Colours::textDim);
            instrumentCaption.setText ("Instrument or use", juce::dontSendNotification);
            style (range, Type::hint, Weight::Regular, Colours::textDim);
            range.setTitle ("Recommended peak gain reduction");
            style (targetCaption, Type::control, Weight::Medium, Colours::text);
            targetCaption.setText ("Target peak gain reduction", juce::dontSendNotification);
            targetCaption.setTooltip ("The most gain reduction you want on the loudest peaks. Change it to any value from "
                                      + LevelTargets::number (LevelTargets::minTargetDb) + " to " + LevelTargets::number (LevelTargets::maxTargetDb)
                                      + " dB; the instrument above stays as it is.");
            style (error, Type::hint, Weight::SemiBold, Colours::text);
            error.setTitle ("Target problem");
            style (guidance, Type::hint, Weight::Regular, Colours::textDim);
            guidance.setText ("Play the loudest section of the song while it listens. The target is the most gain reduction on the loudest peaks. "
                              "It is not the output level, and it is not constant compression.",
                              juce::dontSendNotification);

            field.setFont (juce::Font (numbers (Type::control)));
            field.setJustificationType (juce::Justification::centred);
            field.setColour (juce::Label::textColourId, Colours::text);
            field.setColour (juce::Label::backgroundColourId, Colours::recess.withAlpha (0.9f));
            field.setColour (juce::Label::backgroundWhenEditingColourId, Colours::recess);
            field.setColour (juce::Label::textWhenEditingColourId, Colours::text);
            field.setColour (juce::Label::outlineWhenEditingColourId, Colours::edge);
            field.setEditable (false, true, false);   // click or double-click to type, Enter applies, Escape cancels
            field.setTitle ("Target peak gain reduction in decibels");
            field.setTooltip (targetCaption.getTooltip());
            field.onTextChange = [this] { commitText (field.getText()); };

            dropdown.onSelect = [this] (int index) { choose (index); };

            for (auto* c : std::initializer_list<juce::Component*> { &instrumentCaption, &dropdown, &range, &targetCaption, &field, &error, &guidance })
                addAndMakeVisible (c);
            error.setVisible (false);
            choose (LevelTargets::defaultIndex());
        }

        // Picks an instrument or use: shows its range and fills the target with its default.
        void choose (int index)
        {
            const auto& c = LevelTargets::choices()[(size_t) juce::jlimit (0, (int) LevelTargets::choices().size() - 1, index)];
            dropdown.setSelected (index);
            range.setText ("Recommended for " + juce::String (c.name).toLowerCase() + ": " + LevelTargets::rangeText (c) + " of peak gain reduction.",
                           juce::dontSendNotification);
            range.setTooltip (range.getText());
            setProblem ({});
            targetDb = c.defaultDb;
            field.setText (LevelTargets::format (targetDb), juce::dontSendNotification);
            if (onChanged)
                onChanged();
        }

        // Types a value as the musician would (also used by tests). Returns false, keeping the old target and saying why, when the
        // text is not a usable target. The chosen instrument never changes.
        bool commitText (const juce::String& text)
        {
            double v = targetDb;
            const auto problem = LevelTargets::parse (text, v);
            if (problem.isNotEmpty())
            {
                field.setText (LevelTargets::format (targetDb), juce::dontSendNotification);
                setProblem (problem);
                return false;
            }
            setProblem ({});
            targetDb = v;
            field.setText (LevelTargets::format (targetDb), juce::dontSendNotification);
            if (onChanged)
                onChanged();
            return true;
        }

        double target() const noexcept { return targetDb; }
        int selectedIndex() const noexcept { return dropdown.getSelected(); }
        const LevelTargets::Choice& selectedChoice() const { return LevelTargets::choices()[(size_t) dropdown.getSelected()]; }

        // Back to General and 3 dB (each time the dialog opens).
        void reset() { choose (LevelTargets::defaultIndex()); }

        void resized() override
        {
            auto r = getLocalBounds();
            instrumentCaption.setBounds (r.removeFromTop (dropdownLabelHeight));
            dropdown.setBounds (r.removeFromTop (dropdownHeight));
            r.removeFromTop (gap);
            range.setBounds (r.removeFromTop (rangeHeight));
            r.removeFromTop (gap);
            auto row = r.removeFromTop (targetRowHeight);
            field.setBounds (row.removeFromRight (96).withSizeKeepingCentre (96, 24));
            targetCaption.setBounds (row);
            error.setBounds (r.removeFromTop (errorHeight));
            guidance.setBounds (r);
        }

        void setAccent (juce::Colour c) { dropdown.setAccent (c); }
        InstrumentDropdown& getDropdown() noexcept { return dropdown; }
        juce::Label& getField() noexcept { return field; }
        juce::Label& getRange() noexcept { return range; }
        juce::Label& getError() noexcept { return error; }
        juce::Label& getGuidance() noexcept { return guidance; }

        std::function<void()> onChanged;

    private:
        static void style (juce::Label& l, float role, Weight weight, juce::Colour colour)
        {
            l.setFont (juce::Font (font (role, weight)));
            l.setColour (juce::Label::textColourId, colour);
            l.setJustificationType (juce::Justification::topLeft);
            l.setMinimumHorizontalScale (1.0f);   // wrap, never squash
            l.setInterceptsMouseClicks (true, false);
        }

        void setProblem (const juce::String& text)
        {
            error.setText (text, juce::dontSendNotification);
            error.setTooltip (text);
            error.setVisible (text.isNotEmpty());
        }

        InstrumentDropdown dropdown;
        juce::Label instrumentCaption, range, targetCaption, field, error, guidance;
        double targetDb = LevelTargets::generalTargetDb;
    };
}
