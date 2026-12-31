#include "kxui/widgets/TextInput.h"

#include <algorithm>
#include <utility>

#include "../Utf8.h"
#include "TextPosition.h"
#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr std::string_view kPasswordDot{"\xE2\x80\xA2"};
    }

    TextInput::TextInput(std::string text) : mEditor(text, TextEditor::Mode::SingleLine),
                                             mErrorHeight(0.f),
                                             mScroll(0.f),
                                             mWidth(220.f)
    {
    }

    CursorShape TextInput::GetCursorShape() const
    {
        return CursorShape::Text;
    }

    bool TextInput::AcceptsText() const
    {
        return !IsReadOnly();
    }

    const std::string& TextInput::GetText() const
    {
        return mEditor.GetText();
    }

    void TextInput::SetText(std::string text)
    {
        mEditor.SetText(text);
        Apply(TextEditor::Result::Moved);
    }

    void TextInput::SelectAll()
    {
        mEditor.SelectAll();
        Apply(TextEditor::Result::Moved);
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

    void TextInput::SetPassword(bool password)
    {
        mEditor.SetPassword(password);
        Apply(TextEditor::Result::Moved);
    }

    void TextInput::SetReadOnly(bool readOnly)
    {
        mEditor.SetReadOnly(readOnly);
        InvalidatePaint();
    }

    bool TextInput::IsReadOnly() const
    {
        return mEditor.IsReadOnly();
    }

    void TextInput::SetMaxLength(std::optional<size_t> maxLength)
    {
        mEditor.SetMaxLength(maxLength);
    }

    void TextInput::SetFilter(Filter filter)
    {
        mEditor.SetFilter(std::move(filter));
    }

    void TextInput::SetError(std::string error)
    {
        if (mError == error)
            return;

        mError = std::move(error);
        InvalidateLayout();
    }

    const std::string& TextInput::GetError() const
    {
        return mError;
    }

    void TextInput::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void TextInput::SetOnSubmit(OnSubmit onSubmit)
    {
        mOnSubmit = std::move(onSubmit);
    }

    void TextInput::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    Vec2 TextInput::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        const auto& style{theme.fieldError};
        const float errorSize{theme.fontSize * style.fontScale};
        mErrorLines = layout.WrapText(mError, errorSize, mWidth);
        mErrorHeight = mError.empty() ? 0.f : style.gap + layout.MeasureText(mErrorLines, errorSize).y;
        return {mWidth, layout.MeasureText("", theme.fontSize).y + theme.fieldPadding.Size().y + mErrorHeight};
    }

    void TextInput::ArrangeContent(const Rect& bounds)
    {
        RevealCaret();
    }

    void TextInput::PaintContent(Painter& painter) const
    {
        PaintState(painter, GetState(painter.GetTheme()));
    }

    Rect TextInput::GetFieldBounds() const
    {
        const auto& bounds{GetBounds()};
        return {bounds.x, bounds.y, bounds.width, std::max(0.f, bounds.height - mErrorHeight)};
    }

    TextInputState TextInput::GetState(const Theme& theme) const
    {
        const Rect     bounds{GetFieldBounds()};
        const Rect     content{bounds.Inset(theme.fieldPadding)};
        const Vec2     origin{content.x - mScroll, content.y};
        TextInputState state;
        FillState(state);
        state.placeholder = mEditor.GetText().empty();
        state.text = state.placeholder ? mPlaceholder : GetShownText();
        state.textPosition = state.placeholder ? content.Position() : origin;
        // Leaves room for the caret after the last character.
        state.textClip = {content.x, bounds.y, content.width + theme.caretWidth, bounds.height};
        if (!IsFocused())
            return state;

        if (mEditor.HasSelection())
        {
            const float start{GetOffsetOf(mEditor.GetSelectionStart())};
            const float end{GetOffsetOf(mEditor.GetSelectionEnd())};
            state.selection = Rect{origin.x + start, content.y, end - start, content.height};
        }
        if (!IsReadOnly())
            state.caret = Rect{origin.x + GetOffsetOf(mEditor.GetCaret()), content.y, theme.caretWidth, content.height};
        return state;
    }

    void TextInput::PaintState(Painter& painter, TextInputState state) const
    {
        state.bounds = GetFieldBounds();
        state.readOnly = IsReadOnly();
        state.error = mError;
        const auto paintText{[&painter, &state]
        {
            const auto& theme{painter.GetTheme()};
            painter.PushClip(state.textClip);
            if (state.selection)
                painter.FillRect(*state.selection, theme.selection);
            painter.DrawString(state.textPosition, state.text, theme.fontSize, state.placeholder ? theme.placeholder : theme.text);
            if (state.caret)
                painter.FillRect(*state.caret, theme.text);
            painter.PopClip();
        }};
        const auto paintDefault{[this, &painter, &state, &paintText]
        {
            PaintField(painter, state);
            paintText();
        }};
        if (mPaint)
        {
            state.paintDefault = paintDefault;
            state.paintText = paintText;
            mPaint(painter, state);
        }
        else
            paintDefault();

        const auto& theme{painter.GetTheme()};
        const auto& style{theme.fieldError};
        painter.DrawString({state.bounds.x, state.bounds.y + state.bounds.height + style.gap}, mErrorLines,
                           theme.fontSize * style.fontScale, theme.error);
    }

    void TextInput::PaintField(Painter& painter, const TextInputState& state) const
    {
        const auto& theme{painter.GetTheme()};
        const Color border{state.error.empty() ? mix(theme.fieldBorder, theme.focusRing, state.hover * 0.5f) : theme.error};
        PaintFocusRing(painter, state.bounds, theme.fieldRadius);
        painter.FillRect(state.bounds, border, theme.fieldRadius);
        painter.FillRect(state.bounds.Inset(Edges::all(theme.fieldBorderWidth)), theme.field,
                         std::max(0.f, theme.fieldRadius - theme.fieldBorderWidth));
    }

    void TextInput::HandlePress(Vec2 position, int clickCount)
    {
        const size_t target{GetPositionAt(position.x)};
        if (clickCount == 2)
            mEditor.SelectWord(target);
        else if (clickCount > 2)
            mEditor.SelectAll();
        else
            mEditor.MoveTo(target, false);
        Apply(TextEditor::Result::Moved);
    }

    bool TextInput::HandlesDragging() const
    {
        return true;
    }

    void TextInput::HandleDrag(Vec2 position)
    {
        mEditor.MoveTo(GetPositionAt(position.x), true);
        Apply(TextEditor::Result::Moved);
    }

    bool TextInput::HandleKey(const KeyPressed& event)
    {
        switch (event.key)
        {
            case Key::Tab:
            case Key::Escape: return false;
            case Key::Up:
            case Key::Home: mEditor.MoveTo(0, event.shift); break;
            case Key::Down:
            case Key::End: mEditor.MoveTo(mEditor.GetText().size(), event.shift); break;
            case Key::Enter:
                if (const auto onSubmit{mOnSubmit})
                    onSubmit(std::string{mEditor.GetText()});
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

    void TextInput::HandleText(char32_t codepoint)
    {
        Apply(mEditor.HandleText(codepoint));
    }

    bool TextInput::ShowsFocus() const
    {
        return IsFocused();
    }

    std::string_view TextInput::GetShownText() const
    {
        return mEditor.IsPassword() ? mMask : mEditor.GetText();
    }

    size_t TextInput::GetPositionAt(float x) const
    {
        const auto  layout{GetLayoutContext()};
        const auto& theme{layout.GetTheme()};
        const auto  shown{
            details::find_text_position(layout, GetShownText(), theme.fontSize,
                                        x - GetBounds().x - theme.fieldPadding.left + mScroll)
        };
        if (!mEditor.IsPassword())
            return shown;

        std::string_view rest{mEditor.GetText()};
        for (size_t i{}; i < shown / details::kPasswordDot.size(); ++i)
            details::next_codepoint(rest);
        return mEditor.GetText().size() - rest.size();
    }

    float TextInput::GetOffsetOf(size_t position) const
    {
        const auto             layout{GetLayoutContext()};
        const std::string_view text{mEditor.GetText()};
        if (mEditor.IsPassword())
            position = details::count_codepoints(text.substr(0, position)) * details::kPasswordDot.size();
        return layout.MeasureText(GetShownText().substr(0, position), layout.GetTheme().fontSize).x;
    }

    void TextInput::RevealCaret()
    {
        if (!GetContext())
            return;

        const float width{std::max(0.f, GetBounds().Inset(GetTheme().fieldPadding).width)};
        const float caret{GetOffsetOf(mEditor.GetCaret())};
        const float maxScroll{std::max(0.f, GetOffsetOf(mEditor.GetText().size()) - width)};
        mScroll = std::clamp(mScroll, std::max(0.f, caret - width), std::max(0.f, caret));
        mScroll = std::min(mScroll, maxScroll);
    }

    void TextInput::Apply(TextEditor::Result result)
    {
        if (result == TextEditor::Result::Ignored)
            return;

        mMask.clear();
        if (mEditor.IsPassword())
            for (size_t i{details::count_codepoints(mEditor.GetText())}; i > 0; --i)
                mMask += details::kPasswordDot;
        RevealCaret();
        InvalidatePaint();
        if (result != TextEditor::Result::Changed)
            return;

        // Copied because the handler may replace itself or the text.
        if (const auto onChange{mOnChange})
            onChange(std::string{mEditor.GetText()});
    }
}
