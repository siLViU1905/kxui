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
        void         SetBackground(std::optional<Color> color, float radius = 0.f);

    protected:
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;

        std::vector<Widget*> GetVisibleChildren() const;

    private:
        std::vector<std::unique_ptr<Widget>> mChildren;
        Edges                                mPadding;
        std::optional<Color>                 mBackground;
        float                                mBackgroundRadius{};
    };
}
