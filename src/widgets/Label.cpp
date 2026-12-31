#include "kxui/widgets/Label.h"

namespace kxui
{
    Label::Label(std::string text) : mText(std::move(text)), mWrap(true), mElide(false)
    {
    }

    void Label::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        painter.DrawString(GetBounds().Position(), mLines, mFontSize.value_or(theme.fontSize), mColor.value_or(theme.text),
                           mFont);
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

    void Label::SetFont(std::optional<FontId> font)
    {
        mFont = font;
        InvalidateLayout();
    }

    void Label::SetColor(std::optional<Color> color)
    {
        mColor = color;
        InvalidatePaint();
    }

    void Label::SetWrap(bool wrap)
    {
        mWrap = wrap;
        InvalidateLayout();
    }

    void Label::SetElide(bool elide)
    {
        mElide = elide;
        InvalidateLayout();
    }

    Vec2 Label::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const float fontSize{mFontSize.value_or(layout.GetTheme().fontSize)};
        if (mElide)
            mLines = layout.ElideText(mText, fontSize, maxWidth, mFont);
        else
            mLines = mWrap ? layout.WrapText(mText, fontSize, maxWidth, mFont) : mText;
        return layout.MeasureText(mLines, fontSize, mFont);
    }
}
