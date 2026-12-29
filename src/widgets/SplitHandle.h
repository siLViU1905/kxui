#pragma once

#include <functional>

#include "kxui/widgets/Control.h"

namespace kxui::details
{
    // The bar between two resizable areas, used by Splitter and DockArea.
    class SplitHandle : public Control
    {
    public:
        static constexpr float kThickness{6.f};

        using OnDrag = std::function<void(Vec2)>;

        // A vertical handle separates areas that are side by side.
        SplitHandle(bool vertical, OnDrag onDrag);

        CursorShape GetCursorShape() const override;
        bool        IsFocusable() const override;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;

    private:
        bool   mVertical;
        OnDrag mOnDrag;
    };
}
