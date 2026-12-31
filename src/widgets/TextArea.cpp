#include "kxui/widgets/TextArea.h"

#include <algorithm>

#include "TextAreaContent.h"
#include "kxui/Context.h"
#include "kxui/widgets/ScrollView.h"

namespace kxui
{
    TextArea::TextArea(std::string text) : mSize{320.f, 140.f}
    {
        auto content{std::make_unique<details::TextAreaContent>(std::move(text))};
        mContent = content.get();
        mChildren.push_back(std::make_unique<ScrollView>(std::move(content)));
        Adopt(*mChildren.front());
    }

    std::span<const std::unique_ptr<Widget>> TextArea::GetChildren() const
    {
        return mChildren;
    }

    const std::string& TextArea::GetText() const
    {
        return mContent->GetText();
    }

    void TextArea::SetText(std::string text)
    {
        mContent->SetText(text);
    }

    void TextArea::SetSize(Vec2 size)
    {
        mSize = size;
        InvalidateLayout();
    }

    void TextArea::SetPlaceholder(std::string placeholder)
    {
        mContent->SetPlaceholder(std::move(placeholder));
    }

    void TextArea::SetReadOnly(bool readOnly)
    {
        mContent->SetReadOnly(readOnly);
    }

    bool TextArea::IsReadOnly() const
    {
        return mContent->IsReadOnly();
    }

    void TextArea::SetMaxLength(std::optional<size_t> maxLength)
    {
        mContent->SetMaxLength(maxLength);
    }

    void TextArea::SetOnChange(OnChange onChange)
    {
        mContent->SetOnChange(std::move(onChange));
    }

    void TextArea::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    Vec2 TextArea::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {std::min(mSize.x, maxWidth), mSize.y};
    }

    void TextArea::ArrangeContent(const Rect& bounds)
    {
        const auto layout{GetLayoutContext()};
        const Rect inner{bounds.Inset(layout.GetTheme().fieldPadding)};
        // Measured here because the text wraps at the final width, which can differ from the wanted one.
        mChildren.front()->Measure(layout, inner.width);
        mChildren.front()->Arrange(inner);
    }

    void TextArea::PaintContent(Painter& painter) const
    {
        const auto paintText{[this, &painter] { mChildren.front()->Paint(painter); }};
        const auto paintDefault{[this, &painter, &paintText]
        {
            mContent->PaintFrame(painter, GetBounds());
            paintText();
        }};
        if (!mPaint)
        {
            paintDefault();
            return;
        }

        TextAreaState state{mContent->GetFrameState(GetBounds())};
        state.paintDefault = paintDefault;
        state.paintText = paintText;
        mPaint(painter, state);
    }
}
