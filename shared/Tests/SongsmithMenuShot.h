#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_events/juce_events.h>
#include <functional>

// audio-plugins#430: a picture of the pop-up menu as it is really drawn (its own window, with the look and feel it ended up with),
// not a check of the font constants in the source. Used by each plugin's `--menu-screenshot <file>` test mode.
// Needs JUCE_MODAL_LOOPS_PERMITTED (the test targets set it) to run the message loop for a moment.
namespace Songsmith::UI::Testing
{
    // Finds the first component below 'root' (including 'root') that 'wanted' accepts.
    inline juce::Component* findComponent (juce::Component& root, const std::function<bool (juce::Component&)>& wanted)
    {
        if (wanted (root))
            return &root;
        for (auto* child : root.getChildren())
            if (auto* hit = findComponent (*child, wanted))
                return hit;
        return nullptr;
    }

    // Puts 'editor' on screen, runs 'open' (which must start a pop-up menu), saves a picture of the menu window (the largest
    // top-level window other than the editor) the moment it appears and closes it. A menu dismisses itself when the program is
    // not the foreground one, as a test run is not, so the picture is taken straight away. Returns false when no menu appeared.
    inline bool shootOpenMenu (juce::Component& editor, const std::function<void()>& open, const juce::File& file, float scale)
    {
        auto* mm = juce::MessageManager::getInstance();
        editor.addToDesktop (juce::ComponentPeer::windowHasTitleBar);
        editor.setVisible (true);
        mm->runDispatchLoopUntil (150);

        open();

        bool saved = false;
        for (int attempt = 0; attempt < 60 && ! saved; ++attempt)
        {
            mm->runDispatchLoopUntil (5);

            juce::Component* menu = nullptr;
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
            {
                auto* c = juce::Desktop::getInstance().getComponent (i);
                if (c != nullptr && c != &editor && c->isVisible() && c->getWidth() > 40 && c->getHeight() > 40
                    && (menu == nullptr || c->getHeight() > menu->getHeight()))
                    menu = c;
            }

            if (menu != nullptr)
            {
                const auto image = menu->createComponentSnapshot (menu->getLocalBounds(), true, scale);
                file.getParentDirectory().createDirectory();
                file.deleteFile();
                juce::FileOutputStream out (file);
                saved = out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
            }
        }

        juce::PopupMenu::dismissAllActiveMenus();
        mm->runDispatchLoopUntil (50);
        editor.removeFromDesktop();
        return saved;
    }
}
