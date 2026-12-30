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

    struct DialogButton
    {
        std::string           text;
        std::function<void()> onClick;
    };

    // Shows a question or a message above everything else. Every button closes it before calling its handler.
    void open_message(Context& context, const std::string& title, const std::string& message,
                      const std::vector<DialogButton>& buttons);
}
