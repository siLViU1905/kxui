#include "kxui/widgets/LinearLayout.h"

#include <algorithm>
#include <utility>

namespace kxui
{
    LinearLayout::LinearLayout(Axis axis) : mAxis(axis),
                                           mAlign(Align::Start),
                                           mJustify(Justify::Start),
                                           mSpacing(0.f),
                                           mMinWidth(0.f),
                                           mLayoutTransition(kInstant)
    {
    }

    void LinearLayout::SetSpacing(float spacing)
    {
        mSpacing = spacing;
        InvalidateLayout();
    }

    void LinearLayout::SetMinWidth(float width)
    {
        mMinWidth = width;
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

    Vec2 LinearLayout::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto  children{GetVisibleChildren()};
        const float contentWidth{maxWidth - GetPadding().Size().x};
        if (mAxis == Axis::Horizontal)
            MeasureRowChildren(layout, contentWidth, children);
        else
            for (auto* child : children)
                child->Measure(layout, contentWidth);

        float main{GetTotalSpacing(children.size())};
        float cross{};
        for (auto* child : children)
        {
            const Vec2 size{child->GetDesiredSize()};
            main += Main(size);
            cross = std::max(cross, Cross(size));
        }
        const Vec2 size{Compose(main, cross) + GetPadding().Size()};
        return {std::max(size.x, std::min(mMinWidth, maxWidth)), size.y};
    }

    void LinearLayout::MeasureRowChildren(const LayoutContext& layout, float maxWidth,
                                          std::span<Widget* const> children)
    {
        float remaining{maxWidth - GetTotalSpacing(children.size())};
        float totalGrow{};
        for (auto* child : children)
        {
            totalGrow += child->GetGrow();
            if (child->GetGrow() <= 0.f)
                remaining -= child->Measure(layout, remaining).x;
        }
        if (totalGrow <= 0.f)
            return;

        float wanted{};
        for (auto* child : children)
            if (child->GetGrow() > 0.f)
                wanted += child->Measure(layout, remaining).x;
        if (wanted <= remaining)
            return;

        // Growing children will be shrunk, so their text has to wrap at the width they end up with.
        for (auto* child : children)
            if (child->GetGrow() > 0.f)
                child->Measure(layout, child->GetDesiredSize().x + (remaining - wanted) * child->GetGrow() / totalGrow);
    }

    void LinearLayout::ArrangeContent(const Rect& bounds)
    {
        const auto  children{GetVisibleChildren()};
        const Rect  content{Rect{0.f, 0.f, bounds.width, bounds.height}.Inset(GetPadding())};
        const float availableCross{Cross(content.Size())};

        float used{GetTotalSpacing(children.size())};
        float totalGrow{};
        for (auto* child : children)
        {
            used += Main(child->GetDesiredSize());
            totalGrow += child->GetGrow();
        }

        const float leftover{Main(content.Size()) - used};
        float       position{};
        if (totalGrow <= 0.f && mJustify != Justify::Start)
            position = std::max(0.f, mJustify == Justify::Center ? leftover / 2.f : leftover);

        std::vector<Placement> placements;
        for (auto* child : children)
        {
            const Vec2 desired{child->GetDesiredSize()};
            float      main{Main(desired)};
            if (totalGrow > 0.f)
                main = std::max(0.f, main + leftover * child->GetGrow() / totalGrow);

            const float cross{mAlign == Align::Stretch ? availableCross : Cross(desired)};
            float       crossOffset{};
            if (mAlign == Align::Center)
                crossOffset = (availableCross - cross) / 2.f;
            else if (mAlign == Align::End)
                crossOffset = availableCross - cross;

            const Vec2 origin{content.Position() + Compose(position, crossOffset)};
            const Vec2 size{Compose(main, cross)};
            placements.push_back(Place(*child, {origin.x, origin.y, size.x, size.y}));
            position += main + mSpacing;
        }

        mPlacements = std::move(placements);
        ApplyPlacements();
        if (std::ranges::any_of(mPlacements, [](const auto& placement) { return placement.rect.IsRunning(); }))
            StartAnimating();
    }

    bool LinearLayout::AnimateContent(float deltaTime)
    {
        bool running{Container::AnimateContent(deltaTime)};
        bool moved{};
        for (auto& [widget, rect] : mPlacements)
        {
            moved |= rect.IsRunning();
            rect.Advance(deltaTime);
            running |= rect.IsRunning();
        }
        if (moved)
            ApplyPlacements();
        return running;
    }

    LinearLayout::Placement LinearLayout::Place(Widget& child, const Rect& target) const
    {
        const auto previous{std::ranges::find(mPlacements, &child, &Placement::widget)};
        // A new widget can reuse the address of a destroyed one, but it has never been arranged.
        if (previous == mPlacements.end() || !child.IsArranged())
            return {&child, Animated{target}};

        auto placement{*previous};
        if (placement.rect.GetTarget() != target)
            placement.rect.AnimateTo(target, mLayoutTransition);
        return placement;
    }

    void LinearLayout::ApplyPlacements()
    {
        const Vec2 origin{GetBounds().Position()};
        for (const auto& [widget, rect] : mPlacements)
        {
            const auto& local{rect.Get()};
            widget->Arrange({origin.x + local.x, origin.y + local.y, local.width, local.height});
        }
    }

    std::vector<Widget*> LinearLayout::GetVisibleChildren() const
    {
        std::vector<Widget*> result;
        for (const auto& child : GetChildren())
            if (child->IsVisible())
                result.push_back(child.get());
        return result;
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

    float LinearLayout::GetTotalSpacing(size_t count) const
    {
        return count > 1 ? mSpacing * static_cast<float>(count - 1) : 0.f;
    }
}
