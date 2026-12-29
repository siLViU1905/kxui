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
        // Placement across the layout direction.
        void SetAlign(Align align);
        // Placement along the layout direction. Has no effect while a child grows.
        void SetJustify(Justify justify);
        // Makes children glide when layout moves them within this container.
        void SetLayoutTransition(const Transition& transition);

    protected:
        enum class Axis : uint8_t
        {
            Horizontal,
            Vertical
        };

        explicit LinearLayout(Axis axis);

        Vec2 MeasureContent(const LayoutContext& layout) override;
        void ArrangeContent(const Rect& bounds) override;

    private:
        float Main(Vec2 size) const;
        float Cross(Vec2 size) const;
        Vec2  Compose(float main, float cross) const;
        float GetTotalSpacing() const;

        Axis       mAxis;
        Align      mAlign;
        Justify    mJustify;
        float      mSpacing;
        Transition mLayoutTransition;
        Vec2       mPreviousOrigin;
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
