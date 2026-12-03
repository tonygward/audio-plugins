#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <functional>
#include <vector>
#include "../Source/SongsmithSetLevels.h"
#include "../Source/SongsmithLevelProfiles.h"

// audio-plugins#435: the checks every plugin's Set Levels setup (its profile and the dialog's setup step) has to pass, run once per
// plugin with that plugin's table. Each plugin's own tests then cover what is its own: the solver, Apply, Cancel and Undo.
struct SongsmithLevelProfileTests final : juce::UnitTest
{
    using Profile = Songsmith::LevelTargets::Profile;

    struct Row { const char* id; const char* name; double value; };

    struct Config
    {
        juce::String plugin;
        std::function<Profile()> make;
        std::vector<Row> rows;            // what the issue asks for, in menu order, before Custom
        bool pictures = true;
        juce::String typedText;           // a usable target that is not any row's own
        double typedValue = 0.0;
        juce::StringArray refused;        // text that must be refused whatever the plugin
        juce::String outOfRange;          // a number that is refused for being out of range
    };

    explicit SongsmithLevelProfileTests (Config c) : juce::UnitTest ("Set Levels setup (audio-plugins#435)", c.plugin), cfg (std::move (c)) {}

    void runTest() override
    {
        namespace LT = Songsmith::LevelTargets;
        const auto profile = cfg.make();

        beginTest ("The table is the one in the issue, in order, with Custom last and the plugin's own default first");
        {
            expectEquals ((int) profile.choices.size(), (int) cfg.rows.size() + 1);
            for (size_t i = 0; i < cfg.rows.size(); ++i)
            {
                const auto& c = profile.choices[i];
                expectEquals (juce::String (c.id), juce::String (cfg.rows[i].id));
                expectEquals (juce::String (c.name), juce::String (cfg.rows[i].name));
                expectWithinAbsoluteError (c.defaultDb, cfg.rows[i].value, 1.0e-9, juce::String ("value of ") + cfg.rows[i].name);
                expect (c.rationale != nullptr && juce::String (c.rationale).isNotEmpty(), juce::String (c.name) + " has a one-sentence reason");
            }
            expectEquals (profile.customIndex, (int) cfg.rows.size(), "Custom is last");
            expectEquals (juce::String (profile.choices.back().id), juce::String (LT::customId));
            expectEquals (profile.defaultIndex, 0, "the plugin's own default comes first");
            juce::StringArray ids, names;
            for (const auto& c : profile.choices)
            {
                expect (! ids.contains (c.id), juce::String ("unique id ") + c.id);
                expect (! names.contains (c.name), juce::String ("unique name ") + c.name);
                ids.add (c.id);
                names.add (c.name);
                expect (juce::String (c.name).isNotEmpty() && juce::String (c.name).length() > 3, "a full name, not a short form");
            }
        }

        beginTest ("Pictures are Songsmith EQ's, the same as the Analog Compressor's for the same use");
        {
            expect (profile.showPictures == cfg.pictures);
            for (const auto& c : profile.choices)
            {
                if (! cfg.pictures)
                {
                    expectEquals (c.icon, LT::noPicture, juce::String (c.name) + " has no picture in a purpose list");
                    continue;
                }
                expect (c.icon >= LT::noPicture && c.icon < Songsmith::UI::numInstrumentIcons, juce::String (c.name) + ": a picture that exists");
                for (const auto& a : LT::choices())
                    if (juce::String (a.id) == c.id)
                        expectEquals (c.icon, a.icon, juce::String (c.name) + ": the same picture as the Analog Compressor");
            }
        }

        beginTest ("The setup block: a use fills its target; typing a different number says Custom; Custom keeps it; a bad value keeps the old one");
        {
            Songsmith::UI::LevelTargetSetup s (profile);
            expectEquals (s.selectedIndex(), 0);
            expectEquals (s.target(), profile.choices[0].defaultDb, "the default");
            expectEquals (s.getField().getText(), profile.format (profile.choices[0].defaultDb));
            for (size_t i = 0; i < profile.choices.size(); ++i)
            {
                s.choose ((int) i);
                const auto& c = profile.choices[i];
                expectEquals (s.selectedIndex(), (int) i);
                expect (s.getRange().getText().isNotEmpty() && s.getRange().getTooltip().isNotEmpty(), juce::String (c.name) + ": says what it suggests, and why");
                expect (! s.getError().isVisible());
                if ((int) i != profile.customIndex)
                {
                    expectEquals (s.target(), c.defaultDb, juce::String ("target for ") + c.name);
                    expectEquals (s.getField().getText(), profile.format (c.defaultDb));
                    expect (s.getRange().getText().containsIgnoreCase (c.name), "and names the use");
                }
            }

            s.choose (1);
            const double named = s.target();
            expect (s.commitText (cfg.typedText), "a usable number is taken");
            expectEquals (s.target(), cfg.typedValue);
            expectEquals (s.selectedIndex(), profile.customIndex, "a number that is not the use's own says Custom");
            expectEquals (s.getField().getText(), profile.format (cfg.typedValue));
            expect (s.getRange().getText().containsIgnoreCase ("custom"));

            s.choose (profile.customIndex);
            expectEquals (s.target(), cfg.typedValue, "choosing Custom keeps the number that was typed");

            s.choose (1);
            expectEquals (s.target(), named, "choosing a named use replaces it (an explicit choice)");

            for (const auto& text : cfg.refused)
            {
                const double before = s.target();
                const int shown = s.selectedIndex();
                expect (! s.commitText (text), "refused: \"" + text + "\"");
                expect (s.getError().isVisible() && s.getError().getText().isNotEmpty(), "with a message: \"" + text + "\"");
                expectEquals (s.target(), before, "the old target stays after \"" + text + "\"");
                expectEquals (s.selectedIndex(), shown, "and so does the choice");
            }
            expect (! s.commitText (cfg.outOfRange), "out of range is refused, never clamped");
            expect (s.getError().getText().isNotEmpty());
            expectEquals (s.target(), named);

            expect (s.commitText (profile.format (profile.choices[1].defaultDb)), "the plugin's own written form is read back");
            expect (! s.getError().isVisible(), "and a good value clears the message");
            expectEquals (s.selectedIndex(), 1, "typing the use's own number does not change the use");
        }

        beginTest ("Starting from a saved number shows the use that suggests it, otherwise Custom, and never changes the number");
        {
            Songsmith::UI::LevelTargetSetup s (profile);
            for (size_t i = 0; i < profile.choices.size(); ++i)
            {
                if ((int) i == profile.customIndex)
                    continue;
                s.startFrom (profile.choices[i].defaultDb);
                expectEquals (s.target(), profile.choices[i].defaultDb);
                // The first use that suggests the number is shown (two can share a number).
                int first = -1;
                for (size_t j = 0; j < profile.choices.size() && first < 0; ++j)
                    if ((int) j != profile.customIndex && std::abs (profile.choices[j].defaultDb - profile.choices[i].defaultDb) < 0.049)
                        first = (int) j;
                expectEquals (s.selectedIndex(), first, juce::String ("starting from ") + profile.choices[i].name + "'s number");
            }
            s.startFrom (cfg.typedValue);
            expectEquals (s.selectedIndex(), profile.customIndex, "an unusual number is Custom");
            expectEquals (s.target(), cfg.typedValue);
        }

        beginTest ("The dialog: Set Levels opens the setup, not the listening, and Start Listening carries the target on");
        {
            using Dialog = Songsmith::UI::SetLevelsDialog;
            Dialog d;
            d.setBounds (0, 0, 980, 540);
            d.setPanelAnchor ({ 400, 480, 104, 28 });
            d.enableTarget ("Target", "Target tooltip.", profile.choices[0].defaultDb, profile.format,
                            [&profile] (const juce::String& t, double& v) { return profile.parse (t, v).isEmpty(); });
            d.setTargetCheck ([&profile] (const juce::String& t) { double v = 0.0; return profile.parse (t, v); });
            d.enableSetup (profile);
            int started = 0;
            double seen = 0.0;
            d.onStart = [&] { ++started; seen = d.getTargetValue(); d.beginListening ("Waiting."); };

            expect (d.getStage() == Dialog::Stage::idle && ! d.isOpen());
            d.beginSetup();
            expect (d.getStage() == Dialog::Stage::setup && d.isOpen(), "the setup opens first");
            expectEquals (started, 0, "and nothing is listening yet");
            expectEquals (d.getActionButton().getButtonText(), juce::String ("Start Listening"));
            expectEquals (d.getCancelButton().getButtonText(), juce::String ("Cancel"));
            expect (d.getSetup().isVisible() && ! d.getTargetField().isVisible() && ! d.getEar().isVisible(), "choices only: no second target box, no ear");
            const auto panel = d.getPanelBounds();
            expect (d.getLocalBounds().contains (panel), "the panel is inside the editor");
            const auto setup = d.getSetup().getBounds();
            expect (setup.getX() >= panel.getX() && setup.getRight() <= panel.getRight() && setup.getY() >= panel.getY(), "the choices fit inside the panel");
            expect (setup.getBottom() <= d.getActionButton().getY(), "Start Listening is under the choices");
            expect (d.getActionButton().getBottom() <= panel.getBottom() && d.getCancelButton().getBottom() <= panel.getBottom(), "the buttons fit");

            d.getSetup().choose (2);
            const double chosen = d.getSetup().target();
            d.getActionButton().onClick();   // Start Listening
            expectEquals (started, 1);
            expectEquals (seen, chosen, "the chosen use's target is the dialog's target when listening begins");
            expect (d.getStage() == Dialog::Stage::listening);
            expect (! d.getSetup().isVisible() && d.getTargetField().isVisible(), "listening shows the target again, and no choices");
            expectEquals (d.getTargetField().getText(), profile.format (chosen));
            d.getCancelButton().onClick();
            d.closeNow();
            expect (! d.isOpen());

            // The number last used is what the setup starts from next time.
            d.beginSetup();
            expectEquals (d.getSetup().target(), chosen, "it starts from the last target");
            expectEquals (d.getSetup().selectedIndex(), 2);
            expect (d.getSetup().commitText (cfg.typedText));
            d.startFromSetup();
            expectEquals (seen, cfg.typedValue, "a typed target is the one used");
            d.closeNow();

        }

        beginTest ("Nothing in the setup is smaller than the suite's smallest text");
        {
            Songsmith::UI::LevelTargetSetup s (profile);
            for (auto* l : { &s.getRange(), &s.getGuidance(), &s.getError(), &s.getField() })
                expectGreaterOrEqual (l->getFont().getHeight(), Songsmith::UI::Type::smallestControl - 1.0f, "label text size");
            expect (! s.getGuidance().getText().isEmpty());
        }
    }

    Config cfg;
};
