#pragma once

#include <memory>

#include "kxui/Theme.h"
#include "kxui/widgets/Widget.h"

namespace kxui::details
{
    // Border, background and opening animation without scrolling, for content that takes care of it.
    std::unique_ptr<Widget> make_fixed_popup_frame(const Theme& theme, std::unique_ptr<Widget> content);
    // Border, background and opening animation shared by dropdowns and menus. Scrolls when content is tall.
    std::unique_ptr<Widget> make_popup_frame(const Theme& theme, std::unique_ptr<Widget> content);
}
