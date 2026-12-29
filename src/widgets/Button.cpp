#include "kxui/widgets/Button.h"

#include <cmath>

#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        Color mix(Color from, Color to, float amount)
        {
            const auto channel{[amount](uint8_t a, uint8_t b)
            {
                return static_cast<uint8_t>(std::lround(std::lerp(static_cast<float>(a), static_cast<float>(b), amount)));
            }};
            return {channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), channel(from.a, to.a)};
        }
    }

    Button::Button(std::string text) : mText(std::move(text))
    {
    }

    void Button::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};

        if (const float focus{mFocus.Get()}; focus > 0.f)
        {
            const float width{theme.focusRingWidth * focus};
            painter.FillRect(bounds.Inset(Edges::all(-width)), theme.focusRing, theme.buttonRadius + width);
        }

        const Color hovered{details::mix(theme.button, theme.buttonHovered, mHover.Get())};
        const Color background{details::mix(hovered, theme.buttonPressed, mPress.Get())};

        painter.FillRect(bounds, background, theme.buttonRadius);
        painter.DrawString(bounds.Position() + (bounds.Size() - mTextSize) * 0.5f, mText, theme.fontSize, theme.text);
    }

    bool Button::AnimateContent(float deltaTime)
    {
        bool running{};
        for (auto* state : {&mHover, &mPress, &mFocus})
        {
            state->Advance(deltaTime);
            running |= state->IsRunning();
        }
        return running;
    }

    void Button::HandleInteractionChanged()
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
        update(mFocus, HasVisibleFocus());
        StartAnimating();
    }

    void Button::Activate()
    {
        if (!mOnClick)
            return;

        // The handler may replace itself through SetOnClick.
        const auto onClick{mOnClick};
        onClick();
    }

    bool Button::IsInteractive() const
    {
        return true;
    }

    const std::string& Button::GetText() const
    {
        return mText;
    }

    void Button::SetText(std::string text)
    {
        if (mText == text)
            return;

        mText = std::move(text);
        InvalidateLayout();
    }

    void Button::SetOnClick(OnClick onClick)
    {
        mOnClick = std::move(onClick);
    }

    Vec2 Button::MeasureContent(const LayoutContext& layout)
    {
        const auto& theme{layout.GetTheme()};
        mTextSize = layout.MeasureText(mText, theme.fontSize);
        return mTextSize + theme.buttonPadding.Size();
    }
}
