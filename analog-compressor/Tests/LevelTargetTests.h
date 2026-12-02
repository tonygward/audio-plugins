#pragma once

// audio-plugins#432: instrument-specific Set Levels targets with an editable gain reduction. Included after CalibrationEditorTests.h.
#include "CalibrationEditorTests.h"
#include "../../shared/Source/SongsmithLevelTargets.h"

namespace LT = Songsmith::LevelTargets;

struct LevelTargetTests final : juce::UnitTest
{
    LevelTargetTests() : juce::UnitTest ("Set Levels targets", "FET") {}

    using Stage = SongsmithAnalogCompressorEditor::LevelsStage;
    static constexpr double fs = 48000.0;

    void runTest() override
    {
        using namespace CalibrationTestSupport;

        beginTest ("The choices are the ones in the ticket, with Songsmith EQ's pictures, and General at 3 dB comes first");
        {
            struct Expected { const char* id; double low, high, def; };
            const Expected want[] = { { "general", 2, 6, 3 }, { "vocals", 3, 5, 4 }, { "vocals-before-optical", 2, 3, 3 },
                                      { "acoustic-guitar", 1, 3, 2 }, { "electric-guitar", 2, 5, 3 }, { "bass", 4, 7, 5 },
                                      { "kick-snare", 3, 6, 4 }, { "drum-room", 7, 12, 9 }, { "keys", 1, 4, 2 } };
            const auto& list = LT::choices();
            expectEquals ((int) list.size(), (int) std::size (want));
            expectEquals (LT::defaultIndex(), 0);
            expectEquals (juce::String (list[0].id), juce::String ("general"));
            expectEquals (list[0].defaultDb, 3.0);
            for (size_t i = 0; i < list.size(); ++i)
            {
                expectEquals (juce::String (list[i].id), juce::String (want[i].id));
                expectEquals (list[i].lowDb, want[i].low, want[i].id);
                expectEquals (list[i].highDb, want[i].high, want[i].id);
                expectEquals (list[i].defaultDb, want[i].def, want[i].id);
                expect (list[i].defaultDb >= list[i].lowDb && list[i].defaultDb <= list[i].highDb, "the default sits inside its range");
                expect (list[i].icon >= 0 && list[i].icon < Songsmith::UI::numInstrumentIcons, "a Songsmith EQ picture");
                expect (LT::indexOfId (list[i].id) == (int) i);
                for (size_t j = i + 1; j < list.size(); ++j)
                    expect (juce::String (list[i].name) != juce::String (list[j].name), "names are distinct");
            }
            expectEquals (LT::rangeText (list[0]), juce::String ("2 to 6 dB"));
            expectEquals (LT::format (4.5), juce::String ("4.5 dB"));
            expectEquals (LT::format (3.0), juce::String ("3 dB"));
        }

        beginTest ("Typed targets: decimals and units are accepted; empty, words, infinity, signs and out-of-range are refused, never clamped");
        {
            double v = 99.0;
            for (const auto& [text, want] : std::initializer_list<std::pair<const char*, double>> {
                     { "3", 3.0 }, { "4.5", 4.5 }, { " 7 dB ", 7.0 }, { "7db", 7.0 }, { "0.5", 0.5 }, { "20", 20.0 }, { "3.14", 3.1 }, { "+4", 4.0 } })
            {
                v = 99.0;
                expect (LT::parse (text, v).isEmpty(), text);
                expectEquals (v, want, text);
            }
            for (const char* text : { "", "  ", "dB", "abc", "nan", "inf", "-inf", "1e1", "-3", "0", "0.4", "20.1", "25", "3-5", "3..5", "3,5", "--4" })
            {
                v = 99.0;
                expect (LT::parse (text, v).isNotEmpty(), juce::String ("refused: ") + text);
                expectEquals (v, 99.0, "an unusable value leaves the target alone");
            }
            expect (LT::parse ("40", v).contains ("0.5") && LT::parse ("40", v).contains ("20"), "the message says what is allowed");
        }

        beginTest ("The setup block: a choice fills the range and the target, typing never changes the choice, a bad value keeps the old one");
        {
            Songsmith::UI::LevelTargetSetup s;
            expectEquals (s.selectedIndex(), 0);
            expectEquals (s.target(), 3.0);
            expectEquals (s.getField().getText(), juce::String ("3 dB"));
            for (size_t i = 0; i < LT::choices().size(); ++i)
            {
                s.choose ((int) i);
                const auto& c = LT::choices()[i];
                expectEquals (s.selectedIndex(), (int) i);
                expectEquals (s.target(), c.defaultDb);
                expectEquals (s.getField().getText(), LT::format (c.defaultDb));
                expect (s.getRange().getText().contains (LT::rangeText (c)), "the recommended range is shown beside the target");
                expect (! s.getError().isVisible());
            }

            s.choose (5);   // Bass Guitar, 5 dB
            expect (s.commitText ("6.5"), "a decimal override is taken");
            expectEquals (s.target(), 6.5);
            expectEquals (s.selectedIndex(), 5, "typing a target does not change the instrument");
            expectEquals (s.getField().getText(), juce::String ("6.5 dB"));
            expect (! s.commitText ("lots"), "words are refused");
            expect (s.getError().isVisible() && s.getError().getText().isNotEmpty(), "and say why");
            expectEquals (s.target(), 6.5, "the old target stays");
            expectEquals (s.getField().getText(), juce::String ("6.5 dB"));
            expect (! s.commitText ("100"), "out of range is refused, not clamped");
            expectEquals (s.target(), 6.5);
            expect (s.commitText ("4"), "then a good value clears the message");
            expect (! s.getError().isVisible());
            s.choose (1);
            expectEquals (s.target(), 4.0, "choosing again fills that choice's recommendation");
            s.reset();
            expect (s.selectedIndex() == 0 && s.target() == 3.0, "reset is General at 3 dB");
        }

        beginTest ("Set Levels opens the setup first: it does not listen, the order is dropdown, range, target, guidance, Start Listening");
        {
            SongsmithAnalogCompressorProcessor p;
            p.prepareToPlay (fs, 512);
            SongsmithAnalogCompressorEditor e (p);
            expect (e.getLevelsStage() == Stage::idle);
            e.getSetLevelsButton().onClick();
            expect (e.getLevelsStage() == Stage::setup, "the button opens the dialog");
            expect (! p.calibrationCapture.isActive(), "and does not begin the analysis");
            expect (e.getSetLevelsPanel().isVisible());
            auto& s = e.getLevelTargetSetup();
            expect (s.isVisible() && s.selectedIndex() == 0 && s.target() == 3.0, "General and 3 dB by default");
            expectEquals (e.getSetLevelsActionButton().getButtonText(), juce::String ("Start Listening"));
            expect (e.getSetLevelsActionButton().isVisible() && e.getSetLevelsCancelButton().isVisible());

            const auto top = [] (juce::Component& c) { return c.getBounds().getY(); };
            expect (top (s.getDropdown()) < top (s.getRange()), "dropdown, then the recommended range");
            expect (top (s.getRange()) < top (s.getField()), "then the target");
            expect (top (s.getField()) < top (s.getGuidance()), "then the guidance");
            expect (s.getBottom() <= e.getSetLevelsActionButton().getY(), "and Start Listening last");
            expect (e.getSetLevelsPanel().getLocalBounds().contains (s.getBounds()), "the choices fit inside the panel");
            expect (juce::Rectangle<int> (0, 0, FET::designWidth, FET::contentHeight).contains (e.getSetLevelsPanel().getBounds()), "and the panel inside the editor");
            expect (s.getGuidance().getText().containsIgnoreCase ("loudest"), "it tells the musician to play the loudest section");
            expect (s.getGuidance().getText().containsIgnoreCase ("not the output level"), "and what the target means");

            e.getSetLevelsCancelButton().onClick();
            expect (e.getLevelsStage() == Stage::idle && ! e.getSetLevelsPanel().isVisible(), "Cancel closes it");
            expect (! p.calibrationCapture.isActive());

            e.getSetLevelsButton().onClick();
            e.getSetLevelsPanel().keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            expect (e.getLevelsStage() == Stage::idle && ! e.getSetLevelsPanel().isVisible(), "Escape closes it");
        }

        beginTest ("Choosing an instrument changes no ratio, attack, release or Ignore peaks setting; only Start Listening listens");
        {
            SongsmithAnalogCompressorProcessor p;
            p.prepareToPlay (fs, 512);
            SongsmithAnalogCompressorEditor e (p);
            const auto before = p.getCalibrationSettings();
            const float in0 = getParam (p, ID::input), out0 = getParam (p, ID::output);
            e.getSetLevelsButton().onClick();
            auto& s = e.getLevelTargetSetup();
            for (size_t i = 0; i < LT::choices().size(); ++i)
                s.choose ((int) i);
            const auto after = p.getCalibrationSettings();
            expect (before.ratioIndex == after.ratioIndex && before.allButtons == after.allButtons
                        && before.attackKnob == after.attackKnob && before.releaseKnob == after.releaseKnob
                        && before.ignoreBelowHz == after.ignoreBelowHz, "nothing but the dialog changed");
            expectEquals (getParam (p, ID::input), in0);
            expectEquals (getParam (p, ID::output), out0);
            expect (! p.calibrationCapture.isActive(), "still not listening");
            e.getSetLevelsActionButton().onClick();
            expect (e.getLevelsStage() == Stage::listening && p.calibrationCapture.isActive(), "Start Listening starts it");
            e.getSetLevelsCancelButton().onClick();
        }

        beginTest ("The chosen target is what the analysis aims for: Bass, a custom value and the default give different Inputs");
        {
            const auto run = [&] (int choice, const char* typed)
            {
                SongsmithAnalogCompressorProcessor p;
                p.prepareToPlay (fs, 512);
                SongsmithAnalogCompressorEditor e (p);
                e.getSetLevelsButton().onClick();
                if (choice >= 0)
                    e.getLevelTargetSetup().choose (choice);
                if (typed != nullptr)
                    e.getLevelTargetSetup().commitText (typed);
                e.getSetLevelsActionButton().onClick();   // Start Listening
                play (p, sustained (fs, 6.0, 0.1f));
                e.getSetLevelsActionButton().onClick();   // Finish Listening
                expect (e.getLevelsStage() == Stage::proposal);
                return e.getLevelsResult();
            };
            const auto general = run (-1, nullptr);
            const auto bass = run (5, nullptr);
            const auto custom = run (5, "8");
            const auto drumRoom = run (7, nullptr);
            expectWithinAbsoluteError (general.reductionDb, 3.0f, 0.8f, "General aims for 3 dB");
            expectWithinAbsoluteError (bass.reductionDb, 5.0f, 0.8f, "Bass Guitar aims for 5 dB");
            expectWithinAbsoluteError (custom.reductionDb, 8.0f, 1.0f, "a typed 8 dB is honoured, with Bass Guitar still chosen");
            expectWithinAbsoluteError (drumRoom.reductionDb, 9.0f, 1.0f, "Drum Room aims for 9 dB");
            expect (general.inputDb < bass.inputDb && bass.inputDb < custom.inputDb && custom.inputDb < drumRoom.inputDb + 0.001f,
                    "a bigger target needs more Input");

            // And straight at the analysis, with no editor.
            const auto in = sustained (fs, 6.0, 0.1f);
            const float* ch[2] = { in.data(), in.data() };
            FET::Calibration::Settings settings;
            settings.targetDb = 6.0f;
            const auto six = FET::Calibration::analyse (ch, 2, (int) in.size(), fs, settings);
            settings.targetDb = 3.0f;
            const auto three = FET::Calibration::analyse (ch, 2, (int) in.size(), fs, settings);
            expect (six.reductionDb > three.reductionDb + 2.0f, "Settings::targetDb drives the result");
        }
    }
};
