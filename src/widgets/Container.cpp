#include "kxui/widgets/Container.h"

#include <algorithm>
#include <utility>

#include "kxui/Context.h"

namespace kxui
{
    void Container::PaintContent(Painter& painter) const
    {
        if (mShadow)
            painter.DrawShadow(GetBounds(), *mShadow, mBackgroundRadii);
        if (mBackground)
            painter.FillRect(GetBounds(), *mBackground, mBackgroundRadii);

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

    void Container::RemoveChild(Widget& child, const Transition& transition)
    {
        if (!GetContext() || child.GetParent() != this)
        {
            RemoveChild(child);
            return;
        }

        child.mLeaving = true;
        GetContext()->ReleaseInteraction(child);
        child.SetOpacity(0.f, transition);
        StartAnimating();
    }

    bool Container::AnimateContent(float deltaTime)
    {
        std::vector<Widget*> gone;
        bool                 leaving{};
        for (const auto& child : mChildren)
            if (child->mLeaving)
            {
                if (child->mOpacity.IsRunning())
                    leaving = true;
                else
                    gone.push_back(child.get());
            }

        for (const auto* child : gone)
            RemoveChild(*child);
        return leaving;
    }

    void Container::Clear()
    {
        for (auto& child : std::exchange(mChildren, {}))
            Retire(std::move(child));
        InvalidateLayout();
    }

    std::vector<Widget*> Container::GetVisibleChildren() const
    {
        std::vector<Widget*> result;
        for (const auto& child : GetChildren())
            if (child->IsVisible())
                result.push_back(child.get());
        return result;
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

    void Container::SetBackground(std::optional<Color> color, const CornerRadii& radii)
    {
        mBackground = color;
        mBackgroundRadii = radii;
        InvalidatePaint();
    }

    void Container::SetShadow(std::optional<Shadow> shadow)
    {
        mShadow = shadow;
        InvalidatePaint();
    }
}
