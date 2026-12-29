#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "kxui/Core.h"
#include "kxui/Geometry.h"

namespace kxui::details
{
    // Either a split with two children or a list of tabs.
    struct DockLayoutNode
    {
        std::vector<DockLayoutNode> children;
        bool                        sideBySide{};
        float                       ratio{};
        std::vector<std::string>    titles;
        size_t                      selected{};
    };

    struct DockLayoutWindow
    {
        DockLayoutNode root;
        Rect           rect;
    };

    struct DockLayout
    {
        DockLayoutNode                root;
        std::vector<DockLayoutWindow> windows;
    };

    std::string        write_dock_layout(const DockLayout& layout);
    Result<DockLayout> read_dock_layout(std::string_view text);
}
