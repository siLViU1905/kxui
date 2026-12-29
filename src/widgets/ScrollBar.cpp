#include "ScrollBar.h"

#include <algorithm>

namespace kxui::details
{
    constexpr float kMinThumbHeight{24.f};
    constexpr float kThumbWidth{6.f};
    constexpr float kThumbHoverGrowth{3.f};

    ScrollBar::ScrollBar(OnScroll onScroll) : mOnScroll(std::move(onScroll)),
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
        return {kWidth, 0.f};
    }

    void ScrollBar::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const Rect  thumb{GetThumbBounds()};
        const float width{kThumbWidth + kThumbHoverGrowth * GetHoverAmount()};
        painter.FillRect({thumb.x + thumb.width - width, thumb.y, width, thumb.height},
                         mix(theme.fieldBorder, theme.placeholder, GetHoverAmount()), width / 2.f);
    }

    void ScrollBar::HandlePress(Vec2 position, int clickCount)
    {
        const Rect thumb{GetThumbBounds()};
        mGrab = thumb.Contains(position) ? position.y - thumb.y : thumb.height / 2.f;
        HandleDrag(position);
    }

    bool ScrollBar::HandlesDragging() const
    {
        return true;
    }

    void ScrollBar::HandleDrag(Vec2 position)
    {
        const auto& bounds{GetBounds()};
        const float travel{bounds.height - GetThumbBounds().height};
        if (travel > 0.f)
            mOnScroll((position.y - mGrab - bounds.y) / travel * GetMaxOffset());
    }

    Rect ScrollBar::GetThumbBounds() const
    {
        const auto& bounds{GetBounds()};
        if (mContent <= 0.f)
            return bounds;

        const float height{std::min(bounds.height, std::max(kMinThumbHeight, bounds.height * mViewport / mContent))};
        const float progress{GetMaxOffset() > 0.f ? mOffset / GetMaxOffset() : 0.f};
        return {bounds.x, bounds.y + (bounds.height - height) * progress, bounds.width, height};
    }

    float ScrollBar::GetMaxOffset() const
    {
        return std::max(0.f, mContent - mViewport);
    }
}
