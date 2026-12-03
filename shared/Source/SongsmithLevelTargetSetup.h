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
            setTooltip (LevelTargets::analogProfile().choiceTooltip);
            onClick = [this] { showMenu(); };
        }

        // audio-plugins#435: the table, and the words, come from the plugin's profile. It must outlive this button; LevelTargetSetup owns it.
        void setProfile (const LevelTargets::Profile* p)
        {
            profile = p != nullptr ? p : &LevelTargets::analogProfile();
            setTitle (profile->choiceCaption);
            setButtonText (profile->choiceCaption);
            setTooltip (profile->choiceTooltip);
            setSelected (juce::jlimit (0, (int) profile->choices.size() - 1, profile->defaultIndex));
        }

        void setSelected (int index)
        {
            selected = juce::jlimit (0, (int) profile->choices.size() - 1, index);
            setButtonText (profile->choices[(size_t) selected].name);
            repaint();
        }

        int getSelected() const noexcept { return selected; }

        // Opens the menu (also used by tests); picking an entry calls onSelect.
        void showMenu()
        {
            juce::PopupMenu menu;
            // A menu with no look and feel of its own is drawn with JUCE's default fonts (audio-plugins#430).
            menu.setLookAndFeel (&getLookAndFeel());
            const auto& list = profile->choices;
            for (size_t i = 0; i < list.size(); ++i)
                menu.addCustomItem ((int) i + 1, std::make_unique<Item> (list[i], profile->menuText ? profile->menuText (list[i]) : juce::String(),
                                                                         profile->showPictures, (int) i == selected, getWidth(), accentColour), nullptr);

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

            const auto& c = profile->choices[(size_t) selected];
            g.setColour (Colours::text);
            const float textLeft = profile->showPictures ? (float) pictureColumn + 6.0f : 12.0f;
            if (profile->showPictures)
                drawInstrumentIcon (g, c.icon, { 9.0f, area.getCentreY() - pictureSize * 0.5f, (float) pictureSize, (float) pictureSize });
            g.setFont (juce::Font (font (Type::control)));
            g.drawText (c.name, juce::Rectangle<float> (textLeft, 0.0f, area.getWidth() - textLeft - 30.0f, area.getHeight()),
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
            Item (const LevelTargets::Choice& choiceIn, const juce::String& rightIn, bool picturesIn, bool tickedIn, int widthIn, juce::Colour accentIn)
                : choice (choiceIn), right (rightIn), pictures (picturesIn), ticked (tickedIn), minWidth (widthIn), accentColour (accentIn) {}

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
                if (pictures)
                    drawInstrumentIcon (g, choice.icon, { 9.0f, (float) r.getCentreY() - pictureSize * 0.5f, (float) pictureSize, (float) pictureSize });
                g.setFont (juce::Font (font (Type::control, ticked ? Weight::SemiBold : Weight::Regular)));
                g.drawText (choice.name, r.withTrimmedLeft (pictures ? pictureColumn + 6 : 12).withTrimmedRight (86), juce::Justification::centredLeft, true);
                g.setColour (Colours::textDim);
                g.setFont (juce::Font (numbers (Type::hint)));
                g.drawText (right, r.removeFromRight (82), juce::Justification::centredRight, false);
            }

            LevelTargets::Choice choice;
            juce::String right;
            bool pictures, ticked;
            int minWidth;
            juce::Colour accentColour;
        };

        const LevelTargets::Profile* profile = &LevelTargets::analogProfile();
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

        // audio-plugins#435: a profile with a longer guidance (the Maximiser's) asks for more room under the target.
        void setGuidanceHeight (int h) { guidanceNow = juce::jmax (guidanceHeight, h); resized(); }
        int getPreferredHeight() const noexcept { return preferredHeight - guidanceHeight + guidanceNow; }

        LevelTargetSetup() : LevelTargetSetup (LevelTargets::analogProfile()) {}

        explicit LevelTargetSetup (LevelTargets::Profile profileIn) : profile (std::move (profileIn))
        {
            setTitle ("Set Levels choices");
            setFocusContainerType (juce::Component::FocusContainerType::focusContainer);

            style (instrumentCaption, Type::control, Weight::Medium, Colours::textDim);
            style (range, Type::hint, Weight::Regular, Colours::textDim);
            style (targetCaption, Type::control, Weight::Medium, Colours::text);
            style (error, Type::hint, Weight::SemiBold, Colours::text);
            error.setTitle ("Target problem");
            style (guidance, Type::hint, Weight::Regular, Colours::textDim);

            field.setFont (juce::Font (numbers (Type::control)));
            field.setJustificationType (juce::Justification::centred);
            field.setColour (juce::Label::textColourId, Colours::text);
            field.setColour (juce::Label::backgroundColourId, Colours::recess.withAlpha (0.9f));
            field.setColour (juce::Label::backgroundWhenEditingColourId, Colours::recess);
            field.setColour (juce::Label::textWhenEditingColourId, Colours::text);
            field.setColour (juce::Label::outlineWhenEditingColourId, Colours::edge);
            field.setEditable (false, true, false);   // click or double-click to type, Enter applies, Escape cancels
            field.onTextChange = [this] { commitText (field.getText()); };

            dropdown.onSelect = [this] (int index) { choose (index); };

            for (auto* c : std::initializer_list<juce::Component*> { &instrumentCaption, &dropdown, &range, &targetCaption, &field, &error, &guidance })
                addAndMakeVisible (c);
            error.setVisible (false);
            applyProfile();
        }

        // audio-plugins#435: swaps the table and the words (the plugin's own), then starts again on its default choice.
        void setProfile (LevelTargets::Profile p)
        {
            profile = std::move (p);
            applyProfile();
        }

        const LevelTargets::Profile& getProfile() const noexcept { return profile; }

        // Picks an instrument or use: shows its target and fills the target box with its default. Custom is the exception: it keeps the
        // number already there, because nothing the musician typed is overwritten except by choosing a named use.
        void choose (int index)
        {
            index = juce::jlimit (0, (int) profile.choices.size() - 1, index);
            const auto& c = profile.choices[(size_t) index];
            dropdown.setSelected (index);
            showDescription (c);
            setProblem ({});
            if (index != profile.customIndex)
            {
                targetDb = c.defaultDb;
                field.setText (profile.format (targetDb), juce::dontSendNotification);
            }
            if (onChanged)
                onChanged();
        }

        // Types a value as the musician would (also used by tests). Returns false, keeping the old target and saying why, when the
        // text is not a usable target. The chosen instrument never changes.
        bool commitText (const juce::String& text)
        {
            double v = targetDb;
            const auto problem = profile.parse (text, v);
            if (problem.isNotEmpty())
            {
                field.setText (profile.format (targetDb), juce::dontSendNotification);
                setProblem (problem);
                return false;
            }
            setProblem ({});
            targetDb = v;
            field.setText (profile.format (targetDb), juce::dontSendNotification);
            // audio-plugins#435: a number that is not the chosen use's own says Custom, so the drop-down never claims a recommendation the
            // target no longer follows. The number itself is untouched.
            if (profile.hasCustom() && dropdown.getSelected() != profile.customIndex
                && std::abs (v - profile.choices[(size_t) dropdown.getSelected()].defaultDb) > 0.049)
            {
                dropdown.setSelected (profile.customIndex);
                showDescription (profile.choices[(size_t) profile.customIndex]);
            }
            if (onChanged)
                onChanged();
            return true;
        }

        double target() const noexcept { return targetDb; }
        int selectedIndex() const noexcept { return dropdown.getSelected(); }
        const LevelTargets::Choice& selectedChoice() const { return profile.choices[(size_t) dropdown.getSelected()]; }

        // audio-plugins#435: starts from a number the musician already has (the last target used, or the one saved with the session):
        // the first named use that suggests exactly that number is shown, otherwise Custom. The number is never changed.
        void startFrom (double value)
        {
            int index = profile.hasCustom() ? profile.customIndex : profile.defaultIndex;
            for (size_t i = 0; i < profile.choices.size(); ++i)
                if ((int) i != profile.customIndex && std::abs (profile.choices[i].defaultDb - value) < 0.049)
                {
                    index = (int) i;
                    break;
                }
            dropdown.setSelected (index);
            showDescription (profile.choices[(size_t) index]);
            setProblem ({});
            targetDb = value;
            field.setText (profile.format (targetDb), juce::dontSendNotification);
            if (onChanged)
                onChanged();
        }

        // Back to the default choice and its target (each time the dialog opens).
        void reset() { choose (profile.defaultIndex); }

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

        void applyProfile()
        {
            instrumentCaption.setText (profile.choiceCaption, juce::dontSendNotification);
            range.setTitle ("Suggested target");
            targetCaption.setText (profile.targetCaption, juce::dontSendNotification);
            targetCaption.setTooltip (profile.targetTooltip);
            guidance.setText (profile.guidance, juce::dontSendNotification);
            field.setTitle (profile.fieldTitle);
            field.setTooltip (profile.targetTooltip);
            dropdown.setProfile (&profile);
            choose (profile.defaultIndex);
        }

        void showDescription (const LevelTargets::Choice& c)
        {
            range.setText (profile.describe ? profile.describe (c) : juce::String(), juce::dontSendNotification);
            range.setTooltip (c.rationale != nullptr ? juce::String (c.rationale) : range.getText());
            dropdown.setTooltip (profile.choiceTooltip);
        }

        void setProblem (const juce::String& text)
        {
            error.setText (text, juce::dontSendNotification);
            error.setTooltip (text);
            error.setVisible (text.isNotEmpty());
        }

        int guidanceNow = guidanceHeight;
        LevelTargets::Profile profile;
        InstrumentDropdown dropdown;
        juce::Label instrumentCaption, range, targetCaption, field, error, guidance;
        double targetDb = LevelTargets::generalTargetDb;
    };
}
