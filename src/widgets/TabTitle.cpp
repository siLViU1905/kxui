#include "TabTitle.h"

#include <cmath>
#include <utility>

#include "kxui/widgets/Icon.h"

namespace kxui::details
{
    constexpr float kCloseSize{14.f};
    constexpr float kCloseGap{8.f};
    constexpr float kTabDragThreshold{6.f};
    constexpr float kIndicatorHeight{2.f};

    TabTitle::TabTitle(std::string text, TabTitleCallbacks callbacks) : mText(std::move(text)),
                                                                        mCallbacks(std::move(callbacks)),
                                                                        mSelected(false),
                                                                        mDragging(false)
    {
    }

    CursorShape TabTitle::GetCursorShape() const
    {
        return CursorShape::Arrow;
    }

    void TabTitle::Activate()
    {
        if (mCallbacks.onClose && GetCloseBounds().Contains(mPressPosition))
        {
            const auto onClose{mCallbacks.onClose};
            onClose();
            return;
        }
        const auto onSelect{mCallbacks.onSelect};
        onSelect();
    }

    void TabTitle::SetSelected(bool selected)
    {
        mSelected = selected;
        InvalidatePaint();
    }

    Vec2 TabTitle::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        const Vec2  text{layout.MeasureText(mText, theme.fontSize)};
        return Vec2{text.x + (mCallbacks.onClose ? kCloseGap + kCloseSize : 0.f), text.y} + theme.fieldPadding.Size();
    }

    void TabTitle::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        auto        background{theme.buttonHovered};
        background.a = static_cast<uint8_t>(140.f * GetHoverAmount());

        PaintFocusRing(painter, bounds, theme.fieldRadius);
        painter.FillRect(bounds, background, theme.fieldRadius);
        painter.DrawString(bounds.Inset(theme.fieldPadding).Position(), mText, theme.fontSize,
                           mSelected ? theme.text : theme.placeholder);
        if (mSelected)
            painter.FillRect({bounds.x + 4.f, bounds.y + bounds.height - kIndicatorHeight, bounds.width - 8.f, kIndicatorHeight},
                             theme.accent, kIndicatorHeight / 2.f);
        if (mCallbacks.onClose)
            paint_icon(painter, IconId::Close, GetCloseBounds(), theme.placeholder);
    }

    void TabTitle::HandlePress(Vec2 position, int clickCount)
    {
        mPressPosition = position;
        mDragging = false;
    }

    bool TabTitle::HandlesDragging() const
    {
        return true;
    }

    void TabTitle::HandleDrag(Vec2 position)
    {
        if (!mCallbacks.onDrag)
            return;

        const Vec2 moved{position - mPressPosition};
        mDragging = mDragging || std::hypot(moved.x, moved.y) >= kTabDragThreshold;
        if (mDragging)
            mCallbacks.onDrag(position);
    }

    void TabTitle::HandleRelease(Vec2 position)
    {
        if (!std::exchange(mDragging, false))
            return;

        // Copied because dropping can destroy this title.
        const auto onDrop{mCallbacks.onDrop};
        onDrop(position);
    }

    void TabTitle::HandleInteractionChanged()
    {
        Control::HandleInteractionChanged();
        if (mDragging && !IsPressed())
        {
            mDragging = false;
            const auto onDragCancel{mCallbacks.onDragCancel};
            onDragCancel();
        }
    }

    Rect TabTitle::GetCloseBounds() const
    {
        const auto& bounds{GetBounds()};
        return {
            bounds.x + bounds.width - kCloseSize - kCloseGap, bounds.y + (bounds.height - kCloseSize) / 2.f, kCloseSize, kCloseSize
        };
    }
}
