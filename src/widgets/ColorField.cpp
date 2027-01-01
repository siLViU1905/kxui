#include "ColorField.h"

#include <algorithm>
#include <utility>

#include "PopupFrame.h"
#include "kxui/Builders.h"
#include "kxui/Context.h"
#include "kxui/Hsv.h"

namespace kxui::details
{
    ColorField::ColorField(Color color, bool alpha) : mColor(color), mAlpha(alpha)
    {
    }

    void ColorField::Activate()
    {
        constexpr float kPadding{8.f};

        // The popup is not a child, so it has to be given the style.
        const Theme theme{GetTheme()};
        auto        content{column().Padding(kPadding).Child(color_edit(mColor).Alpha(mAlpha).OnChange([this](Color color)
        {
            SetColor(color);
            if (const auto onChange{mOnChange})
                onChange(color);
        }))};
        auto frame{make_fixed_popup_frame(theme, content.Build())};
        frame->SetStyle([theme](Theme& target) { target = theme; });
        GetContext()->OpenPopup(std::move(frame), *this);
    }

    void ColorField::SetColor(Color color)
    {
        mColor = color;
        InvalidatePaint();
    }

    void ColorField::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    Vec2 ColorField::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        const Vec2  text{layout.MeasureText(to_hex(mColor, mAlpha), theme.fontSize)};
        return Vec2{text.y + theme.buttonIconGap + text.x, text.y} + theme.fieldPadding.Size();
    }

    void ColorField::PaintContent(Painter& painter) const
    {
        constexpr float kSwatchRadius{3.f};

        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const Rect  content{bounds.Inset(theme.fieldPadding)};
        PaintFocusRing(painter, bounds, theme.fieldRadius);
        painter.FillRect(bounds, mix(theme.fieldBorder, theme.focusRing, GetHoverAmount() * 0.5f), theme.fieldRadius);
        painter.FillRect(bounds.Inset(Edges::all(theme.fieldBorderWidth)), theme.field,
                         std::max(0.f, theme.fieldRadius - theme.fieldBorderWidth));
        painter.FillRect({content.x, content.y, content.height, content.height}, mColor, kSwatchRadius);
        painter.StrokeRect({content.x, content.y, content.height, content.height}, 1.f, theme.fieldBorder, kSwatchRadius);

        const float offset{content.height + theme.buttonIconGap};
        painter.DrawString({content.x + offset, content.y},
                           GetLayoutContext().ElideText(to_hex(mColor, mAlpha), theme.fontSize, content.width - offset),
                           theme.fontSize, theme.text);
    }
}
