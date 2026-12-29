#include "kxui/widgets/TextInput.h"

#include <algorithm>
#include <utility>

#include "Utf8.h"
#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float kCaretWidth{1.5f};
        constexpr float kBorderWidth{1.f};

        bool is_continuation(char byte)
        {
            return (static_cast<unsigned char>(byte) & 0xC0) == 0x80;
        }

        bool is_control(char32_t codepoint)
        {
            return codepoint < 0x20 || codepoint == 0x7F;
        }

        // Pasted text can span several lines, but the input holds only one.
        std::string to_single_line(std::string_view text)
        {
            std::string result{text};
            std::erase(result, '\r');
            std::ranges::replace_if(result, [](char c) { return c == '\n' || c == '\t'; }, ' ');
            std::erase_if(result, [](char c) { return is_control(static_cast<unsigned char>(c)); });
            return result;
        }
    }

    TextInput::TextInput(std::string text) : mText(details::to_single_line(text)),
                                             mCaret(mText.size()),
                                             mAnchor(mCaret),
                                             mScroll(0.f),
                                             mWidth(220.f)
    {
    }

    CursorShape TextInput::GetCursorShape() const
    {
        return CursorShape::Text;
    }

    const std::string& TextInput::GetText() const
    {
        return mText;
    }

    void TextInput::SetText(std::string text)
    {
        mText = details::to_single_line(text);
        MoveCaret(mText.size(), false);
    }

    void TextInput::SetPlaceholder(std::string placeholder)
    {
        mPlaceholder = std::move(placeholder);
        InvalidatePaint();
    }

    void TextInput::SetWidth(float width)
    {
        mWidth = width;
        InvalidateLayout();
    }

    void TextInput::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void TextInput::SetOnSubmit(OnSubmit onSubmit)
    {
        mOnSubmit = std::move(onSubmit);
    }

    Vec2 TextInput::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        return {mWidth, layout.MeasureText("", theme.fontSize).y + theme.fieldPadding.Size().y};
    }

    void TextInput::ArrangeContent(const Rect& bounds)
    {
        RevealCaret();
    }

    void TextInput::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const Rect  content{bounds.Inset(theme.fieldPadding)};

        PaintFocusRing(painter, bounds, theme.fieldRadius);
        painter.FillRect(bounds, mix(theme.fieldBorder, theme.focusRing, GetHoverAmount() * 0.5f), theme.fieldRadius);
        painter.FillRect(bounds.Inset(Edges::all(details::kBorderWidth)), theme.field,
                         theme.fieldRadius - details::kBorderWidth);

        // Leaves room for the caret after the last character.
        painter.PushClip({content.x, bounds.y, content.width + details::kCaretWidth, bounds.height});
        const Vec2 origin{content.x - mScroll, content.y};
        if (IsFocused() && HasSelection())
        {
            const float start{GetOffsetOf(GetSelectionStart())};
            const float end{GetOffsetOf(GetSelectionEnd())};
            painter.FillRect({origin.x + start, content.y, end - start, content.height}, theme.selection);
        }

        if (mText.empty())
            painter.DrawString(content.Position(), mPlaceholder, theme.fontSize, theme.placeholder);
        else
            painter.DrawString(origin, mText, theme.fontSize, theme.text);

        if (IsFocused())
            painter.FillRect({origin.x + GetOffsetOf(mCaret), content.y, details::kCaretWidth, content.height}, theme.text);
        painter.PopClip();
    }

    void TextInput::HandlePress(Vec2 position, int clickCount)
    {
        MoveCaret(GetPositionAt(position.x), false);
    }

    void TextInput::HandleDrag(Vec2 position)
    {
        MoveCaret(GetPositionAt(position.x), true);
    }

    bool TextInput::HandleKey(const KeyPressed& event)
    {
        switch (event.key)
        {
            case Key::Tab: return false;
            case Key::Left: HandleArrow(false, event.shift); break;
            case Key::Right: HandleArrow(true, event.shift); break;
            case Key::Up:
            case Key::Home: MoveCaret(0, event.shift); break;
            case Key::Down:
            case Key::End: MoveCaret(mText.size(), event.shift); break;
            case Key::Backspace: Erase(false); break;
            case Key::Delete: Erase(true); break;
            case Key::Enter: Submit(); break;
            default:
                if (event.shortcut)
                    HandleShortcut(event.key);
                break;
        }
        return true;
    }

    void TextInput::HandleText(char32_t codepoint)
    {
        if (!details::is_control(codepoint))
            Insert(details::encode(codepoint));
    }

    bool TextInput::ShowsFocus() const
    {
        return IsFocused();
    }

    bool TextInput::HasSelection() const
    {
        return mCaret != mAnchor;
    }

    size_t TextInput::GetSelectionStart() const
    {
        return std::min(mCaret, mAnchor);
    }

    size_t TextInput::GetSelectionEnd() const
    {
        return std::max(mCaret, mAnchor);
    }

    std::string_view TextInput::GetSelectedText() const
    {
        return std::string_view{mText}.substr(GetSelectionStart(), GetSelectionEnd() - GetSelectionStart());
    }

    size_t TextInput::GetPreviousPosition(size_t position) const
    {
        while (position > 0 && details::is_continuation(mText[--position]))
        {
        }
        return position;
    }

    size_t TextInput::GetNextPosition(size_t position) const
    {
        if (position < mText.size())
            ++position;
        while (position < mText.size() && details::is_continuation(mText[position]))
            ++position;
        return position;
    }

    size_t TextInput::GetPositionAt(float x) const
    {
        const float target{x - GetBounds().x - GetContext()->GetTheme().fieldPadding.left + mScroll};
        float       offset{};
        for (size_t position{}; position < mText.size();)
        {
            const size_t next{GetNextPosition(position)};
            const float  nextOffset{GetOffsetOf(next)};
            if (target < (offset + nextOffset) / 2.f)
                return position;
            position = next;
            offset = nextOffset;
        }
        return mText.size();
    }

    float TextInput::GetOffsetOf(size_t position) const
    {
        const auto layout{GetContext()->GetLayoutContext()};
        return layout.MeasureText(std::string_view{mText}.substr(0, position), layout.GetTheme().fontSize).x;
    }

    void TextInput::MoveCaret(size_t position, bool keepAnchor)
    {
        mCaret = position;
        if (!keepAnchor)
            mAnchor = position;
        RevealCaret();
        InvalidatePaint();
    }

    void TextInput::HandleArrow(bool forward, bool extendSelection)
    {
        if (HasSelection() && !extendSelection)
            MoveCaret(forward ? GetSelectionEnd() : GetSelectionStart(), false);
        else
            MoveCaret(forward ? GetNextPosition(mCaret) : GetPreviousPosition(mCaret), extendSelection);
    }

    void TextInput::Erase(bool forward)
    {
        if (!HasSelection())
            mAnchor = forward ? GetNextPosition(mCaret) : GetPreviousPosition(mCaret);
        if (HasSelection())
            ReplaceSelection({});
    }

    void TextInput::Insert(std::string_view text)
    {
        if (!text.empty())
            ReplaceSelection(text);
    }

    void TextInput::ReplaceSelection(std::string_view text)
    {
        const size_t start{GetSelectionStart()};
        mText.replace(start, GetSelectionEnd() - start, text);
        MoveCaret(start + text.size(), false);

        // Copied because the handler may replace itself or the text.
        if (const auto onChange{mOnChange})
            onChange(std::string{mText});
    }

    void TextInput::HandleShortcut(Key key)
    {
        auto* context{GetContext()};
        switch (key)
        {
            case Key::A:
                mAnchor = 0;
                MoveCaret(mText.size(), true);
                break;
            case Key::C:
            case Key::X:
                if (!HasSelection())
                    break;
                context->WriteClipboard(std::string{GetSelectedText()});
                if (key == Key::X)
                    ReplaceSelection({});
                break;
            case Key::V:
                Insert(details::to_single_line(context->ReadClipboard()));
                break;
            default:
                break;
        }
    }

    void TextInput::RevealCaret()
    {
        if (!GetContext())
            return;

        const float width{GetBounds().Inset(GetContext()->GetTheme().fieldPadding).width};
        const float caret{GetOffsetOf(mCaret)};
        const float maxScroll{std::max(0.f, GetOffsetOf(mText.size()) - width)};
        mScroll = std::clamp(mScroll, std::max(0.f, caret - width), std::max(0.f, caret));
        mScroll = std::min(mScroll, maxScroll);
    }

    void TextInput::Submit()
    {
        if (const auto onSubmit{mOnSubmit})
            onSubmit(std::string{mText});
    }
}
