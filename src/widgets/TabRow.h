#pragma once

#include <span>

#include "kxui/widgets/LinearLayout.h"

namespace kxui::details
{
    // The largest width that a tab title may have, so that all of them fit into the available space. Titles that need less
    // keep their width. Returns infinity when there is enough space.
    float find_title_limit(std::span<const float> widths, float available);

    // The titles of Tabs, all of them a TabTitle. They share the space when there is too little of it.
    class TabRow : public Row
    {
    public:
        TabRow();

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
    };
}
