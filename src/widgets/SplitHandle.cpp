#include "SplitHandle.h"

#include <algorithm>

namespace kxui::details
{
    SplitHandle::SplitHandle(bool vertical, OnDrag onDrag) : mVertical(vertical), mOnDrag(std::move(onDrag))
    {
    }

    CursorShape SplitHandle::GetCursorShape() const
    {
        return mVertical ? CursorShape::ResizeHorizontal : CursorShape::ResizeVertical;
    }

    bool SplitHandle::IsFocusable() const
    {
        return false;
    }

    Vec2 SplitHandle::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {kThickness, kThickness};
    }

    void SplitHandle::PaintContent(Painter& painter) const
    {
        constexpr float kLine{2.f};

        const auto& bounds{GetBounds()};
        auto        color{painter.GetTheme().accent};
        color.a = static_cast<uint8_t>(255.f * std::max(GetHoverAmount(), IsPressed() ? 1.f : 0.f));
        if (mVertical)
            painter.FillRect({bounds.x + (bounds.width - kLine) / 2.f, bounds.y, kLine, bounds.height}, color);
        else
            painter.FillRect({bounds.x, bounds.y + (bounds.height - kLine) / 2.f, bounds.width, kLine}, color);
    }

    bool SplitHandle::HandlesDragging() const
    {
        return true;
    }

    void SplitHandle::HandleDrag(Vec2 position)
    {
        mOnDrag(position);
    }
}
