#pragma once

#include "kxui/PaintState.h"
#include "kxui/widgets/Widget.h"

namespace kxui
{
    // Base of the widgets that react to the user. Animates between their hover, press and focus states.
    class Control : public Widget
    {
    public:
        bool IsInteractive() const override;

    protected:
        bool AnimateContent(float deltaTime) override;
        void HandleInteractionChanged() override;

        // Each goes from 0 to 1 as the state becomes active.
        float GetHoverAmount() const;
        float GetPressAmount() const;
        float GetFocusAmount() const;

        // Everything but paintDefault.
        void         FillState(ControlState& state) const;

        virtual bool ShowsFocus() const;
        void         PaintFocusRing(Painter& painter, const Rect& rect, float radius) const;

    private:
        Animated<float> mHover{0.f};
        Animated<float> mPress{0.f};
        Animated<float> mFocus{0.f};
    };
}
