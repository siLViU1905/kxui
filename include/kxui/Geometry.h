#pragma once

#include <cstdint>

namespace kxui
{
    struct Vec2
    {
        float x{};
        float y{};

        constexpr Vec2 operator+(Vec2 other) const { return {x + other.x, y + other.y}; }
        constexpr Vec2 operator-(Vec2 other) const { return {x - other.x, y - other.y}; }
        constexpr Vec2 operator*(float factor) const { return {x * factor, y * factor}; }
        constexpr bool operator==(const Vec2&) const = default;
    };

    struct Edges
    {
        float left{};
        float top{};
        float right{};
        float bottom{};

        static constexpr Edges all(float value) { return {value, value, value, value}; }
        static constexpr Edges symmetric(float horizontal, float vertical)
        {
            return {horizontal, vertical, horizontal, vertical};
        }

        constexpr Vec2 Size() const { return {left + right, top + bottom}; }
    };

    struct Rect
    {
        float x{};
        float y{};
        float width{};
        float height{};

        // Component-wise, for interpolation.
        constexpr Rect operator+(const Rect& other) const
        {
            return {x + other.x, y + other.y, width + other.width, height + other.height};
        }
        constexpr Rect operator-(const Rect& other) const
        {
            return {x - other.x, y - other.y, width - other.width, height - other.height};
        }
        constexpr Rect operator*(float factor) const { return {x * factor, y * factor, width * factor, height * factor}; }

        constexpr Vec2 Position() const { return {x, y}; }
        constexpr Vec2 Size() const { return {width, height}; }
        constexpr bool Contains(Vec2 point) const
        {
            return point.x >= x && point.y >= y && point.x < x + width && point.y < y + height;
        }
        constexpr bool Contains(const Rect& other) const
        {
            return other.x >= x && other.y >= y && other.x + other.width <= x + width && other.y + other.height <= y + height;
        }
        constexpr Rect Inset(const Edges& edges) const
        {
            return {x + edges.left, y + edges.top, width - edges.left - edges.right, height - edges.top - edges.bottom};
        }
        constexpr bool operator==(const Rect&) const = default;
    };

    struct Color
    {
        uint8_t r{};
        uint8_t g{};
        uint8_t b{};
        uint8_t a{255};

        constexpr bool operator==(const Color&) const = default;
    };

    // Blends linearly from the first color at 0 to the second at 1.
    constexpr Color mix(Color from, Color to, float amount)
    {
        const auto channel{[amount](uint8_t a, uint8_t b)
        {
            const auto start{static_cast<float>(a)};
            return static_cast<uint8_t>(start + (static_cast<float>(b) - start) * amount + 0.5f);
        }};
        return {channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), channel(from.a, to.a)};
    }
}
