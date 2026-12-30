#include "kxui/widgets/Button.h"

namespace kxui
{
    Button::Button(std::string text) : mText(std::move(text))
    {
    }

    void Button::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};

        PaintFocusRing(painter, bounds, theme.buttonRadius);

        const Color hovered{mix(theme.button, theme.buttonHovered, GetHoverAmount())};
        const Color background{mix(hovered, theme.buttonPressed, GetPressAmount())};

        painter.FillRect(bounds, background, theme.buttonRadius);
        float x{bounds.x + (bounds.width - GetContentWidth(theme)) / 2.f};
        if (mIcon)
        {
            paint_icon(painter, *mIcon, {x, bounds.y + (bounds.height - theme.buttonIconSize) / 2.f,
                                         theme.buttonIconSize, theme.buttonIconSize}, theme.text);
            x += theme.buttonIconSize + theme.buttonIconGap;
        }
        painter.DrawString({x, bounds.y + (bounds.height - mTextSize.y) / 2.f}, mText, theme.fontSize, theme.text);
    }

    void Button::Activate()
    {
        if (!mOnClick)
            return;

        // The handler may replace itself through SetOnClick.
        const auto onClick{mOnClick};
        onClick();
    }

    const std::string& Button::GetText() const
    {
        return mText;
    }

    void Button::SetText(std::string text)
    {
        if (mText == text)
            return;

        mText = std::move(text);
        InvalidateLayout();
    }

    void Button::SetIcon(std::optional<IconId> icon)
    {
        mIcon = icon;
        InvalidateLayout();
    }

    void Button::SetOnClick(OnClick onClick)
    {
        mOnClick = std::move(onClick);
    }

    Vec2 Button::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        mTextSize = layout.MeasureText(mText, theme.fontSize);
        return Vec2{GetContentWidth(theme), mTextSize.y} + theme.buttonPadding.Size();
    }

    float Button::GetContentWidth(const Theme& theme) const
    {
        if (!mIcon)
            return mTextSize.x;
        return theme.buttonIconSize + (mText.empty() ? 0.f : theme.buttonIconGap + mTextSize.x);
    }
}
