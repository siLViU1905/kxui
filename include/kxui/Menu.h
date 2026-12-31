#pragma once

#include <functional>
#include <string>
#include <vector>

#include "kxui/Context.h"

namespace kxui
{
    struct MenuItem
    {
        std::string           text;
        std::function<void()> onSelect;
        // Opens as a submenu when not empty.
        std::vector<MenuItem> items;
        // Such as "Ctrl+S", as read by parse_shortcut. A MenuBar selects the item when the keys are pressed. Other menus
        // only display it, and so does a MenuBar when the text is something else.
        std::string           shortcut;
        bool                  enabled{true};
        bool                  checked{};
        bool                  separator{};
    };

    // Opens a menu that closes when an item is selected. The anchor owns it, as with Context::OpenPopup.
    void open_menu(Context& context, Widget& anchor, const std::vector<MenuItem>& items, PopupOptions options = {});

    // Shows all items in the upper part of the window, below a text field that filters them. An item of a submenu has the
    // names of the menus around it in front. Disabled items and separators are left out. Needs a root.
    void open_command_palette(Context& context, const std::vector<MenuItem>& items, std::string placeholder = "Search");

    struct DialogButton
    {
        std::string           text;
        std::function<void()> onClick;
    };

    // Shows a question or a message above everything else. Every button closes it before calling its handler.
    void open_message(Context& context, const std::string& title, const std::string& message,
                      const std::vector<DialogButton>& buttons);
}
