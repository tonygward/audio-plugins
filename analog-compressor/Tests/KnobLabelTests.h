#pragma once

// audio-plugins#446: the Attack and Release knobs say which end is which. Both are numbered 1 to 7 and both get faster clockwise, so the
// left stop reads "1 (Slow)" and the right stop "7 (Fast)", with the numbers between left as they were. Included after LevelTargetTests.h.
#include "CalibrationEditorTests.h"

struct KnobLabelTests final : juce::UnitTest
{
    KnobLabelTests() : juce::UnitTest ("Attack and Release scale labels (audio-plugins#446)", "FET") {}

    void runTest() override
    {
        beginTest ("The nominal endpoints are the published ones: Attack 1 is 800 microseconds and 7 is 20; Release 1 is 1.1 seconds and 7 is 50 ms");
        {
            expectWithinAbsoluteError (FET::Engine::attackSeconds (1.0f), 800.0e-6, 1.0e-9);
            expectWithinAbsoluteError (FET::Engine::attackSeconds (7.0f), 20.0e-6, 1.0e-9);
            expectWithinAbsoluteError (FET::Engine::releaseSeconds (1.0f), 1.1, 1.0e-9);
            expectWithinAbsoluteError (FET::Engine::releaseSeconds (7.0f), 0.05, 1.0e-9);
            double lastAttack = 1.0, lastRelease = 10.0;
            for (float knob = 1.0f; knob <= 7.001f; knob += 0.5f)
            {
                expectLessThan (FET::Engine::attackSeconds (knob), lastAttack, "faster clockwise at " + juce::String (knob, 1));
                expectLessThan (FET::Engine::releaseSeconds (knob), lastRelease, "faster clockwise at " + juce::String (knob, 1));
                lastAttack = FET::Engine::attackSeconds (knob);
                lastRelease = FET::Engine::releaseSeconds (knob);
            }
        }

        beginTest ("In every model, and with Slow Attack, 1 is still the slowest and 7 the fastest: the labels hold for each model and mode");
        for (int model = 0; model < Songsmith::AnalogModels::numModels; ++model)
            for (bool slow : { false, true })
            {
                const auto& v = Songsmith::AnalogModels::voicingFor (model);
                if (slow && ! v.hasSlowAttack)
                    continue;
                const double slowFactor = slow ? (double) Songsmith::AnalogModels::slowAttackFactor : 1.0;
                const auto attackAt = [&] (float knob) { return FET::Engine::attackSeconds (knob) * (double) v.attackScale * slowFactor; };
                const auto releaseAt = [&] (float knob) { return FET::Engine::releaseSeconds (knob) * (double) v.releaseScale; };
                const auto context = "model " + juce::String (model) + (slow ? " with Slow Attack" : "");
                for (int knob = 1; knob < 7; ++knob)
                {
                    expectGreaterThan (attackAt ((float) knob), attackAt ((float) knob + 1.0f), context + ": Attack " + juce::String (knob) + " is slower than " + juce::String (knob + 1));
                    expectGreaterThan (releaseAt ((float) knob), releaseAt ((float) knob + 1.0f), context + ": Release " + juce::String (knob) + " is slower than " + juce::String (knob + 1));
                }
            }

        beginTest ("Both knobs are labelled 1 (Slow) and 7 (Fast), keep 2 to 6, and nothing overlaps or leaves the knob's area");
        {
            for (int width : { FET::minEditorWidth, FET::maxEditorWidth })
            {
                SongsmithAnalogCompressorProcessor p;
                p.prepareToPlay (48000.0, 512);
                p.editorWidth = width;
                std::unique_ptr<SongsmithAnalogCompressorEditor> e (dynamic_cast<SongsmithAnalogCompressorEditor*> (p.createEditor()));
                for (auto* id : { FET::ID::attack, FET::ID::release })
                {
                    auto& knob = e->getKnob (id);
                    const auto context = juce::String (id) + " at width " + juce::String (width);
                    const auto& marks = knob.getMarks();
                    expectEquals ((int) marks.size(), 7, context + ": seven marks");
                    if (marks.size() != 7)
                        continue;
                    expectEquals (marks.front().second, juce::String ("1 (Slow)"), context + ": the left stop");
                    expectEquals (marks.back().second, juce::String ("7 (Fast)"), context + ": the right stop");
                    for (int i = 1; i < 6; ++i)
                        expectEquals (marks[(size_t) i].second, juce::String (i + 1), context + ": the number " + juce::String (i + 1) + " is kept");
                    expectEquals (marks.front().first, 1.0f);
                    expectEquals (marks.back().first, 7.0f);

                    const auto area = knob.getLocalBounds().toFloat();
                    std::vector<juce::Rectangle<float>> boxes;
                    for (size_t i = 0; i < marks.size(); ++i)
                    {
                        boxes.push_back (knob.getMarkBounds (i));
                        expect (area.contains (boxes.back()), context + ": \"" + marks[i].second + "\" stays inside the knob's area (" + boxes.back().toString() + " in " + area.toString() + ")");
                    }
                    for (size_t i = 0; i < boxes.size(); ++i)
                        for (size_t j = i + 1; j < boxes.size(); ++j)
                            expect (! boxes[i].intersects (boxes[j]), context + ": \"" + marks[i].second + "\" and \"" + marks[j].second + "\" do not overlap");
                    const auto value = knob.valueField.getBounds().toFloat();
                    for (size_t i = 0; i < boxes.size(); ++i)
                        expect (! boxes[i].intersects (value), context + ": \"" + marks[i].second + "\" clears the value");
                    // The knob is round: a label clears it when its nearest point is farther from the centre than the radius.
                    const auto centre = knob.slider.getBounds().toFloat().getCentre();
                    const float radius = knob.slider.getWidth() * 0.5f;
                    for (auto& box : { boxes.front(), boxes.back() })
                    {
                        const float dx = juce::jmax (box.getX() - centre.x, 0.0f, centre.x - box.getRight());
                        const float dy = juce::jmax (box.getY() - centre.y, 0.0f, centre.y - box.getBottom());
                        expectGreaterThan (std::sqrt (dx * dx + dy * dy), radius, context + ": the end labels clear the knob itself");
                    }
                }

                // Input and Output keep their own scales.
                for (auto* id : { FET::ID::input, FET::ID::output })
                    for (const auto& m : e->getKnob (id).getMarks())
                        expect (! m.second.contains ("Slow") && ! m.second.contains ("Fast"), juce::String (id) + " is not given speed labels");
            }
        }

        beginTest ("The labels are the same in every model (they are nominal), and the tooltips say what the ends are");
        {
            SongsmithAnalogCompressorProcessor p;
            p.prepareToPlay (48000.0, 512);
            std::unique_ptr<SongsmithAnalogCompressorEditor> e (dynamic_cast<SongsmithAnalogCompressorEditor*> (p.createEditor()));
            for (int model = 0; model < Songsmith::AnalogModels::numModels; ++model)
            {
                auto* parameter = p.apvts.getParameter (FET::ID::model);
                parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) model));
                expectEquals (e->getKnob (FET::ID::attack).getMarks().front().second, juce::String ("1 (Slow)"), "model " + juce::String (model));
                expectEquals (e->getKnob (FET::ID::release).getMarks().back().second, juce::String ("7 (Fast)"), "model " + juce::String (model));
            }
            const auto attackTip = e->getKnob (FET::ID::attack).slider.getTooltip();
            const auto releaseTip = e->getKnob (FET::ID::release).slider.getTooltip();
            expect (attackTip.contains ("1 is the slowest") && attackTip.contains ("800 microseconds") && attackTip.contains ("20 microseconds"), attackTip);
            expect (releaseTip.contains ("1 is the slowest") && releaseTip.contains ("1.1 seconds") && releaseTip.contains ("50 ms"), releaseTip);
            expect (attackTip.contains ("model") && releaseTip.contains ("model"), "and they say the model changes the real time a little");
        }

        beginTest ("The change is only visual: Attack and Release keep their parameter values, ranges and defaults");
        {
            SongsmithAnalogCompressorProcessor p;
            for (auto* id : { FET::ID::attack, FET::ID::release })
            {
                const auto range = p.apvts.getParameter (id)->getNormalisableRange();
                expectEquals (range.start, 1.0f, juce::String (id) + " still starts at 1");
                expectEquals (range.end, 7.0f, juce::String (id) + " still ends at 7");
            }
            expectEquals (p.apvts.getRawParameterValue (FET::ID::attack)->load(), 4.0f, "defaults unchanged");
            expectEquals (p.apvts.getRawParameterValue (FET::ID::release)->load(), 4.0f, "defaults unchanged");
        }
    }
};
