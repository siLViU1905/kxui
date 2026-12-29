#pragma once

#include "kxui/Geometry.h"

namespace kxui
{
    struct Theme
    {
        float fontSize{16.f};
        float buttonRadius{6.f};
        float focusRingWidth{2.f};
        // Seconds a button takes to react to hover, press and focus. Zero turns the animation off.
        float interactionDuration{0.12f};
        Edges buttonPadding{Edges::symmetric(16.f, 8.f)};

        Color text{230, 232, 238};
        Color button{58, 64, 82};
        Color buttonHovered{74, 82, 106};
        Color buttonPressed{46, 51, 66};
        Color focusRing{104, 151, 255};
    };
}
