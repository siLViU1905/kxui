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

        if (HasVisibleFocus())
            painter.FillRect(bounds.Inset(Edges::all(-theme.focusRingWidth)), theme.focusRing,
                             theme.buttonRadius + theme.focusRingWidth);

        Color background{theme.button};
        if (IsHovered())
            background = IsPressed() ? theme.buttonPressed : theme.buttonHovered;

        painter.FillRect(bounds, background, theme.buttonRadius);
        painter.DrawString(bounds.Position() + (bounds.Size() - mTextSize) * 0.5f, mText, theme.fontSize, theme.text);
    }

    void Button::Activate()
    {
        if (!mOnClick)
            return;

        // The handler may replace itself through SetOnClick.
        const auto onClick{mOnClick};
        onClick();
    }

    bool Button::IsInteractive() const
    {
        return true;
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

    void Button::SetOnClick(OnClick onClick)
    {
        mOnClick = std::move(onClick);
    }

    Vec2 Button::MeasureContent(const LayoutContext& layout)
    {
        const auto& theme{layout.GetTheme()};
        mTextSize = layout.MeasureText(mText, theme.fontSize);
        return mTextSize + theme.buttonPadding.Size();
    }
}
