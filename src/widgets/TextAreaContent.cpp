#include "TextAreaContent.h"

#include <algorithm>
#include <utility>

#include "TextPosition.h"
#include "kxui/Context.h"

namespace kxui::details
{
    constexpr float kLineBreakWidth{5.f};

    TextAreaContent::TextAreaContent(std::string text) : mEditor(text, TextEditor::Mode::MultiLine),
                                                         mLineHeight(0.f)
    {
    }

    CursorShape TextAreaContent::GetCursorShape() const
    {
        return CursorShape::Text;
    }

    bool TextAreaContent::AcceptsText() const
    {
        return !IsReadOnly();
    }

    const std::string& TextAreaContent::GetText() const
    {
        return mEditor.GetText();
    }

    void TextAreaContent::SetText(std::string_view text)
    {
        mEditor.SetText(text);
        InvalidateLayout();
    }

    void TextAreaContent::SetPlaceholder(std::string placeholder)
    {
        mPlaceholder = std::move(placeholder);
        InvalidateLayout();
    }

    void TextAreaContent::SetReadOnly(bool readOnly)
    {
        mEditor.SetReadOnly(readOnly);
        InvalidatePaint();
    }

    bool TextAreaContent::IsReadOnly() const
    {
        return mEditor.IsReadOnly();
    }

    void TextAreaContent::SetMaxLength(std::optional<size_t> maxLength)
    {
        mEditor.SetMaxLength(maxLength);
    }

    void TextAreaContent::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void TextAreaContent::PaintFrame(Painter& painter, const Rect& bounds) const
    {
        const auto& theme{painter.GetTheme()};
        PaintFocusRing(painter, bounds, theme.fieldRadius);
        painter.FillRect(bounds, mix(theme.fieldBorder, theme.focusRing, GetHoverAmount() * 0.5f), theme.fieldRadius);
        painter.FillRect(bounds.Inset(Edges::all(theme.fieldBorderWidth)), theme.field,
                         std::max(0.f, theme.fieldRadius - theme.fieldBorderWidth));
    }

    TextAreaState TextAreaContent::GetFrameState(const Rect& bounds) const
    {
        TextAreaState state;
        FillState(state);
        state.bounds = bounds;
        state.readOnly = IsReadOnly();
        return state;
    }

    Vec2 TextAreaContent::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        mLineHeight = layout.MeasureText("", theme.fontSize).y;

        // Wrapping replaces single spaces by line breaks, so positions are the same as in the original text.
        const auto wrapped{layout.WrapText(mEditor.GetText(), theme.fontSize, maxWidth - theme.caretWidth)};
        mLines.clear();
        size_t start{};
        for (size_t end{wrapped.find('\n')}; end != std::string::npos; end = wrapped.find('\n', start))
        {
            mLines.push_back({start, end});
            start = end + 1;
        }
        mLines.push_back({start, wrapped.size()});

        mPlaceholderLines = mEditor.GetText().empty() ? layout.WrapText(mPlaceholder, theme.fontSize, maxWidth) : "";
        return {
            0.f, std::max(static_cast<float>(mLines.size()) * mLineHeight, layout.MeasureText(mPlaceholderLines, theme.fontSize).y)
        };
    }

    void TextAreaContent::HandleLayoutFinished()
    {
        const Vec2 caret{GetBounds().Position() + GetCaretOffset()};
        RevealInAncestors({caret.x, caret.y, GetTheme().caretWidth, mLineHeight}, kInstant);
    }

    void TextAreaContent::PaintContent(Painter& painter) const
    {
        const auto&  theme{painter.GetTheme()};
        const auto&  bounds{GetBounds()};
        const auto   layout{GetLayoutContext()};
        const size_t selectionStart{mEditor.GetSelectionStart()};
        const size_t selectionEnd{mEditor.GetSelectionEnd()};

        painter.DrawString(bounds.Position(), mPlaceholderLines, theme.fontSize, theme.placeholder);
        float y{bounds.y};
        for (const auto& line : mLines)
        {
            const auto text{GetLineText(line)};
            if (IsFocused() && selectionStart < selectionEnd && selectionStart <= line.end && selectionEnd > line.start)
            {
                const auto  offsetOf{[&](size_t position)
                {
                    return layout.MeasureText(text.substr(0, position - line.start), theme.fontSize).x;
                }};
                const float start{offsetOf(std::max(selectionStart, line.start))};
                const float end{offsetOf(std::min(selectionEnd, line.end)) + (selectionEnd > line.end ? kLineBreakWidth : 0.f)};
                painter.FillRect({bounds.x + start, y, end - start, mLineHeight}, theme.selection);
            }
            painter.DrawString({bounds.x, y}, text, theme.fontSize, theme.text);
            y += mLineHeight;
        }

        if (IsFocused() && !IsReadOnly())
        {
            const Vec2 caret{bounds.Position() + GetCaretOffset()};
            painter.FillRect({caret.x, caret.y, theme.caretWidth, mLineHeight}, theme.text);
        }
    }

    void TextAreaContent::HandlePress(Vec2 position, int clickCount)
    {
        const size_t target{GetPositionAt(position - GetBounds().Position())};
        const auto&  line{mLines[FindLine(target)]};
        mEditor.MoveTo(target, false);
        if (clickCount == 2)
            mEditor.SelectWord(target);
        else if (clickCount > 2)
        {
            mEditor.MoveTo(line.start, false);
            mEditor.MoveTo(line.end, true);
        }
        Apply(TextEditor::Result::Moved);
    }

    bool TextAreaContent::HandlesDragging() const
    {
        return true;
    }

    void TextAreaContent::HandleDrag(Vec2 position)
    {
        mEditor.MoveTo(GetPositionAt(position - GetBounds().Position()), true);
        Apply(TextEditor::Result::Moved);
    }

    bool TextAreaContent::HandleKey(const KeyPressed& event)
    {
        const auto& line{mLines[FindLine(mEditor.GetCaret())]};
        switch (event.key)
        {
            case Key::Tab:
            case Key::Escape: return false;
            case Key::Up: MoveVertically(-1, event.shift); break;
            case Key::Down: MoveVertically(1, event.shift); break;
            case Key::Home: mEditor.MoveTo(event.shortcut ? 0 : line.start, event.shift); break;
            case Key::End: mEditor.MoveTo(event.shortcut ? mEditor.GetText().size() : line.end, event.shift); break;
            case Key::Enter:
                Apply(mEditor.Insert("\n"));
                return true;
            default:
            {
                const bool used{TextEditor::uses_key(event, IsReadOnly())};
                Apply(mEditor.HandleKey(event, *GetContext()));
                return used;
            }
        }
        Apply(TextEditor::Result::Moved);
        return true;
    }

    void TextAreaContent::HandleText(char32_t codepoint)
    {
        Apply(mEditor.HandleText(codepoint));
    }

    bool TextAreaContent::ShowsFocus() const
    {
        return IsFocused();
    }

    size_t TextAreaContent::FindLine(size_t position) const
    {
        const auto next{std::ranges::upper_bound(mLines, position, {}, &Line::start)};
        return next == mLines.begin() ? 0 : static_cast<size_t>(next - mLines.begin()) - 1;
    }

    std::string_view TextAreaContent::GetLineText(const Line& line) const
    {
        // The text can be newer than the lines until the next layout.
        const std::string_view text{mEditor.GetText()};
        const size_t           start{std::min(line.start, text.size())};
        return text.substr(start, std::min(line.end, text.size()) - start);
    }

    Vec2 TextAreaContent::GetCaretOffset() const
    {
        const size_t index{FindLine(mEditor.GetCaret())};
        const auto   text{GetLineText(mLines[index]).substr(0, mEditor.GetCaret() - mLines[index].start)};
        const auto   layout{GetLayoutContext()};
        return {layout.MeasureText(text, layout.GetTheme().fontSize).x, static_cast<float>(index) * mLineHeight};
    }

    size_t TextAreaContent::GetPositionAt(Vec2 offset) const
    {
        const float  row{std::clamp(offset.y / mLineHeight, 0.f, static_cast<float>(mLines.size() - 1))};
        const auto&  line{mLines[static_cast<size_t>(row)]};
        const auto   layout{GetLayoutContext()};
        return line.start + find_text_position(layout, GetLineText(line), layout.GetTheme().fontSize, offset.x);
    }

    void TextAreaContent::MoveVertically(int lines, bool extendSelection)
    {
        Vec2        target{GetCaretOffset()};
        const float lastLine{static_cast<float>(mLines.size() - 1) * mLineHeight};
        target.y += (static_cast<float>(lines) + 0.5f) * mLineHeight;
        if (target.y < 0.f)
            mEditor.MoveTo(0, extendSelection);
        else if (target.y > lastLine + mLineHeight)
            mEditor.MoveTo(mEditor.GetText().size(), extendSelection);
        else
            mEditor.MoveTo(GetPositionAt(target), extendSelection);
    }

    void TextAreaContent::Apply(TextEditor::Result result)
    {
        if (result == TextEditor::Result::Ignored)
            return;

        // The caret can only be revealed once the new lines are laid out.
        GetContext()->NotifyAfterLayout(*this);
        if (result != TextEditor::Result::Changed)
            return;

        // Copied because the handler may replace itself or the text.
        if (const auto onChange{mOnChange})
            onChange(std::string{mEditor.GetText()});
    }
}
