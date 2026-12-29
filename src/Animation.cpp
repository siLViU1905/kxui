#include "kxui/Animation.h"

namespace kxui
{
    float ease(Easing easing, float progress)
    {
        const float remaining{1.f - progress};
        switch (easing)
        {
            case Easing::Linear: return progress;
            case Easing::EaseIn: return progress * progress * progress;
            case Easing::EaseOut: return 1.f - remaining * remaining * remaining;
            case Easing::EaseInOut:
                return progress < 0.5f
                           ? 4.f * progress * progress * progress
                           : 1.f - 4.f * remaining * remaining * remaining;
        }
        return progress;
    }
}
