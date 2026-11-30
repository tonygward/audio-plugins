#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SongsmithColours.h"
#include "SongsmithDropdown.h"
#include "SongsmithType.h"

// audio-plugins#401: the configuration row every Songsmith plugin that changes the sound has, directly under the title bar
// and outside the textured panels: Dither, then Oversampling, right-aligned under Bypass (as the Bus Compressor, Optical
// Leveller and Maximiser already did). One wording, one tooltip, one layout, so the plugins cannot drift apart.
namespace Songsmith::ConfigRow
{
    // The parameter's choices: 0 = Off, 1 = 16-bit, 2 = 24-bit (Songsmith::Dither::Depth). Off by default, so a session saved
    // before a plugin had Dither sounds exactly as it did.
    inline juce::StringArray ditherNames() { return { "Off", "16-bit", "24-bit" }; }
    inline juce::StringArray oversamplingNames() { return { "Off", "2x", "4x" }; }
    constexpr int defaultDither = 0, defaultOversampling = 0;

    inline const char* ditherTooltip()
    {
        return "Dither: adds a very quiet noise before the output is rounded to 16 or 24 bits, so quiet fades stay smooth. "
               "Use it only when this plugin is the last thing before your final export at that bit depth; leave it off otherwise. Off by default.";
    }

    // "Oversampling: runs the <what> at two or four times the sample rate inside the plugin, so <why>. ..." with the suite's
    // ending: what Off means, the cost and the delay, and that there is nothing to do.
    inline juce::String oversamplingTooltip (const juce::String& what, const juce::String& why)
    {
        return "Oversampling: runs the " + what + " at two or four times the sample rate inside the plugin, so " + why + ". "
               "Off is how earlier versions sounded. It uses more processing power and adds a little delay, which the plugin tells "
               "your recording program about. Nothing to do unless you want it.";
    }

    // The Dither label and dropdown, attached to the parameter, inside 'parent' (for a plugin that already has its own Oversampling).
    inline void setUpDither (juce::Component& parent, juce::AudioProcessorValueTreeState& state, const char* ditherId, juce::Label& label,
                             juce::ComboBox& box, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& attachment)
    {
        label.setText ("Dither", juce::dontSendNotification);
        label.setFont (juce::Font (UI::font (UI::Type::heading, UI::Weight::Medium)));
        label.setColour (juce::Label::textColourId, UI::Colours::textDim);
        label.setJustificationType (juce::Justification::centredRight);
        label.setInterceptsMouseClicks (false, false);
        parent.addAndMakeVisible (label);

        box.addItemList (ditherNames(), 1);
        box.setTitle ("Dither");
        box.setTooltip (ditherTooltip());
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, ditherId, box);
        parent.addAndMakeVisible (box);
    }

    // Sets up the Dither label and dropdown and the Oversampling dropdown, attached to their parameters, inside 'parent'.
    struct Controls
    {
        juce::Label ditherLabel;
        juce::ComboBox ditherBox, oversamplingBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ditherAttachment, oversamplingAttachment;

        void setUp (juce::Component& parent, juce::AudioProcessorValueTreeState& state, const char* ditherId, const char* oversamplingId,
                    const juce::String& oversamplingHelp)
        {
            setUpDither (parent, state, ditherId, ditherLabel, ditherBox, ditherAttachment);

            for (int i = 0; i < oversamplingNames().size(); ++i)
                oversamplingBox.addItem (UI::Dropdown::oversamplingText (i), i + 1);
            oversamplingBox.setTitle ("Oversampling");
            oversamplingBox.setTooltip (oversamplingHelp);
            oversamplingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, oversamplingId, oversamplingBox);
            parent.addAndMakeVisible (oversamplingBox);
        }

        // Oversampling's right edge at 'right' (under Bypass's right edge), Dither 8 px to its left, the label 4 px left of that.
        // Returns the left edge of the label, so a plugin can check nothing else on the row reaches it.
        int place (int right, int y, int height)
        {
            return placeDitherAndOversampling (ditherLabel, ditherBox, oversamplingBox, right, y, height);
        }

        static int placeDitherAndOversampling (juce::Label& label, juce::ComboBox& dither, juce::ComboBox& oversampling, int right, int y, int height)
        {
            const int osWidth = UI::Dropdown::place (oversampling, 0, y, height);
            oversampling.setTopLeftPosition (right - osWidth, y);
            const int ditherWidth = UI::Dropdown::place (dither, 0, y, height);
            const int ditherX = oversampling.getX() - gap - ditherWidth;
            dither.setTopLeftPosition (ditherX, y);
            label.setBounds (ditherX - labelGap - labelWidth, y, labelWidth, height);
            return label.getX();
        }

        static constexpr int gap = 8, labelGap = 4, labelWidth = 56;
    };
}
