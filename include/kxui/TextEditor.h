#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "kxui/Input.h"

namespace kxui
{
    class Context;

    // Text with a caret, a selection and an undo history. Positions are byte offsets on codepoint boundaries.
    class TextEditor
    {
    public:
        enum class Mode : uint8_t
        {
            SingleLine,
            MultiLine
        };

        enum class Result : uint8_t
        {
            Ignored,
            Moved,
            Changed
        };

        using Filter = std::function<bool(char32_t)>;

        TextEditor(std::string_view text, Mode mode);

        const std::string& GetText() const;
        // Moves the caret to the end and clears the history.
        void               SetText(std::string_view text);

        // The text can still be selected and copied, but only SetText changes it.
        void SetReadOnly(bool readOnly);
        bool IsReadOnly() const;
        // Keeps the text out of the clipboard and does not reveal where its words are.
        void SetPassword(bool password);
        bool IsPassword() const;
        // In characters. Like the filter, it limits what is inserted, but not SetText.
        void SetMaxLength(std::optional<size_t> maxLength);
        // Returns whether a character may be inserted. An empty function allows all of them.
        void SetFilter(Filter filter);

        size_t           GetCaret() const;
        bool             HasSelection() const;
        size_t           GetSelectionStart() const;
        size_t           GetSelectionEnd() const;
        std::string_view GetSelectedText() const;

        void MoveTo(size_t position, bool extendSelection);
        void SelectAll();
        void SelectWord(size_t position);

        // Replaces the selection.
        Result Insert(std::string_view text);
        // Handles left, right, erasing, the clipboard and the history. With the shortcut key held, movement and
        // erasing work on whole words.
        Result HandleKey(const KeyPressed& event, Context& context);
        Result HandleText(char32_t codepoint);
        // Whether HandleKey has a use for the key, or HandleText for the character that it types.
        static bool uses_key(const KeyPressed& event, bool readOnly = false);

    private:
        enum class EditKind : uint8_t
        {
            None,
            Typing,
            Erasing,
            Other
        };

        struct Snapshot
        {
            std::string text;
            size_t      caret{};
            size_t      anchor{};
        };

        size_t      GetNeighbor(size_t position, bool forward) const;
        size_t      GetWordBoundary(size_t position, bool forward) const;
        std::string Sanitize(std::string_view text) const;
        // The part of the text that may replace the selection.
        std::string Restrict(std::string_view text) const;

        Result Move(bool forward, bool byWord, bool extendSelection);
        Result Erase(bool forward, bool byWord);
        Result Replace(std::string_view text, EditKind kind);
        Result Restore(std::vector<Snapshot>& from, std::vector<Snapshot>& to);
        Result HandleShortcut(const KeyPressed& event, Context& context);

        std::string           mText;
        size_t                mCaret;
        size_t                mAnchor;
        Mode                  mMode;
        // Edits of the same kind in a row are undone together.
        EditKind              mLastEdit;
        bool                  mReadOnly;
        bool                  mPassword;
        std::optional<size_t> mMaxLength;
        Filter                mFilter;
        std::vector<Snapshot> mUndo;
        std::vector<Snapshot> mRedo;
    };
}
