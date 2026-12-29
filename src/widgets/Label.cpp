#include "kxui/widgets/Label.h"

namespace kxui
{
    Label::Label(std::string text) : mText(std::move(text))
    {
    }

    void Label::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        painter.DrawString(GetBounds().Position(), mText, mFontSize.value_or(theme.fontSize), mColor.value_or(theme.text));
    }

    const std::string& Label::GetText() const
    {
        return mText;
    }

    void Label::SetText(std::string text)
    {
        if (mText == text)
            return;

        mText = std::move(text);
        InvalidateLayout();
    }

    void Label::SetFontSize(std::optional<float> fontSize)
    {
        mFontSize = fontSize;
        InvalidateLayout();
    }

    void Label::SetColor(std::optional<Color> color)
    {
        mColor = color;
        InvalidatePaint();
    }

    Vec2 Label::MeasureContent(const LayoutContext& layout)
    {
        return layout.MeasureText(mText, mFontSize.value_or(layout.GetTheme().fontSize));
    }
}
