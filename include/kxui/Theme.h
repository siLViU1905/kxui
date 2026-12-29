#pragma once

#include "kxui/Geometry.h"

namespace kxui
{
    struct Theme
    {
        float fontSize{16.f};
        float buttonRadius{6.f};
        float fieldRadius{6.f};
        float focusRingWidth{2.f};
        float disabledOpacity{0.4f};
        // Seconds a control takes to react to hover, press and focus. Zero turns the animation off.
        float interactionDuration{0.12f};
        // Seconds the pointer has to rest on a widget before its tooltip shows.
        float tooltipDelay{0.5f};
        Edges buttonPadding{Edges::symmetric(16.f, 8.f)};
        Edges fieldPadding{Edges::symmetric(10.f, 8.f)};

        Color text{230, 232, 238};
        Color button{58, 64, 82};
        Color buttonHovered{74, 82, 106};
        Color buttonPressed{46, 51, 66};
        Color focusRing{104, 151, 255};
        Color accent{92, 140, 245};
        Color thumb{230, 232, 238};
        Color field{22, 24, 32};
        Color fieldBorder{66, 72, 92};
        Color popup{40, 44, 58};
        Color popupBorder{72, 79, 101};
        // Drawn over everything below a modal popup.
        Color backdrop{0, 0, 0, 140};
        Color placeholder{128, 136, 156};
        Color selection{92, 140, 245, 110};
    };
}
