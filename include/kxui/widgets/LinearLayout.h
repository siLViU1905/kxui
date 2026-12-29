#pragma once

#include "kxui/widgets/Container.h"

namespace kxui
{
    enum class Align : uint8_t
    {
        Start,
        Center,
        End,
        Stretch
    };

    enum class Justify : uint8_t
    {
        Start,
        Center,
        End
    };

    class LinearLayout : public Container
    {
    public:
        void SetSpacing(float spacing);
        void SetMinWidth(float width);
        // Placement across the layout direction.
        void SetAlign(Align align);
        // Placement along the layout direction. Has no effect while a child grows.
        void SetJustify(Justify justify);
        // Makes children glide to their new place and size when the layout inside this container changes.
        void SetLayoutTransition(const Transition& transition);

    protected:
        enum class Axis : uint8_t
        {
            Horizontal,
            Vertical
        };

        explicit LinearLayout(Axis axis);

        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        bool AnimateContent(float deltaTime) override;

    private:
        struct Placement
        {
            Widget*        widget{};
            // Relative to the container, so that moving the container itself does not animate.
            Animated<Rect> rect;
        };

        Placement Place(Widget& child, const Rect& target) const;
        void      ApplyPlacements();

        std::vector<Widget*> GetVisibleChildren() const;

        void  MeasureRowChildren(const LayoutContext& layout, float maxWidth, std::span<Widget* const> children);
        float Main(Vec2 size) const;
        float Cross(Vec2 size) const;
        Vec2  Compose(float main, float cross) const;
        float GetTotalSpacing(size_t count) const;

        Axis                   mAxis;
        Align                  mAlign;
        Justify                mJustify;
        float                  mSpacing;
        float                  mMinWidth;
        Transition             mLayoutTransition;
        std::vector<Placement> mPlacements;
    };

    class Row : public LinearLayout
    {
    public:
        Row() : LinearLayout(Axis::Horizontal) {}
    };

    class Column : public LinearLayout
    {
    public:
        Column() : LinearLayout(Axis::Vertical) {}
    };
}
