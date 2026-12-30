#include "OptionItem.h"

#include <algorithm>

namespace kxui::details
{
    OptionItem::OptionItem(size_t index, std::string text, bool selected, Dropdown::OptionPaintFunction paint, OnSelect onSelect)
        : mIndex(index), mText(std::move(text)), mSelected(selected), mPaint(std::move(paint)), mOnSelect(std::move(onSelect))
    {
    }

    void OptionItem::Activate()
    {
        mOnSelect();
    }

    Vec2 OptionItem::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        return layout.MeasureText(mText, theme.fontSize) + theme.fieldPadding.Size();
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
        return state;
    }

    void OptionItem::PaintDefault(Painter& painter, const OptionState& state) const
    {
        const auto& theme{painter.GetTheme()};
        const Color highlight{mix(theme.popup, theme.buttonHovered, std::max(state.hover, state.focus))};
        painter.FillRect(state.bounds, highlight, theme.fieldRadius);
        painter.DrawString(state.textPosition, state.text, theme.fontSize, state.selected ? theme.accent : theme.text);
    }
}
