#pragma once

#include <cstdint>

#include "kxui/Geometry.h"

namespace kxui
{
    enum class Easing : uint8_t
    {
        Linear,
        EaseIn,
        EaseOut,
        EaseInOut
    };

    // Times are in seconds.
    struct Transition
    {
        float  duration{0.2f};
        Easing easing{Easing::EaseOut};
        float  delay{};
    };

    inline constexpr Transition kInstant{.duration = 0.f};

    // Maps linear progress in [0, 1] to eased progress.
    float ease(Easing easing, float progress);

    template<typename T>
    class Animated
    {
    public:
        explicit Animated(T value) : mFrom(value), mTo(value), mValue(value)
        {
        }

        const T& Get() const { return mValue; }
        const T& GetTarget() const { return mTo; }
        bool     IsRunning() const { return mRunning; }

        void AnimateTo(T target, const Transition& transition)
        {
            Animate(mValue, target, transition);
        }

        void Animate(T from, T target, const Transition& transition)
        {
            mFrom = from;
            mTo = target;
            mTransition = transition;
            mElapsed = -transition.delay;
            mRunning = transition.duration > 0.f || transition.delay > 0.f;
            mValue = mRunning ? from : target;
        }

        void Advance(float deltaTime)
        {
            if (!mRunning)
                return;

            mElapsed += deltaTime;
            if (mElapsed >= mTransition.duration)
            {
                mRunning = false;
                mValue = mTo;
            }
            else if (mElapsed > 0.f)
                mValue = mFrom + (mTo - mFrom) * ease(mTransition.easing, mElapsed / mTransition.duration);
        }

    private:
        T          mFrom;
        T          mTo;
        T          mValue;
        Transition mTransition;
        float      mElapsed{};
        bool       mRunning{};
    };
}
