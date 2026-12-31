#include "kxui/TextEditor.h"

#include <algorithm>
#include <utility>

#include "InputKeys.h"
#include "Utf8.h"
#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr size_t kMaxUndoSteps{200};

        bool is_continuation(char byte)
        {
            return (static_cast<unsigned char>(byte) & 0xC0) == 0x80;
        }

        bool is_control(char32_t codepoint)
        {
            return codepoint < 0x20 || codepoint == 0x7F;
        }

        enum class CharacterClass : uint8_t
        {
            Space,
            Word,
            Punctuation
        };

        CharacterClass classify(char byte)
        {
            const auto value{static_cast<unsigned char>(byte)};
            if (value == ' ' || value == '\n' || value == '\t')
                return CharacterClass::Space;
            // Every byte of a non-ASCII character counts as part of a word.
            if (value >= 0x80 || value == '_' || (value >= '0' && value <= '9') || (value >= 'a' && value <= 'z') ||
                (value >= 'A' && value <= 'Z'))
                return CharacterClass::Word;
            return CharacterClass::Punctuation;
        }
    }

    TextEditor::TextEditor(std::string_view text, Mode mode) : mCaret(0),
                                                               mAnchor(0),
                                                               mMode(mode),
                                                               mLastEdit(EditKind::None),
                                                               mReadOnly(false),
                                                               mPassword(false)
    {
        SetText(text);
    }

    const std::string& TextEditor::GetText() const
    {
        return mText;
    }

    void TextEditor::SetText(std::string_view text)
    {
        mText = Sanitize(text);
        mCaret = mText.size();
        mAnchor = mCaret;
        mLastEdit = EditKind::None;
        mUndo.clear();
        mRedo.clear();
    }

    void TextEditor::SetReadOnly(bool readOnly)
    {
        mReadOnly = readOnly;
    }

    bool TextEditor::IsReadOnly() const
    {
        return mReadOnly;
    }

    void TextEditor::SetPassword(bool password)
    {
        mPassword = password;
    }

    bool TextEditor::IsPassword() const
    {
        return mPassword;
    }

    void TextEditor::SetMaxLength(std::optional<size_t> maxLength)
    {
        mMaxLength = maxLength;
    }

    void TextEditor::SetFilter(Filter filter)
    {
        mFilter = std::move(filter);
    }

    size_t TextEditor::GetCaret() const
    {
        return mCaret;
    }

    bool TextEditor::HasSelection() const
    {
        return mCaret != mAnchor;
    }

    size_t TextEditor::GetSelectionStart() const
    {
        return std::min(mCaret, mAnchor);
    }

    size_t TextEditor::GetSelectionEnd() const
    {
        return std::max(mCaret, mAnchor);
    }

    std::string_view TextEditor::GetSelectedText() const
    {
        return std::string_view{mText}.substr(GetSelectionStart(), GetSelectionEnd() - GetSelectionStart());
    }

    void TextEditor::MoveTo(size_t position, bool extendSelection)
    {
        mCaret = std::min(position, mText.size());
        if (!extendSelection)
            mAnchor = mCaret;
        mLastEdit = EditKind::None;
    }

    void TextEditor::SelectAll()
    {
        MoveTo(0, false);
        MoveTo(mText.size(), true);
    }

    void TextEditor::SelectWord(size_t position)
    {
        if (mText.empty())
            return;
        if (mPassword)
        {
            SelectAll();
            return;
        }

        size_t start{std::min(position, mText.size() - 1)};
        // At the end of a line the word before the line break is meant.
        if (mText[start] == '\n' && start > 0)
            --start;
        if (mText[start] == '\n')
        {
            MoveTo(position, false);
            return;
        }

        const auto wanted{details::classify(mText[start])};
        const auto belongs{[&](char byte) { return byte != '\n' && details::classify(byte) == wanted; }};
        size_t     end{start};
        while (start > 0 && belongs(mText[start - 1]))
            --start;
        while (end < mText.size() && belongs(mText[end]))
            ++end;
        MoveTo(start, false);
        MoveTo(end, true);
    }

    TextEditor::Result TextEditor::Insert(std::string_view text)
    {
        const auto clean{Restrict(Sanitize(text))};
        return clean.empty() ? Result::Ignored : Replace(clean, EditKind::Other);
    }

    TextEditor::Result TextEditor::HandleKey(const KeyPressed& event, Context& context)
    {
        switch (event.key)
        {
            case Key::Left: return Move(false, event.shortcut, event.shift);
            case Key::Right: return Move(true, event.shortcut, event.shift);
            case Key::Backspace: return Erase(false, event.shortcut);
            case Key::Delete: return Erase(true, event.shortcut);
            // With Alt as well it is AltGr, which types characters.
            default: return event.shortcut && !event.alt ? HandleShortcut(event, context) : Result::Ignored;
        }
    }

    TextEditor::Result TextEditor::HandleText(char32_t codepoint)
    {
        if (details::is_control(codepoint))
            return Result::Ignored;

        const auto text{Restrict(details::encode(codepoint))};
        if (text.empty())
            return Result::Ignored;
        // Starts a new undo step at every word.
        if (codepoint == U' ')
            mLastEdit = EditKind::None;
        return Replace(text, EditKind::Typing);
    }

    bool TextEditor::uses_key(const KeyPressed& event, bool readOnly)
    {
        if (readOnly)
        {
            const bool shortcut{event.shortcut && !event.alt && (event.key == Key::A || event.key == Key::C)};
            return shortcut || event.key == Key::Left || event.key == Key::Right;
        }

        switch (event.key)
        {
            case Key::Left:
            case Key::Right:
            case Key::Backspace:
            case Key::Delete: return true;
            case Key::A:
            case Key::C:
            case Key::V:
            case Key::X:
            case Key::Y:
            case Key::Z: return (event.shortcut && !event.alt) || details::types_text(event);
            default: return details::types_text(event);
        }
    }

    size_t TextEditor::GetNeighbor(size_t position, bool forward) const
    {
        if (forward)
        {
            if (position < mText.size())
                ++position;
            while (position < mText.size() && details::is_continuation(mText[position]))
                ++position;
            return position;
        }

        while (position > 0 && details::is_continuation(mText[--position]))
        {
        }
        return position;
    }

    size_t TextEditor::GetWordBoundary(size_t position, bool forward) const
    {
        if (mPassword)
            return forward ? mText.size() : 0;

        const auto atEnd{[&] { return forward ? position == mText.size() : position == 0; }};
        const auto next{[&] { return details::classify(mText[forward ? position : position - 1]); }};
        const auto step{[&] { position = forward ? position + 1 : position - 1; }};

        while (!atEnd() && next() == details::CharacterClass::Space)
            step();
        if (atEnd())
            return position;

        const auto word{next()};
        while (!atEnd() && next() == word)
            step();
        return position;
    }

    std::string TextEditor::Sanitize(std::string_view text) const
    {
        std::string result{text};
        std::erase(result, '\r');
        std::ranges::replace(result, '\t', ' ');
        if (mMode == Mode::SingleLine)
            std::ranges::replace(result, '\n', ' ');
        std::erase_if(result, [](char c) { return c != '\n' && details::is_control(static_cast<unsigned char>(c)); });
        return result;
    }

    std::string TextEditor::Restrict(std::string_view text) const
    {
        if (mReadOnly)
            return {};

        size_t available{text.size()};
        if (mMaxLength)
        {
            const size_t kept{details::count_codepoints(mText) - details::count_codepoints(GetSelectedText())};
            available = *mMaxLength - std::min(*mMaxLength, kept);
        }

        std::string result;
        while (!text.empty() && available > 0)
        {
            const auto rest{text};
            const auto codepoint{details::next_codepoint(text)};
            if (mFilter && !mFilter(codepoint))
                continue;

            result += rest.substr(0, rest.size() - text.size());
            --available;
        }
        return result;
    }

    TextEditor::Result TextEditor::Move(bool forward, bool byWord, bool extendSelection)
    {
        if (HasSelection() && !extendSelection)
            MoveTo(forward ? GetSelectionEnd() : GetSelectionStart(), false);
        else
            MoveTo(byWord ? GetWordBoundary(mCaret, forward) : GetNeighbor(mCaret, forward), extendSelection);
        return Result::Moved;
    }

    TextEditor::Result TextEditor::Erase(bool forward, bool byWord)
    {
        if (mReadOnly)
            return Result::Ignored;
        if (HasSelection())
            return Replace({}, EditKind::Other);

        const size_t target{byWord ? GetWordBoundary(mCaret, forward) : GetNeighbor(mCaret, forward)};
        if (target == mCaret)
            return Result::Ignored;

        // Saved first, because the undone state must not show the erased range as selected.
        if (mLastEdit != EditKind::Erasing)
            mUndo.push_back({mText, mCaret, mAnchor});
        mLastEdit = EditKind::Erasing;
        mAnchor = target;
        return Replace({}, EditKind::Erasing);
    }

    TextEditor::Result TextEditor::Replace(std::string_view text, EditKind kind)
    {
        if (kind != mLastEdit || kind == EditKind::Other || (HasSelection() && kind == EditKind::Typing))
            mUndo.push_back({mText, mCaret, mAnchor});
        if (mUndo.size() > details::kMaxUndoSteps)
            mUndo.erase(mUndo.begin());
        mRedo.clear();
        mLastEdit = kind;

        const size_t start{GetSelectionStart()};
        mText.replace(start, GetSelectionEnd() - start, text);
        mCaret = start + text.size();
        mAnchor = mCaret;
        return Result::Changed;
    }

    TextEditor::Result TextEditor::Restore(std::vector<Snapshot>& from, std::vector<Snapshot>& to)
    {
        if (mReadOnly || from.empty())
            return Result::Ignored;

        to.push_back({std::move(mText), mCaret, mAnchor});
        auto snapshot{std::move(from.back())};
        from.pop_back();
        mText = std::move(snapshot.text);
        mCaret = snapshot.caret;
        mAnchor = snapshot.anchor;
        mLastEdit = EditKind::None;
        return Result::Changed;
    }

    TextEditor::Result TextEditor::HandleShortcut(const KeyPressed& event, Context& context)
    {
        switch (event.key)
        {
            case Key::A:
                SelectAll();
                return Result::Moved;
            case Key::C:
            case Key::X:
                if (!HasSelection() || mPassword)
                    return Result::Ignored;
                context.WriteClipboard(std::string{GetSelectedText()});
                return event.key == Key::X && !mReadOnly ? Replace({}, EditKind::Other) : Result::Ignored;
            case Key::V: return Insert(context.ReadClipboard());
            case Key::Z: return event.shift ? Restore(mRedo, mUndo) : Restore(mUndo, mRedo);
            case Key::Y: return Restore(mRedo, mUndo);
            default: return Result::Ignored;
        }
    }
}
