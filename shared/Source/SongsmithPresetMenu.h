#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <vector>

// audio-plugins#402: one preset menu for every Songsmith plugin, laid out as Songsmith EQ's (eq/Source/PresetBar.cpp), which is the
// reference:
//
//   Save                       (replaces the user preset in use; only when one is in use)
//   Save As...
//   Delete                     (the user preset in use, after asking; only when one is in use)
//   Reveal preset folder
//   --- Starting Points ---
//   Drums  >   Guitars  >   Vocals  >  ...   (one submenu per use; only groups with entries)
//   --- User Presets ---
//   your presets, or "(none yet: use Save As)"
//
// The menu is only a view. A starting point's item number is always its factory index plus one, so regrouping never changes what a
// saved session, a host program number or automation recalls.
namespace Songsmith::UI::PresetMenu
{
    inline constexpr int saveId = 1000, saveAsId = 1001, deleteId = 1002, revealId = 1003, noUserPresetsId = 1004, firstUserId = 2000;

    struct Group
    {
        juce::String name;           // "Vocals", "Drums", ... as in Songsmith EQ
        std::vector<int> indices;    // factory indices, in menu order
    };

    struct Contents
    {
        std::vector<Group> groups;
        std::function<juce::String (int)> factoryName;
        juce::Array<juce::File> userFiles;
        juce::String currentName;    // what is loaded now ("" if nothing)
        bool currentIsUser = false;  // the current name is one of the user presets
    };

    inline int factoryIndexFor (int id, int numFactory) noexcept   { return id >= 1 && id <= numFactory ? id - 1 : -1; }
    inline int userIndexFor (int id, int numUser) noexcept         { return id >= firstUserId && id - firstUserId < numUser ? id - firstUserId : -1; }

    // True when the name is one of the user preset files (by file name, ignoring case), so Save and Delete apply to it.
    inline bool isUserPreset (const juce::Array<juce::File>& files, const juce::String& name)
    {
        for (const auto& f : files)
            if (f.getFileNameWithoutExtension().equalsIgnoreCase (name))
                return name.isNotEmpty();
        return false;
    }

    inline void fill (juce::ComboBox& box, const Contents& c)
    {
        box.clear (juce::dontSendNotification);
        auto& root = *box.getRootMenu();
        root.addItem (saveId, "Save", c.currentIsUser);
        root.addItem (saveAsId, "Save As...");
        root.addItem (deleteId, "Delete", c.currentIsUser);
        root.addItem (revealId, "Reveal preset folder");

        root.addSectionHeader ("Starting Points");
        for (const auto& g : c.groups)
        {
            if (g.indices.empty())
                continue;
            juce::PopupMenu sub;
            bool hasCurrent = false;
            for (int i : g.indices)
            {
                const auto name = c.factoryName (i);
                const bool ticked = ! c.currentIsUser && name == c.currentName;
                hasCurrent = hasCurrent || ticked;
                sub.addItem (i + 1, name, true, ticked);
            }
            root.addSubMenu (g.name, sub, true, nullptr, hasCurrent);
        }

        root.addSectionHeader ("User Presets");
        if (c.userFiles.isEmpty())
            root.addItem (noUserPresetsId, "(none yet: use Save As)", false);
        for (int i = 0; i < c.userFiles.size(); ++i)
        {
            const auto name = c.userFiles[i].getFileNameWithoutExtension();
            root.addItem (firstUserId + i, name, true, c.currentIsUser && name.equalsIgnoreCase (c.currentName));
        }

        // The name is shown without selecting a menu item, so choosing the same preset again loads it again (a ComboBox only reports a change).
        box.setSelectedId (0, juce::dontSendNotification);
        box.setTextWhenNothingSelected (c.currentName.isNotEmpty() ? c.currentName : juce::String ("Preset"));
    }

    // Every starting point appears in exactly one group (for tests and for the plugins' own checks).
    inline bool coversEveryFactoryPresetOnce (const std::vector<Group>& groups, int numFactory)
    {
        std::vector<int> seen ((size_t) numFactory, 0);
        for (const auto& g : groups)
            for (int i : g.indices)
            {
                if (i < 0 || i >= numFactory)
                    return false;
                ++seen[(size_t) i];
            }
        for (int n : seen)
            if (n != 1)
                return false;
        return true;
    }

    // Asks before deleting a user preset; never deletes a starting point. 'done' runs on the message thread after a delete.
    inline void confirmDelete (juce::Component* parent, const juce::File& file, std::function<void()> done)
    {
        if (! file.existsAsFile())
            return;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete preset",
                                            "Delete \"" + file.getFileNameWithoutExtension() + "\"? This cannot be undone.",
                                            "Delete", "Cancel", parent,
                                            juce::ModalCallbackFunction::create ([file, done] (int result)
                                            {
                                                if (result != 0 && file.deleteFile() && done)
                                                    done();
                                            }));
    }

    inline void reveal (const juce::File& folder)
    {
        folder.createDirectory();
        folder.revealToUser();
    }

    // The menu's behaviour, shared by every plugin. 'Store' is the plugin's preset class (getUserFolder, getUserPresetFiles, loadFile,
    // saveAs, userPresetExists, currentName, currentHint); the hooks reach the rest of the plugin.
    struct Hooks
    {
        std::function<int()> numFactory;
        std::function<juce::String (int)> factoryName;
        std::function<void (int)> loadFactory;                               // sets the store's currentName and currentHint
        std::function<std::vector<Group>()> groups;
        std::function<bool (const juce::String&)> isFactoryName;
        std::function<void (const juce::String&, std::function<void()>)> undoStep;   // runs a change as one Undo step
        std::function<void()> afterChange;                                   // the editor refreshes its controls
        juce::String tooltip { "Preset: choose a starting point or one of your own, or save the current settings. Loading a preset keeps the window size." };
    };

    // The preset box. Up and Down step through the starting points in menu order (as the Passive EQ's grouped menu always did),
    // rather than onto Save or Delete, which a plain ComboBox would do because nothing in the menu stays selected.
    class PresetBox : public juce::ComboBox
    {
    public:
        std::function<void (int)> onStep;   // +1 for Down, -1 for Up; set by the Controller

        bool keyPressed (const juce::KeyPress& key) override
        {
            if (onStep != nullptr && (key == juce::KeyPress::downKey || key == juce::KeyPress::upKey))
            {
                onStep (key == juce::KeyPress::downKey ? 1 : -1);
                return true;
            }
            return juce::ComboBox::keyPressed (key);
        }
    };

    template <typename Store>
    class Controller
    {
    public:
        Controller (juce::ComboBox& presetBox, Store& presetStore, juce::Component& ownerComponent, Hooks h)
            : box (presetBox), store (presetStore), owner (ownerComponent), hooks (std::move (h))
        {
            box.setTitle ("Preset");
            box.getProperties().set ("songsmithShowsCurrentPreset", true);   // LookAndFeelBase draws the name in use at full strength
            box.onChange = [this] { chosen(); };
            if (auto* stepping = dynamic_cast<PresetBox*> (&box))
                stepping->onStep = [this] (int delta) { step (delta); };
            rebuild();
        }

        ~Controller()
        {
            box.onChange = nullptr;
            if (auto* stepping = dynamic_cast<PresetBox*> (&box))
                stepping->onStep = nullptr;
        }

        // The starting points' factory indices in the order the menu shows them.
        std::vector<int> menuOrder() const
        {
            std::vector<int> order;
            for (const auto& g : hooks.groups())
                order.insert (order.end(), g.indices.begin(), g.indices.end());
            return order;
        }

        // Up or Down: the next starting point in menu order (from a user preset or nothing, the first or last), as one Undo step.
        void step (int delta)
        {
            const auto order = menuOrder();
            if (order.empty())
                return;
            int at = -1;
            for (int i = 0; i < (int) order.size(); ++i)
                if (hooks.factoryName (order[(size_t) i]) == store.currentName)
                    at = i;
            const int next = at < 0 ? (delta > 0 ? 0 : (int) order.size() - 1) : juce::jlimit (0, (int) order.size() - 1, at + delta);
            if (next == at)
                return;
            hooks.undoStep ("preset load", [&] { hooks.loadFactory (order[(size_t) next]); });
            rebuild();
            if (hooks.afterChange)
                hooks.afterChange();
        }

        void rebuild()
        {
            userFiles = store.getUserPresetFiles();
            Contents c;
            c.groups = hooks.groups();
            c.factoryName = hooks.factoryName;
            c.userFiles = userFiles;
            c.currentName = store.currentName;
            c.currentIsUser = isUserPreset (userFiles, store.currentName) && ! hooks.isFactoryName (store.currentName);
            fill (box, c);
            juce::String tip (hooks.tooltip);
            if (store.currentHint.isNotEmpty())
                tip << " " << store.currentHint;   // the loaded starting point's listening cue, on hover
            box.setTooltip (tip);
        }

        void chosen()
        {
            const int id = box.getSelectedId();
            if (id == 0)
                return;
            const int numFactory = hooks.numFactory();

            if (id == saveId)
            {
                juce::String error;
                if (! store.saveAs (store.currentName, error))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset", error);
            }
            else if (id == saveAsId)
            {
                saveAs();
            }
            else if (id == deleteId)
            {
                const auto file = store.getUserFolder().getChildFile (juce::File::createLegalFileName (store.currentName) + juce::String (Store::fileExtension));
                confirmDelete (&owner, file, [safe = juce::Component::SafePointer<juce::Component> (&owner), this]
                {
                    if (safe == nullptr)
                        return;
                    store.currentName = {};
                    store.currentHint = {};
                    rebuild();
                });
            }
            else if (id == revealId)
            {
                reveal (store.getUserFolder());
            }
            else if (const int u = userIndexFor (id, userFiles.size()); u >= 0)
            {
                juce::String error;
                bool loaded = false;
                hooks.undoStep ("preset load", [&] { loaded = store.loadFile (userFiles[u], error); });
                if (! loaded)
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset", error);
            }
            else if (const int f = factoryIndexFor (id, numFactory); f >= 0)
            {
                hooks.undoStep ("preset load", [&] { hooks.loadFactory (f); });
            }

            rebuild();
            if (hooks.afterChange)
                hooks.afterChange();
        }

        // Save As: asks for a name, refuses a starting point's name, and asks before replacing one of your presets.
        void saveAs()
        {
            dialog = std::make_unique<juce::AlertWindow> ("Save preset", "Name for the new user preset:", juce::MessageBoxIconType::NoIcon, &owner);
            const auto suggested = hooks.isFactoryName (store.currentName) ? juce::String() : store.currentName;   // starting points are read-only
            dialog->addTextEditor ("name", suggested, {});
            dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
            dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            dialog->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<juce::Component> (&owner)] (int result)
            {
                if (safe == nullptr)
                    return;
                const auto name = dialog != nullptr ? dialog->getTextEditorContents ("name") : juce::String();
                dialog.reset();
                if (result == 1)
                    saveAsNamed (name, true);
                rebuild();
            }), false);
        }

        // Saves under 'name'; with askBeforeReplacing, an existing preset of that name is only replaced after the musician agrees.
        void saveAsNamed (const juce::String& name, bool askBeforeReplacing)
        {
            if (askBeforeReplacing && store.userPresetExists (name))
            {
                juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                                  .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                                  .withTitle ("Replace preset")
                                                  .withMessage ("A preset called \"" + name.trim() + "\" already exists. Replace it with the current settings?")
                                                  .withButton ("Replace", 1)
                                                  .withButton ("Cancel", 0)
                                                  .withAssociatedComponent (&owner),
                                              [this, name, safe = juce::Component::SafePointer<juce::Component> (&owner)] (int choice)
                                              {
                                                  if (safe == nullptr || choice != 1)
                                                      return;
                                                  saveAsNamed (name, false);
                                                  rebuild();
                                              });
                return;
            }
            juce::String error;
            if (! store.saveAs (name, error))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset", error);
        }

        const juce::Array<juce::File>& getUserFiles() const noexcept { return userFiles; }

    private:
        juce::ComboBox& box;
        Store& store;
        juce::Component& owner;
        Hooks hooks;
        juce::Array<juce::File> userFiles;
        std::unique_ptr<juce::AlertWindow> dialog;
    };
}
