#include "TabTitle.h"

#include <cmath>
#include <utility>

#include "kxui/widgets/Icon.h"

namespace kxui::details
{
    constexpr float kTabDragThreshold{6.f};

    TabTitle::TabTitle(std::string text, TabTitleCallbacks callbacks, size_t index, const Tabs::PaintFunction* paint)
        : mText(std::move(text)),
          mCallbacks(std::move(callbacks)),
          mIndex(index),
          mPaint(paint),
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
        const float close{mCallbacks.onClose ? theme.tab.closeIconGap + theme.tab.closeIconSize : 0.f};
        return Vec2{text.x + close, text.y} + theme.fieldPadding.Size();
    }

    void TabTitle::PaintContent(Painter& painter) const
    {
        auto state{GetState(painter.GetTheme())};
        if (!mPaint || !*mPaint)
        {
            PaintDefault(painter, state);
            return;
        }
        state.paintDefault = [this, &painter, &state] { PaintDefault(painter, state); };
        (*mPaint)(painter, state);
    }

    TabState TabTitle::GetState(const Theme& theme) const
    {
        const auto& style{theme.tab};
        const auto& bounds{GetBounds()};
        TabState    state;
        FillState(state);
        state.index = mIndex;
        state.text = mText;
        state.textPosition = bounds.Inset(theme.fieldPadding).Position();
        state.selected = mSelected;
        state.indicator = {bounds.x + style.indicatorInset, bounds.y + bounds.height - style.indicatorHeight,
                           bounds.width - 2.f * style.indicatorInset, style.indicatorHeight};
        return state;
    }

    void TabTitle::PaintDefault(Painter& painter, const TabState& state) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.tab};
        auto        background{theme.buttonHovered};
        background.a = static_cast<uint8_t>(140.f * state.hover);

        PaintFocusRing(painter, state.bounds, theme.fieldRadius);
        painter.FillRect(state.bounds, background, theme.fieldRadius);
        painter.DrawString(state.textPosition, state.text, theme.fontSize, state.selected ? theme.text : theme.placeholder);
        if (state.selected)
            painter.FillRect(state.indicator, style.indicator.value_or(theme.accent), style.indicatorHeight / 2.f);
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
        const auto  style{GetTheme().tab};
        const float size{style.closeIconSize};
        return {bounds.x + bounds.width - size - style.closeIconGap, bounds.y + (bounds.height - size) / 2.f, size, size};
    }
}
