#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "kxui/PaintState.h"
#include "kxui/widgets/Widget.h"

namespace kxui
{
    class ScrollView;

    namespace details
    {
        class TextAreaContent;
    }

    // Editable text with several lines. It wraps at the width of the widget and scrolls vertically.
    class TextArea : public Widget
    {
    public:
        using OnChange = std::function<void(const std::string&)>;
        using PaintFunction = std::function<void(Painter&, const TextAreaState&)>;

        explicit TextArea(std::string text);

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        const std::string& GetText() const;
        // Moves the caret to the end. Does not call OnChange.
        void               SetText(std::string text);
        void               SetSize(Vec2 size);
        // Shown while the text is empty.
        void               SetPlaceholder(std::string placeholder);
        // The user can still select and copy the text.
        void               SetReadOnly(bool readOnly);
        bool               IsReadOnly() const;
        // In characters, including line breaks. Limits what the user types and pastes, but not SetText.
        void               SetMaxLength(std::optional<size_t> maxLength);
        // Called after every edit made by the user.
        void               SetOnChange(OnChange onChange);
        // Draws the field instead of its usual look. An empty function brings that back.
        void               SetPaintFunction(PaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;

    private:
        // Holds the scroll view, which in turn holds the content.
        std::vector<std::unique_ptr<Widget>> mChildren;
        details::TextAreaContent*            mContent;
        Vec2                                 mSize;
        PaintFunction                        mPaint;
    };
}
