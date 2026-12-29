#pragma once

#include <string>
#include <vector>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    // A title that shows or hides the content below it.
    class Collapsible : public Widget
    {
    public:
        Collapsible(std::string title, std::unique_ptr<Widget> content);

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        bool IsExpanded() const;
        void SetExpanded(bool expanded);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;

    private:
        // The header, then the content.
        std::vector<std::unique_ptr<Widget>> mChildren;
        Animated<float>                      mAmount;
    };
}
