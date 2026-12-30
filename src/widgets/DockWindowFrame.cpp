#include "DockWindowFrame.h"

#include <algorithm>

namespace kxui::details
{
    constexpr Vec2 kMinWindowSize{140.f, 90.f};

    DockWindowFrame::DockWindowFrame(DockArea& area) : mArea(area), mMoving(false)
    {
    }

    CursorShape DockWindowFrame::GetCursorShape() const
    {
        const auto& edges{IsPressed() ? mPressedEdges : mHoveredEdges};
        if (edges.left || edges.right)
            return CursorShape::ResizeHorizontal;
        return edges.bottom ? CursorShape::ResizeVertical : CursorShape::Arrow;
    }

    bool DockWindowFrame::IsFocusable() const
    {
        return false;
    }

    bool DockWindowFrame::IsHeld() const
    {
        return IsPressed();
    }

    Vec2 DockWindowFrame::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {};
    }

    void DockWindowFrame::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        painter.FillRect(GetBounds(), theme.popupBorder, theme.fieldRadius);
        painter.FillRect(GetBounds().Inset({theme.popupBorderWidth, theme.popupBorderWidth, theme.popupBorderWidth, theme.popupBorderWidth}),
                         theme.popup, std::max(0.f, theme.fieldRadius - theme.popupBorderWidth));
    }

    void DockWindowFrame::HandlePress(Vec2 position, int clickCount)
    {
        const auto* window{FindWindow()};
        if (!window)
            return;

        mPressedEdges = GetEdgesAt(position);
        // The space next to the tabs acts as the title bar.
        mMoving = !mPressedEdges.Any() && DockArea::visit_leaves(window->root.get(), [&](const DockArea::Node& leaf)
        {
            const auto& bounds{leaf.bounds};
            return Rect{bounds.x, bounds.y, bounds.width, leaf.headerHeight}.Contains(position);
        });
        mPressPosition = position;
        mPressRect = window->rect;
    }

    bool DockWindowFrame::HandlesDragging() const
    {
        return true;
    }

    void DockWindowFrame::HandleDrag(Vec2 position)
    {
        auto* window{FindWindow()};
        if (!window || (!mMoving && !mPressedEdges.Any()))
            return;

        const Vec2 moved{position - mPressPosition};
        auto       rect{mPressRect};
        if (mMoving)
        {
            rect.x += moved.x;
            rect.y += moved.y;
        }
        if (mPressedEdges.left)
        {
            rect.width = std::max(kMinWindowSize.x, mPressRect.width - moved.x);
            rect.x = mPressRect.x + mPressRect.width - rect.width;
        }
        if (mPressedEdges.right)
            rect.width = std::max(kMinWindowSize.x, mPressRect.width + moved.x);
        if (mPressedEdges.bottom)
            rect.height = std::max(kMinWindowSize.y, mPressRect.height + moved.y);

        window->rect = rect;
        InvalidateLayout();
    }

    void DockWindowFrame::HandleInteractionChanged()
    {
        Control::HandleInteractionChanged();
        // After the release the window may attach to or detach from the area.
        if (!IsPressed())
            InvalidateLayout();
    }

    void DockWindowFrame::HandleHover(Vec2 position)
    {
        mHoveredEdges = GetEdgesAt(position);
    }

    DockWindowFrame::Edges DockWindowFrame::GetEdgesAt(Vec2 position) const
    {
        const auto& bounds{GetBounds()};
        const float border{GetTheme().dock.resizeBorder};
        return {
            position.x < bounds.x + border, position.x >= bounds.x + bounds.width - border,
            position.y >= bounds.y + bounds.height - border
        };
    }

    DockArea::Window* DockWindowFrame::FindWindow() const
    {
        const auto found{std::ranges::find(mArea.mWindows, this, &DockArea::Window::frame)};
        return found != mArea.mWindows.end() ? &*found : nullptr;
    }
}
