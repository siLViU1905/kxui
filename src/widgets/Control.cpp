#include "kxui/widgets/Control.h"

#include "kxui/Context.h"

namespace kxui
{
    bool Control::IsInteractive() const
    {
        return true;
    }

    bool Control::AnimateContent(float deltaTime)
    {
        bool running{};
        for (auto* state : {&mHover, &mPress, &mFocus})
        {
            state->Advance(deltaTime);
            running |= state->IsRunning();
        }
        return running;
    }

    void Control::HandleInteractionChanged()
    {
        const Transition transition{.duration = GetContext()->GetTheme().interactionDuration};
        const auto       update{[&transition](Animated<float>& state, bool active)
        {
            const float target{active ? 1.f : 0.f};
            if (state.GetTarget() != target)
                state.AnimateTo(target, transition);
        }};
        update(mHover, IsHovered());
        update(mPress, IsHovered() && IsPressed());
        update(mFocus, ShowsFocus());
        StartAnimating();
    }

    float Control::GetHoverAmount() const
    {
        return mHover.Get();
    }

    float Control::GetPressAmount() const
    {
        return mPress.Get();
    }

    float Control::GetFocusAmount() const
    {
        return mFocus.Get();
    }

    bool Control::ShowsFocus() const
    {
        return HasVisibleFocus();
    }

    void Control::PaintFocusRing(Painter& painter, const Rect& rect, float radius) const
    {
        if (mFocus.Get() <= 0.f)
            return;

        const auto& theme{painter.GetTheme()};
        const float width{theme.focusRingWidth * mFocus.Get()};
        painter.FillRect(rect.Inset(Edges::all(-width)), theme.focusRing, radius + width);
    }
}
