#include "ScrollBar.h"

#include <algorithm>

namespace kxui::details
{
    ScrollBar::ScrollBar(Direction direction, OnScroll onScroll) : mDirection(direction),
                                                                   mOnScroll(std::move(onScroll)),
                                                                   mViewport(0.f),
                                                                   mContent(0.f),
                                                                   mOffset(0.f),
                                                                   mGrab(0.f)
    {
    }

    CursorShape ScrollBar::GetCursorShape() const
    {
        return CursorShape::Arrow;
    }

    bool ScrollBar::IsFocusable() const
    {
        return false;
    }

    void ScrollBar::SetMetrics(float viewport, float content, float offset)
    {
        mViewport = viewport;
        mContent = content;
        mOffset = offset;
    }

    Vec2 ScrollBar::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const float width{layout.GetTheme().scrollBar.width};
        return mDirection == Direction::Vertical ? Vec2{width, 0.f} : Vec2{0.f, width};
    }

    void ScrollBar::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.scrollBar};
        const Rect  thumb{GetThumbBounds()};
        const float width{style.thumbWidth + style.thumbHoverGrowth * GetHoverAmount()};
        const Color color{
            mix(style.thumb.value_or(theme.fieldBorder), style.thumbHovered.value_or(theme.placeholder), GetHoverAmount())
        };
        const Rect  visible{
            mDirection == Direction::Vertical
                ? Rect{thumb.x + thumb.width - width, thumb.y, width, thumb.height}
                : Rect{thumb.x, thumb.y + thumb.height - width, thumb.width, width}
        };
        painter.FillRect(visible, color, style.radius.value_or(width / 2.f));
    }

    void ScrollBar::HandlePress(Vec2 position, int clickCount)
    {
        const Rect thumb{GetThumbBounds()};
        mGrab = thumb.Contains(position) ? Along(position - thumb.Position()) : Along(thumb.Size()) / 2.f;
        HandleDrag(position);
    }

    bool ScrollBar::HandlesDragging() const
    {
        return true;
    }

    void ScrollBar::HandleDrag(Vec2 position)
    {
        const auto& bounds{GetBounds()};
        const float travel{Along(bounds.Size() - GetThumbBounds().Size())};
        if (travel > 0.f)
            mOnScroll((Along(position - bounds.Position()) - mGrab) / travel * GetMaxOffset());
    }

    Rect ScrollBar::GetThumbBounds() const
    {
        const auto& bounds{GetBounds()};
        if (mContent <= 0.f)
            return bounds;

        const float track{Along(bounds.Size())};
        const float length{std::min(track, std::max(GetTheme().scrollBar.minThumbLength, track * mViewport / mContent))};
        const float progress{GetMaxOffset() > 0.f ? mOffset / GetMaxOffset() : 0.f};
        const float start{(track - length) * progress};
        if (mDirection == Direction::Vertical)
            return {bounds.x, bounds.y + start, bounds.width, length};
        return {bounds.x + start, bounds.y, length, bounds.height};
    }

    float ScrollBar::GetMaxOffset() const
    {
        return std::max(0.f, mContent - mViewport);
    }

    float ScrollBar::Along(Vec2 value) const
    {
        return mDirection == Direction::Vertical ? value.y : value.x;
    }
}
