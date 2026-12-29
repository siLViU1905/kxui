#include "kxui/Hsv.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>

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

    std::string to_hex(Color color, bool withAlpha)
    {
        auto result{std::format("#{:02X}{:02X}{:02X}", color.r, color.g, color.b)};
        if (withAlpha)
            result += std::format("{:02X}", color.a);
        return result;
    }

    std::optional<Color> parse_hex(std::string_view text)
    {
        if (text.starts_with('#'))
            text.remove_prefix(1);

        uint32_t   value{};
        const auto [end, error]{std::from_chars(text.data(), text.data() + text.size(), value, 16)};
        if (error != std::errc{} || end != text.data() + text.size())
            return std::nullopt;

        const auto byte{[value](int shift) { return static_cast<uint8_t>(value >> shift); }};
        const auto digit{[value](int shift) { return static_cast<uint8_t>((value >> shift & 0xF) * 0x11); }};
        switch (text.size())
        {
            case 3: return Color{digit(8), digit(4), digit(0)};
            case 6: return Color{byte(16), byte(8), byte(0)};
            case 8: return Color{byte(24), byte(16), byte(8), byte(0)};
            default: return std::nullopt;
        }
    }
}
