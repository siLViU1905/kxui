#include "kxui/widgets/Icon.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace kxui
{
    namespace details
    {
        constexpr float kIconGrid{16.f};
        constexpr float kIconStroke{1.6f};

        using Line = std::vector<Vec2>;

        // Lines on a 16 x 16 grid.
        std::vector<Line> get_icon_lines(IconId icon)
        {
            switch (icon)
            {
                case IconId::Check: return {{{3.f, 8.5f}, {6.5f, 12.f}, {13.f, 4.5f}}};
                case IconId::Close: return {{{4.f, 4.f}, {12.f, 12.f}}, {{12.f, 4.f}, {4.f, 12.f}}};
                case IconId::Plus: return {{{8.f, 3.f}, {8.f, 13.f}}, {{3.f, 8.f}, {13.f, 8.f}}};
                case IconId::Minus: return {{{3.f, 8.f}, {13.f, 8.f}}};
                case IconId::ChevronUp: return {{{4.f, 10.f}, {8.f, 6.f}, {12.f, 10.f}}};
                case IconId::ChevronDown: return {{{4.f, 6.f}, {8.f, 10.f}, {12.f, 6.f}}};
                case IconId::ChevronLeft: return {{{10.f, 4.f}, {6.f, 8.f}, {10.f, 12.f}}};
                case IconId::ChevronRight: return {{{6.f, 4.f}, {10.f, 8.f}, {6.f, 12.f}}};
                case IconId::ArrowUp: return {{{8.f, 13.f}, {8.f, 3.f}}, {{4.f, 7.f}, {8.f, 3.f}, {12.f, 7.f}}};
                case IconId::ArrowDown: return {{{8.f, 3.f}, {8.f, 13.f}}, {{4.f, 9.f}, {8.f, 13.f}, {12.f, 9.f}}};
                case IconId::ArrowLeft: return {{{13.f, 8.f}, {3.f, 8.f}}, {{7.f, 4.f}, {3.f, 8.f}, {7.f, 12.f}}};
                case IconId::ArrowRight: return {{{3.f, 8.f}, {13.f, 8.f}}, {{9.f, 4.f}, {13.f, 8.f}, {9.f, 12.f}}};
                case IconId::Menu:
                    return {{{3.f, 4.f}, {13.f, 4.f}}, {{3.f, 8.f}, {13.f, 8.f}}, {{3.f, 12.f}, {13.f, 12.f}}};
                case IconId::Search:
                {
                    Line circle;
                    for (int i{}; i <= 16; ++i)
                    {
                        const float angle{static_cast<float>(i) * std::numbers::pi_v<float> / 8.f};
                        circle.push_back({7.f + 4.f * std::cos(angle), 7.f + 4.f * std::sin(angle)});
                    }
                    return {circle, {{10.f, 10.f}, {13.5f, 13.5f}}};
                }
                case IconId::Folder:
                    return {{{2.f, 12.5f}, {2.f, 3.5f}, {6.f, 3.5f}, {7.5f, 5.5f}, {14.f, 5.5f}, {14.f, 12.5f}, {2.f, 12.5f}}};
                case IconId::File:
                    return {
                        {{9.f, 2.f}, {4.f, 2.f}, {4.f, 14.f}, {12.f, 14.f}, {12.f, 5.f}, {9.f, 2.f}, {9.f, 5.f}, {12.f, 5.f}}
                    };
                case IconId::Trash:
                    return {
                        {{2.5f, 4.f}, {13.5f, 4.f}}, {{6.f, 4.f}, {6.f, 2.f}, {10.f, 2.f}, {10.f, 4.f}},
                        {{4.f, 4.f}, {4.7f, 14.f}, {11.3f, 14.f}, {12.f, 4.f}}, {{8.f, 7.f}, {8.f, 11.f}}
                    };
                case IconId::Edit:
                    return {{{3.f, 13.f}, {3.7f, 10.f}, {11.f, 2.7f}, {13.3f, 5.f}, {6.f, 12.3f}, {3.f, 13.f}}};
                case IconId::Play: return {{{5.f, 3.f}, {13.f, 8.f}, {5.f, 13.f}, {5.f, 3.f}}};
                case IconId::Pause: return {{{5.5f, 3.f}, {5.5f, 13.f}}, {{10.5f, 3.f}, {10.5f, 13.f}}};
                case IconId::Warning:
                    return {
                        {{8.f, 2.f}, {14.5f, 13.5f}, {1.5f, 13.5f}, {8.f, 2.f}}, {{8.f, 6.5f}, {8.f, 9.5f}},
                        {{8.f, 11.4f}, {8.f, 11.6f}}
                    };
                case IconId::Reset:
                {
                    // Almost a circle, from the upper left all the way around to the lower left.
                    Line arc;
                    for (int i{}; i <= 15; ++i)
                    {
                        const float angle{(200.f + static_cast<float>(i) * 20.f) * std::numbers::pi_v<float> / 180.f};
                        arc.push_back({8.f + 5.f * std::cos(angle), 8.5f + 5.f * std::sin(angle)});
                    }
                    return {arc, {{3.f, 3.f}, {3.3f, 6.8f}, {7.f, 6.8f}}};
                }
            }
            return {};
        }
    }

    void paint_icon(Painter& painter, IconId icon, const Rect& bounds, Color color)
    {
        const float scale{std::min(bounds.width, bounds.height) / details::kIconGrid};
        for (const auto& line : details::get_icon_lines(icon))
            for (size_t i{1}; i < line.size(); ++i)
                painter.DrawLine(bounds.Position() + line[i - 1] * scale, bounds.Position() + line[i] * scale,
                                 details::kIconStroke * scale, color);
    }

    Icon::Icon(IconId icon) : mIcon(icon), mSize(details::kIconGrid)
    {
    }

    void Icon::SetIcon(IconId icon)
    {
        mIcon = icon;
        InvalidatePaint();
    }

    void Icon::SetSize(float size)
    {
        mSize = size;
        InvalidateLayout();
    }

    void Icon::SetColor(std::optional<Color> color)
    {
        mColor = color;
        InvalidatePaint();
    }

    Vec2 Icon::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {mSize, mSize};
    }

    void Icon::PaintContent(Painter& painter) const
    {
        const auto& bounds{GetBounds()};
        const Vec2  position{bounds.Position() + (bounds.Size() - Vec2{mSize, mSize}) * 0.5f};
        paint_icon(painter, mIcon, {position.x, position.y, mSize, mSize}, mColor.value_or(painter.GetTheme().text));
    }
}
