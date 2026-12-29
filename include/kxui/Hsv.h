#pragma once

#include "kxui/Geometry.h"

namespace kxui
{
    // Every component is in [0, 1].
    struct Hsv
    {
        float hue{};
        float saturation{};
        float value{};
    };

    Hsv   to_hsv(Color color);
    Color to_color(const Hsv& hsv, uint8_t alpha = 255);
}
