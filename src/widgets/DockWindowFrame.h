#pragma once

#include "kxui/widgets/Control.h"
#include "kxui/widgets/DockArea.h"

namespace kxui::details
{
    // Lies behind the panels of a floating window and handles moving and resizing it.
    class DockWindowFrame : public Control
    {
    public:
        static constexpr float kBorder{5.f};

        explicit DockWindowFrame(DockArea& area);

        CursorShape GetCursorShape() const override;
        bool        IsFocusable() const override;
        // True while the user moves or resizes the window.
        bool        IsHeld() const;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;
        void HandleInteractionChanged() override;
        void HandleHover(Vec2 position) override;

    private:
        struct Edges
        {
            bool left{};
            bool right{};
            bool bottom{};

            bool Any() const { return left || right || bottom; }
        };

        Edges             GetEdgesAt(Vec2 position) const;
        DockArea::Window* FindWindow() const;

        DockArea& mArea;
        Edges     mHoveredEdges;
        Edges     mPressedEdges;
        bool      mMoving;
        Vec2      mPressPosition;
        Rect      mPressRect;
    };
}
