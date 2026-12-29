#include "OptionItem.h"

#include <algorithm>

namespace kxui::details
{
    OptionItem::OptionItem(std::string text, bool selected, OnSelect onSelect) : mText(std::move(text)),
                                                                                 mSelected(selected),
                                                                                 mOnSelect(std::move(onSelect))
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
        const auto& theme{painter.GetTheme()};
        const Color highlight{mix(theme.popup, theme.buttonHovered, std::max(GetHoverAmount(), GetFocusAmount()))};
        painter.FillRect(GetBounds(), highlight, theme.fieldRadius);
        painter.DrawString(GetBounds().Inset(theme.fieldPadding).Position(), mText, theme.fontSize,
                           mSelected ? theme.accent : theme.text);
    }
}
