#pragma once

#include <optional>
#include <vector>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    class Container : public Widget
    {
    public:
        bool IsOpaque() const override;

        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        // Removed children stay alive until the current Context::Update ends, so a widget may remove itself
        // from its own callback.
        void AddChild(std::unique_ptr<Widget> child);
        void RemoveChild(const Widget& child);
        // Fades the child out first. Until it is gone it keeps its space but receives no input.
        void RemoveChild(Widget& child, const Transition& transition);
        void Clear();

        const Edges& GetPadding() const;
        void         SetPadding(const Edges& padding);
        void         SetBackground(std::optional<Color> color, const CornerRadii& radii = {});
        // Drawn below the background, with the same corners. It reaches out of the container, so an ancestor that clips its
        // content also cuts off the shadow.
        void         SetShadow(std::optional<Shadow> shadow);

    protected:
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;

        std::vector<Widget*> GetVisibleChildren() const;

    private:
        std::vector<std::unique_ptr<Widget>> mChildren;
        Edges                                mPadding;
        std::optional<Color>                 mBackground;
        CornerRadii                          mBackgroundRadii;
        std::optional<Shadow>                mShadow;
    };
}
