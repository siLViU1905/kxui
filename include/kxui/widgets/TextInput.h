#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "kxui/widgets/Control.h"

namespace kxui
{
    // A single line of editable UTF-8 text.
    class TextInput : public Control
    {
    public:
        using OnChange = std::function<void(const std::string&)>;
        using OnSubmit = std::function<void(const std::string&)>;

        explicit TextInput(std::string text);

        CursorShape GetCursorShape() const override;

        const std::string& GetText() const;
        // Moves the caret to the end. Does not call OnChange.
        void               SetText(std::string text);
        void               SetPlaceholder(std::string placeholder);
        void               SetWidth(float width);
        // Called after every edit made by the user.
        void               SetOnChange(OnChange onChange);
        // Called when the user presses Enter.
        void               SetOnSubmit(OnSubmit onSubmit);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandleKey(const KeyPressed& event) override;
        void HandleText(char32_t codepoint) override;
        bool ShowsFocus() const override;

    private:
        bool             HasSelection() const;
        size_t           GetSelectionStart() const;
        size_t           GetSelectionEnd() const;
        std::string_view GetSelectedText() const;
        size_t           GetPreviousPosition(size_t position) const;
        size_t           GetNextPosition(size_t position) const;
        size_t           GetPositionAt(float x) const;
        float            GetOffsetOf(size_t position) const;

        void MoveCaret(size_t position, bool keepAnchor);
        void HandleArrow(bool forward, bool extendSelection);
        void Erase(bool forward);
        void Insert(std::string_view text);
        void ReplaceSelection(std::string_view text);
        void HandleShortcut(Key key);
        void RevealCaret();
        void Submit();

        std::string mText;
        std::string mPlaceholder;
        // Byte offsets on codepoint boundaries. The selection lies between them.
        size_t      mCaret;
        size_t      mAnchor;
        float       mScroll;
        float       mWidth;
        OnChange    mOnChange;
        OnSubmit    mOnSubmit;
    };
}
