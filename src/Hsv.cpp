#include "kxui/Hsv.h"

#include <algorithm>
#include <cmath>

namespace kxui
{
    Hsv to_hsv(Color color)
    {
        const float r{static_cast<float>(color.r) / 255.f};
        const float g{static_cast<float>(color.g) / 255.f};
        const float b{static_cast<float>(color.b) / 255.f};
        const float max{std::max({r, g, b})};
        const float delta{max - std::min({r, g, b})};
        if (delta <= 0.f)
            return {0.f, 0.f, max};

        float sector{};
        if (max == r)
            sector = (g - b) / delta;
        else if (max == g)
            sector = (b - r) / delta + 2.f;
        else
            sector = (r - g) / delta + 4.f;

        return {(sector < 0.f ? sector + 6.f : sector) / 6.f, delta / max, max};
    }

    Color to_color(const Hsv& hsv, uint8_t alpha)
    {
        const auto channel{[&hsv](float shift)
        {
            const float sector{std::fmod(shift + hsv.hue * 6.f, 6.f)};
            const float amount{std::clamp(std::min(sector, 4.f - sector), 0.f, 1.f)};
            const float result{hsv.value * (1.f - hsv.saturation * amount)};
            return static_cast<uint8_t>(std::lround(std::clamp(result, 0.f, 1.f) * 255.f));
        }};
        return {channel(5.f), channel(3.f), channel(1.f), alpha};
    }
}
