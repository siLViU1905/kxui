#pragma once

#include <optional>
#include <string>
#include <string_view>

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

    std::string          to_hex(Color color, bool withAlpha);
    // Accepts RGB, RRGGBB and RRGGBBAA with or without a leading #.
    std::optional<Color> parse_hex(std::string_view text);
}
