#pragma once

// audio-plugins#402: shared checks for the preset menu (shared/Source/SongsmithPresetMenu.h), called from each plugin's tests so every
// plugin's menu has Songsmith EQ's layout: Save, Save As..., Delete, Reveal preset folder; Starting Points in one submenu per use;
// User Presets. Every starting point appears exactly once, under its factory index plus one.

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <map>
#include <set>
#include "../Source/SongsmithPresetMenu.h"

namespace Songsmith::PresetMenuTests
{
    struct Seen
    {
        juce::StringArray topLevel;                 // item texts and section headers, in order ("# " before a header)
        std::vector<juce::String> groups;           // submenu names under Starting Points
        std::map<int, juce::String> factoryItems;   // id -> text, from the submenus
    };

    inline Seen read (juce::ComboBox& box)
    {
        Seen s;
        for (juce::PopupMenu::MenuItemIterator it (*box.getRootMenu(), false); it.next();)
        {
            auto& item = it.getItem();
            if (item.isSectionHeader)
                s.topLevel.add ("# " + item.text);
            else if (item.subMenu != nullptr)
            {
                s.topLevel.add ("> " + item.text);
                s.groups.push_back (item.text);
                for (juce::PopupMenu::MenuItemIterator sub (*item.subMenu, false); sub.next();)
                    s.factoryItems[sub.getItem().itemID] = sub.getItem().text;
            }
            else if (! item.isSeparator)
                s.topLevel.add (item.text);
        }
        return s;
    }

    // The words a group may use (Songsmith EQ's, and the issue's list), in Title Case as the EQ writes them.
    inline bool isKnownGroup (const juce::String& g)
    {
        static const juce::StringArray known { "Drums", "Bass", "Guitars", "Keys", "Vocals", "Mix Bus and Mastering", "Effects", "Utility", "General" };
        return known.contains (g);
    }

    inline void checkLayout (juce::UnitTest& t, juce::ComboBox& box, int numFactory, const std::function<juce::String (int)>& factoryName,
                             const juce::String& context)
    {
        t.beginTest ("audio-plugins#402: " + context + ": the preset menu has Songsmith EQ's layout, and lists every starting point once by use");
        const auto s = read (box);
        t.expect (s.topLevel.size() >= 7, context + ": the menu has its parts");
        if (s.topLevel.size() < 7)
            return;
        t.expectEquals (s.topLevel[0], juce::String ("Save"));
        t.expectEquals (s.topLevel[1], juce::String ("Save As..."));
        t.expectEquals (s.topLevel[2], juce::String ("Delete"));
        t.expectEquals (s.topLevel[3], juce::String ("Reveal preset folder"));
        t.expectEquals (s.topLevel[4], juce::String ("# Starting Points"));
        const int userHeader = s.topLevel.indexOf ("# User Presets");
        t.expect (userHeader > 4, context + ": User Presets after the Starting Points");
        for (int i = 5; i < userHeader; ++i)
            t.expect (s.topLevel[i].startsWith ("> "), context + ": only submenus under Starting Points: " + s.topLevel[i]);

        std::set<juce::String> names;
        for (const auto& g : s.groups)
        {
            t.expect (isKnownGroup (g), context + ": a group named for its use, as in Songsmith EQ: " + g);
            t.expect (names.insert (g).second, context + ": each group once: " + g);
        }
        t.expectEquals ((int) s.factoryItems.size(), numFactory, context + ": every starting point is in the menu");
        for (int i = 0; i < numFactory; ++i)
        {
            const auto it = s.factoryItems.find (i + 1);
            t.expect (it != s.factoryItems.end() && it->second == factoryName (i),
                      context + ": starting point " + juce::String (i) + " (" + factoryName (i) + ") is item " + juce::String (i + 1));
        }
        for (const auto& [id, text] : s.factoryItems)
            t.expect (! text.containsIgnoreCase ("gilder") && ! text.containsIgnoreCase ("1176") && ! text.containsIgnoreCase ("la-2a")
                          && ! text.containsIgnoreCase ("ssl") && ! text.containsIgnoreCase ("pultec"),
                      context + ": no person's or hardware name in a starting point's name: " + text);
    }

    // Save As, the menu listing it under User Presets, loading it back, refusing a starting point's name, Save replacing it, and Delete.
    template <typename Store>
    void checkUserPresets (juce::UnitTest& t, Store& store, juce::ComboBox& box, Songsmith::UI::PresetMenu::Controller<Store>& menu,
                           juce::RangedAudioParameter& param, float valueA, float valueB, const juce::String& factoryNameToRefuse,
                           const juce::String& context)
    {
        t.beginTest ("audio-plugins#402: " + context + ": your presets: Save As, listed under User Presets, load, Save, a starting point's name refused");
        auto set = [&] (float v) { param.setValueNotifyingHost (param.convertTo0to1 (v)); };
        auto get = [&] { return param.convertFrom0to1 (param.getValue()); };

        set (valueA);
        juce::String error;
        t.expect (store.saveAs ("My Test Preset", error), context + ": saved: " + error);
        t.expect (! store.saveAs (factoryNameToRefuse, error), context + ": a starting point's name is refused");
        t.expect (! store.saveAs (factoryNameToRefuse.toUpperCase(), error), context + ": in any capitals");
        menu.rebuild();
        const auto s = read (box);
        const int userHeader = s.topLevel.indexOf ("# User Presets");
        t.expect (userHeader >= 0 && s.topLevel.indexOf ("My Test Preset") > userHeader, context + ": listed under User Presets");

        set (valueB);
        int userId = 0;
        for (juce::PopupMenu::MenuItemIterator it (*box.getRootMenu(), false); it.next();)
            if (it.getItem().text == "My Test Preset")
                userId = it.getItem().itemID;
        t.expect (userId >= Songsmith::UI::PresetMenu::firstUserId, context + ": it has a user item number");
        box.setSelectedId (userId, juce::sendNotificationSync);
        t.expectWithinAbsoluteError (get(), valueA, 1.0e-3f, context + ": choosing it loads it back");
        t.expectEquals (store.currentName, juce::String ("My Test Preset"), context + ": and it is the preset in use");

        // Save (the preset in use) replaces it.
        set (valueB);
        box.setSelectedId (Songsmith::UI::PresetMenu::saveId, juce::sendNotificationSync);
        set (valueA);
        t.expect (store.loadFile (store.getUserFolder().getChildFile ("My Test Preset" + juce::String (Store::fileExtension)), error), context + ": reload");
        t.expectWithinAbsoluteError (get(), valueB, 1.0e-3f, context + ": Save replaced the file with the current settings");

        // A file that is not a preset is refused.
        const auto bad = store.getUserFolder().getChildFile ("Not a preset" + juce::String (Store::fileExtension));
        bad.replaceWithText ("<NotAPreset/>");
        t.expect (! store.loadFile (bad, error) && error.isNotEmpty(), context + ": a damaged file is refused with a message");
        bad.deleteFile();
    }

    // The whole check for one plugin, with its presets in a temporary folder: the menu's layout, then your presets.
    // Up and Down step through the starting points in menu order, never onto Save or Delete, and stop at the ends.
    template <typename Menu, typename Store>
    void checkArrowKeys (juce::UnitTest& t, juce::ComboBox& box, Menu& menu, Store& store, int numFactory,
                         std::function<juce::String (int)> factoryName, const juce::String& context)
    {
        t.expect (dynamic_cast<Songsmith::UI::PresetMenu::PresetBox*> (&box) != nullptr, context + ": the preset box steps with the arrow keys");
        const auto order = menu.menuOrder();
        t.expectEquals ((int) order.size(), numFactory, context + ": every starting point is in the menu order once");
        for (size_t i = 0; i < order.size(); ++i)
        {
            t.expect (box.keyPressed (juce::KeyPress (juce::KeyPress::downKey)), context + ": Down is handled");
            t.expectEquals (store.currentName, factoryName (order[i]), context + ": Down goes to the next starting point");
        }
        box.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
        t.expectEquals (store.currentName, factoryName (order.back()), context + ": Down stops at the last");
        if (order.size() > 1)
        {
            box.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            t.expectEquals (store.currentName, factoryName (order[order.size() - 2]), context + ": Up goes back");
        }
        t.expectEquals (box.getTextWhenNothingSelected(), store.currentName, context + ": the box shows it");
    }

    template <typename Processor, typename Editor, typename Store>
    void checkPlugin (juce::UnitTest& t, const juce::String& context, int numFactory, std::function<juce::String (int)> factoryName,
                      std::function<juce::ComboBox& (Editor&)> presetBox, const char* paramId, float valueA, float valueB,
                      const juce::String& factoryNameToRefuse, const juce::File& restoreRoot = {})   // the test run's own folder, if it has one
    {
        const auto folder = juce::File::createTempFile ("songsmith-preset-menu");
        folder.createDirectory();
        Store::setDefaultFolderRootForTesting (folder);
        {
            Processor p;
            std::unique_ptr<Editor> ed (dynamic_cast<Editor*> (p.createEditor()));
            checkLayout (t, presetBox (*ed), numFactory, factoryName, context);
            checkUserPresets (t, p.presets, presetBox (*ed), ed->getPresetMenu(), *p.apvts.getParameter (paramId), valueA, valueB,
                              factoryNameToRefuse, context);
        }
        {
            Processor p;
            std::unique_ptr<Editor> ed (dynamic_cast<Editor*> (p.createEditor()));
            checkArrowKeys (t, presetBox (*ed), ed->getPresetMenu(), p.presets, numFactory, factoryName, context);
        }
        Store::setDefaultFolderRootForTesting (restoreRoot);
        folder.deleteRecursively();
    }
}
