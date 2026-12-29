#pragma once

#include <functional>
#include <string>
#include <vector>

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

        explicit TextArea(std::string text);

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        const std::string& GetText() const;
        // Moves the caret to the end. Does not call OnChange.
        void               SetText(std::string text);
        void               SetSize(Vec2 size);
        // Called after every edit made by the user.
        void               SetOnChange(OnChange onChange);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;

    private:
        // Holds the scroll view, which in turn holds the content.
        std::vector<std::unique_ptr<Widget>> mChildren;
        details::TextAreaContent*            mContent;
        Vec2                                 mSize;
    };
}
