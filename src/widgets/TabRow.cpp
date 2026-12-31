#include "TabRow.h"

#include <algorithm>
#include <limits>
#include <vector>

#include "TabTitle.h"

namespace kxui::details
{
    constexpr float kTabSpacing{4.f};

    float find_title_limit(std::span<const float> widths, float available)
    {
        std::vector<float> sorted(widths.begin(), widths.end());
        std::ranges::sort(sorted);
        for (size_t i{}; i < sorted.size(); ++i)
        {
            // What the narrower titles leave is shared by the others.
            const float share{available / static_cast<float>(sorted.size() - i)};
            if (sorted[i] > share)
                return std::max(0.f, share);
            available -= sorted[i];
        }
        return std::numeric_limits<float>::infinity();
    }

    TabRow::TabRow()
    {
        SetSpacing(kTabSpacing);
    }

    Vec2 TabRow::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        std::vector<float> widths;
        for (const auto& child : GetChildren())
        {
            auto& title{static_cast<TabTitle&>(*child)};
            title.SetWidthLimit(std::numeric_limits<float>::infinity());
            widths.push_back(title.Measure(layout, maxWidth).x);
        }

        const float spacing{widths.empty() ? 0.f : kTabSpacing * static_cast<float>(widths.size() - 1)};
        const float limit{find_title_limit(widths, maxWidth - spacing)};
        for (const auto& child : GetChildren())
            static_cast<TabTitle&>(*child).SetWidthLimit(limit);
        return Row::MeasureContent(layout, maxWidth);
    }
}
