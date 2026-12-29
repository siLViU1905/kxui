#pragma once

#include <functional>
#include <string>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    class Button : public Widget
    {
    public:
        using OnClick = std::function<void()>;

        explicit Button(std::string text);

        void Activate() override;
        bool IsInteractive() const override;

        const std::string& GetText() const;
        void               SetText(std::string text);
        void               SetOnClick(OnClick onClick);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout) override;
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;
        void HandleInteractionChanged() override;

    private:
        std::string     mText;
        Vec2            mTextSize;
        OnClick         mOnClick;
        // Each goes from 0 to 1 as the state becomes active.
        Animated<float> mHover{0.f};
        Animated<float> mPress{0.f};
        Animated<float> mFocus{0.f};
    };
}
