#include "kxui/widgets/LinearLayout.h"

#include <algorithm>

namespace kxui
{
    LinearLayout::LinearLayout(Axis axis) : mAxis(axis),
                                           mAlign(Align::Start),
                                           mJustify(Justify::Start),
                                           mSpacing(0.f),
                                           mLayoutTransition(kInstant)
    {
    }

    void LinearLayout::SetSpacing(float spacing)
    {
        mSpacing = spacing;
        InvalidateLayout();
    }

    void LinearLayout::SetAlign(Align align)
    {
        mAlign = align;
        InvalidateLayout();
    }

    void LinearLayout::SetJustify(Justify justify)
    {
        mJustify = justify;
        InvalidateLayout();
    }

    void LinearLayout::SetLayoutTransition(const Transition& transition)
    {
        mLayoutTransition = transition;
    }

    Vec2 LinearLayout::MeasureContent(const LayoutContext& layout)
    {
        float main{GetTotalSpacing()};
        float cross{};
        for (const auto& child : GetChildren())
        {
            const Vec2 size{child->Measure(layout)};
            main += Main(size);
            cross = std::max(cross, Cross(size));
        }
        return Compose(main, cross) + GetPadding().Size();
    }

    void LinearLayout::ArrangeContent(const Rect& bounds)
    {
        const Rect  content{bounds.Inset(GetPadding())};
        const float availableCross{Cross(content.Size())};

        float used{GetTotalSpacing()};
        float totalGrow{};
        for (const auto& child : GetChildren())
        {
            used += Main(child->GetDesiredSize());
            totalGrow += child->GetGrow();
        }

        const float leftover{std::max(0.f, Main(content.Size()) - used)};
        float       position{};
        if (totalGrow <= 0.f && mJustify != Justify::Start)
            position = mJustify == Justify::Center ? leftover / 2.f : leftover;

        for (const auto& child : GetChildren())
        {
            const Vec2 desired{child->GetDesiredSize()};
            float      main{Main(desired)};
            if (totalGrow > 0.f)
                main += leftover * child->GetGrow() / totalGrow;

            const float cross{mAlign == Align::Stretch ? availableCross : Cross(desired)};
            float       crossOffset{};
            if (mAlign == Align::Center)
                crossOffset = (availableCross - cross) / 2.f;
            else if (mAlign == Align::End)
                crossOffset = availableCross - cross;

            const Vec2 origin{content.Position() + Compose(position, crossOffset)};
            const Vec2 size{Compose(main, cross)};
            // Compared relative to this container, so that moving the container itself does not count.
            const Vec2 previous{child->GetBounds().Position() - mPreviousOrigin};
            const Vec2 moved{previous - (origin - bounds.Position())};
            if (mLayoutTransition.duration > 0.f && child->IsArranged() && moved != Vec2{})
                child->SlideIn(moved + child->GetOffset(), mLayoutTransition);

            child->Arrange({origin.x, origin.y, size.x, size.y});
            position += main + mSpacing;
        }
        mPreviousOrigin = bounds.Position();
    }

    float LinearLayout::Main(Vec2 size) const
    {
        return mAxis == Axis::Horizontal ? size.x : size.y;
    }

    float LinearLayout::Cross(Vec2 size) const
    {
        return mAxis == Axis::Horizontal ? size.y : size.x;
    }

    Vec2 LinearLayout::Compose(float main, float cross) const
    {
        return mAxis == Axis::Horizontal ? Vec2{main, cross} : Vec2{cross, main};
    }

    float LinearLayout::GetTotalSpacing() const
    {
        const auto count{GetChildren().size()};
        return count > 1 ? mSpacing * static_cast<float>(count - 1) : 0.f;
    }
}
