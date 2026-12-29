#pragma once

#include <functional>
#include <string>

#include "kxui/TextEditor.h"
#include "kxui/widgets/Control.h"

namespace kxui
{
    // A single line of editable text.
    class TextInput : public Control
    {
    public:
        using OnChange = std::function<void(const std::string&)>;
        using OnSubmit = std::function<void(const std::string&)>;

        explicit TextInput(std::string text);

        CursorShape GetCursorShape() const override;
        bool        AcceptsText() const override;

        const std::string& GetText() const;
        // Moves the caret to the end. Does not call OnChange.
        void               SetText(std::string text);
        void               SelectAll();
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
        bool HandlesDragging() const override;
        bool HandleKey(const KeyPressed& event) override;
        void HandleText(char32_t codepoint) override;
        bool ShowsFocus() const override;

        void PaintField(Painter& painter) const;

    private:
        size_t GetPositionAt(float x) const;
        float  GetOffsetOf(size_t position) const;
        void   RevealCaret();
        void   Apply(TextEditor::Result result);

        TextEditor  mEditor;
        std::string mPlaceholder;
        float       mScroll;
        float       mWidth;
        OnChange    mOnChange;
        OnSubmit    mOnSubmit;
    };
}
