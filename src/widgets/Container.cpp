#include "kxui/widgets/Container.h"

#include <algorithm>
#include <utility>

namespace kxui
{
    void Container::PaintContent(Painter& painter) const
    {
        if (mBackground)
            painter.FillRect(GetBounds(), *mBackground, mBackgroundRadius);

        for (const auto& child : mChildren)
            child->Paint(painter);
    }

    bool Container::IsOpaque() const
    {
        return mBackground.has_value();
    }

    std::span<const std::unique_ptr<Widget>> Container::GetChildren() const
    {
        return mChildren;
    }

    void Container::AddChild(std::unique_ptr<Widget> child)
    {
        if (!child)
            return;

        Adopt(*child);
        mChildren.push_back(std::move(child));
    }

    void Container::RemoveChild(const Widget& child)
    {
        const auto found{std::ranges::find(mChildren, &child, &std::unique_ptr<Widget>::get)};
        if (found == mChildren.end())
            return;

        auto removed{std::move(*found)};
        mChildren.erase(found);
        Retire(std::move(removed));
        InvalidateLayout();
    }

    void Container::Clear()
    {
        for (auto& child : std::exchange(mChildren, {}))
            Retire(std::move(child));
        InvalidateLayout();
    }

    const Edges& Container::GetPadding() const
    {
        return mPadding;
    }

    void Container::SetPadding(const Edges& padding)
    {
        mPadding = padding;
        InvalidateLayout();
    }

    void Container::SetBackground(std::optional<Color> color, float radius)
    {
        mBackground = color;
        mBackgroundRadius = radius;
        InvalidatePaint();
    }
}
