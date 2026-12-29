#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kxui::details
{
    inline uint32_t to_pixel_size(float fontSize, float scale)
    {
        return static_cast<uint32_t>(std::max(1.f, std::round(fontSize * scale)));
    }
}
