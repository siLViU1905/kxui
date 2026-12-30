#include "kxui/widgets/Button.h"

namespace kxui
{
    Button::Button(std::string text) : mText(std::move(text))
    {
    }

    void Button::PaintContent(Painter& painter) const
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

    ButtonState Button::GetState(const Theme& theme) const
    {
        const auto& bounds{GetBounds()};
        ButtonState state;
        FillState(state);
        state.text = mText;
        state.icon = mIcon;

        float x{bounds.x + (bounds.width - GetContentWidth(theme)) / 2.f};
        if (mIcon)
        {
            state.iconBounds = {x, bounds.y + (bounds.height - theme.buttonIconSize) / 2.f, theme.buttonIconSize, theme.buttonIconSize};
            x += theme.buttonIconSize + theme.buttonIconGap;
        }
        state.textPosition = {x, bounds.y + (bounds.height - mTextSize.y) / 2.f};
        return state;
    }

    void Button::PaintDefault(Painter& painter, const ButtonState& state) const
    {
        const auto& theme{painter.GetTheme()};
        PaintFocusRing(painter, state.bounds, theme.buttonRadius);

        const Color hovered{mix(theme.button, theme.buttonHovered, state.hover)};
        const Color background{mix(hovered, theme.buttonPressed, state.press)};
        painter.FillRect(state.bounds, background, theme.buttonRadius);
        if (state.icon)
            paint_icon(painter, *state.icon, state.iconBounds, theme.text);
        painter.DrawString(state.textPosition, state.text, theme.fontSize, theme.text);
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

    void Button::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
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
