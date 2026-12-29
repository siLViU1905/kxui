#include "kxui/widgets/Splitter.h"

#include <algorithm>

#include "SplitHandle.h"
#include "kxui/Context.h"

namespace kxui
{
    Splitter::Splitter(Direction direction, std::unique_ptr<Widget> first, std::unique_ptr<Widget> second)
        : mDirection(direction), mRatio(0.5f), mMinSize(60.f)
    {
        mChildren.push_back(std::move(first));
        mChildren.push_back(std::move(second));
        mChildren.push_back(std::make_unique<details::SplitHandle>(direction == Direction::Horizontal, [this](Vec2 position)
        {
            const auto& bounds{GetBounds()};
            const bool  horizontal{mDirection == Direction::Horizontal};
            const float available{(horizontal ? bounds.width : bounds.height) - details::SplitHandle::kThickness};
            const float offset{horizontal ? position.x - bounds.x : position.y - bounds.y};
            if (available > 0.f)
                SetRatio((offset - details::SplitHandle::kThickness / 2.f) / available);
        }));
        for (const auto& child : mChildren)
            Adopt(*child);
    }

    std::span<const std::unique_ptr<Widget>> Splitter::GetChildren() const
    {
        return mChildren;
    }

    float Splitter::GetRatio() const
    {
        return mRatio;
    }

    void Splitter::SetRatio(float ratio)
    {
        mRatio = std::clamp(ratio, 0.f, 1.f);
        InvalidateLayout();
    }

    void Splitter::SetMinSize(float size)
    {
        mMinSize = size;
        InvalidateLayout();
    }

    Vec2 Splitter::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        constexpr float kThickness{details::SplitHandle::kThickness};
        if (mDirection == Direction::Vertical)
        {
            const Vec2 first{mChildren[0]->Measure(layout, maxWidth)};
            const Vec2 second{mChildren[1]->Measure(layout, maxWidth)};
            return {std::max(first.x, second.x), first.y + second.y + kThickness};
        }

        const float available{std::max(0.f, maxWidth - kThickness)};
        const float firstWidth{GetFirstSize(available)};
        const Vec2  first{mChildren[0]->Measure(layout, firstWidth)};
        const Vec2  second{mChildren[1]->Measure(layout, available - firstWidth)};
        return {first.x + second.x + kThickness, std::max(first.y, second.y)};
    }

    void Splitter::ArrangeContent(const Rect& bounds)
    {
        constexpr float kThickness{details::SplitHandle::kThickness};
        const auto      layout{GetContext()->GetLayoutContext()};
        if (mDirection == Direction::Horizontal)
        {
            const float available{std::max(0.f, bounds.width - kThickness)};
            const float first{GetFirstSize(available)};
            // Measured again because the final width can differ from the one that was available.
            mChildren[0]->Measure(layout, first);
            mChildren[1]->Measure(layout, available - first);
            mChildren[0]->Arrange({bounds.x, bounds.y, first, bounds.height});
            mChildren[1]->Arrange({bounds.x + first + kThickness, bounds.y, available - first, bounds.height});
            mChildren[2]->Arrange({bounds.x + first, bounds.y, kThickness, bounds.height});
            return;
        }

        const float available{std::max(0.f, bounds.height - kThickness)};
        const float first{GetFirstSize(available)};
        mChildren[0]->Arrange({bounds.x, bounds.y, bounds.width, first});
        mChildren[1]->Arrange({bounds.x, bounds.y + first + kThickness, bounds.width, available - first});
        mChildren[2]->Arrange({bounds.x, bounds.y + first, bounds.width, kThickness});
    }

    void Splitter::PaintContent(Painter& painter) const
    {
        for (const auto& child : mChildren)
        {
            painter.PushClip(child->GetBounds());
            child->Paint(painter);
            painter.PopClip();
        }
    }

    float Splitter::GetFirstSize(float available) const
    {
        const float min{std::min(mMinSize, available / 2.f)};
        return std::clamp(available * mRatio, min, available - min);
    }
}
