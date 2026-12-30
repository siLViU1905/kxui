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
        const float thickness{layout.GetTheme().splitter.thickness};
        return {thickness, thickness};
    }

    void SplitHandle::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const float line{theme.splitter.lineWidth};
        auto        color{theme.splitter.line.value_or(theme.accent)};
        color.a = static_cast<uint8_t>(static_cast<float>(color.a) * std::max(GetHoverAmount(), IsPressed() ? 1.f : 0.f));
        if (mVertical)
            painter.FillRect({bounds.x + (bounds.width - line) / 2.f, bounds.y, line, bounds.height}, color);
        else
            painter.FillRect({bounds.x, bounds.y + (bounds.height - line) / 2.f, bounds.width, line}, color);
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
