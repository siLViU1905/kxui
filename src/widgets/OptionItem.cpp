#include "OptionItem.h"

#include <algorithm>

namespace kxui::details
{
    OptionItem::OptionItem(size_t index, std::string text, bool selected, Dropdown::OptionPaintFunction paint, OnSelect onSelect)
        : mIndex(index),
          mText(std::move(text)),
          mDetailWidth(0.f),
          mSelected(selected),
          mFocusable(true),
          mMarked(false),
          mPaint(std::move(paint)),
          mOnSelect(std::move(onSelect))
    {
    }

    void OptionItem::Activate()
    {
        mOnSelect();
    }

    bool OptionItem::IsFocusable() const
    {
        return mFocusable;
    }

    const std::string& OptionItem::GetText() const
    {
        return mText;
    }

    void OptionItem::SetDetail(std::string detail)
    {
        mDetail = std::move(detail);
        InvalidateLayout();
    }

    void OptionItem::SetFocusable(bool focusable)
    {
        mFocusable = focusable;
    }

    void OptionItem::SetMarked(bool marked)
    {
        mMarked = marked;
        InvalidatePaint();
    }

    Vec2 OptionItem::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        const Vec2  text{layout.MeasureText(mText, theme.fontSize)};
        mDetailWidth = layout.MeasureText(mDetail, theme.fontSize).x;
        const float detail{mDetail.empty() ? 0.f : theme.menu.shortcutGap + mDetailWidth};
        return Vec2{text.x + detail, text.y} + theme.fieldPadding.Size();
    }

    void OptionItem::PaintContent(Painter& painter) const
    {
        auto state{GetState(painter.GetTheme())};
        if (!mPaint)
        {
            PaintDefault(painter, state);
            return;
        }
        state.paintDefault = [this, &painter, &state] { PaintDefault(painter, state); };
        mPaint(painter, state);
    }

    OptionState OptionItem::GetState(const Theme& theme) const
    {
        OptionState state;
        FillState(state);
        state.index = mIndex;
        state.text = mText;
        state.textPosition = state.bounds.Inset(theme.fieldPadding).Position();
        state.selected = mSelected;
        if (mMarked)
            state.focus = 1.f;
        return state;
    }

    void OptionItem::PaintDefault(Painter& painter, const OptionState& state) const
    {
        const auto& theme{painter.GetTheme()};
        const Color highlight{mix(theme.popup, theme.buttonHovered, std::max(state.hover, state.focus))};
        painter.FillRect(state.bounds, highlight, theme.fieldRadius);
        painter.DrawString(state.textPosition, state.text, theme.fontSize, state.selected ? theme.accent : theme.text);

        const Rect content{state.bounds.Inset(theme.fieldPadding)};
        painter.DrawString({content.x + content.width - mDetailWidth, content.y}, mDetail, theme.fontSize, theme.placeholder);
    }
}
