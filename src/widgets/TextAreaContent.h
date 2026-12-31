#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "kxui/TextEditor.h"
#include "kxui/widgets/Control.h"

namespace kxui::details
{
    class TextAreaContent : public Control
    {
    public:
        using OnChange = std::function<void(const std::string&)>;

        explicit TextAreaContent(std::string text);

        CursorShape GetCursorShape() const override;
        bool        AcceptsText() const override;

        const std::string& GetText() const;
        void               SetText(std::string_view text);
        void               SetPlaceholder(std::string placeholder);
        void               SetReadOnly(bool readOnly);
        bool               IsReadOnly() const;
        void               SetMaxLength(std::optional<size_t> maxLength);
        void               SetOnChange(OnChange onChange);

        void          PaintFrame(Painter& painter, const Rect& bounds) const;
        // The state of the content for the frame around it, without the functions.
        TextAreaState GetFrameState(const Rect& bounds) const;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void HandleLayoutFinished() override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;
        bool HandleKey(const KeyPressed& event) override;
        void HandleText(char32_t codepoint) override;
        bool ShowsFocus() const override;

    private:
        // Byte range without the line break.
        struct Line
        {
            size_t start{};
            size_t end{};
        };

        size_t           FindLine(size_t position) const;
        std::string_view GetLineText(const Line& line) const;
        // Relative to the top left corner of the widget.
        Vec2             GetCaretOffset() const;
        size_t           GetPositionAt(Vec2 offset) const;
        void             MoveVertically(int lines, bool extendSelection);
        void             Apply(TextEditor::Result result);

        TextEditor        mEditor;
        std::vector<Line> mLines;
        std::string       mPlaceholder;
        // Wrapped, and empty unless it is shown.
        std::string       mPlaceholderLines;
        float             mLineHeight;
        OnChange          mOnChange;
    };
}
