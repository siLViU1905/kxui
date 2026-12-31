#include "SoftwareRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace visual
{
    // Positions are snapped to this many steps per pixel, as on a GPU. All decisions about edges are exact from there on.
    constexpr int64_t kSteps{256};

    struct Point
    {
        int64_t x{};
        int64_t y{};
    };

    struct PixelRect
    {
        int64_t left{};
        int64_t top{};
        int64_t right{};
        int64_t bottom{};
    };

    // Values of the four channels from 0 to 1.
    using Texel = std::array<float, 4>;

    Texel to_texel(kxui::Color color)
    {
        return {
            static_cast<float>(color.r) / 255.f, static_cast<float>(color.g) / 255.f, static_cast<float>(color.b) / 255.f,
            static_cast<float>(color.a) / 255.f
        };
    }

    // Twice the area of the triangle, positive when it is clockwise on the screen.
    int64_t get_area(Point a, Point b, Point c)
    {
        return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    }

    // A pixel exactly on the edge between two triangles belongs to only one of them.
    bool owns_edge(Point from, Point to)
    {
        return to.y < from.y || (to.y == from.y && to.x > from.x);
    }

    // Blends the four closest texels and repeats the ones at the edges.
    template<typename GetTexel>
    Texel sample(size_t width, size_t height, kxui::Vec2 uv, const GetTexel& getTexel)
    {
        const float x{uv.x * static_cast<float>(width) - 0.5f};
        const float y{uv.y * static_cast<float>(height) - 0.5f};
        const float left{std::floor(x)};
        const float top{std::floor(y)};
        const auto  clampTo{[](float value, size_t size)
        {
            return static_cast<size_t>(std::clamp(value, 0.f, static_cast<float>(size - 1)));
        }};

        Texel result{};
        for (const auto& [offsetX, offsetY] : {std::pair{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}})
        {
            const float weight{(1.f - std::abs(x - left - offsetX)) * (1.f - std::abs(y - top - offsetY))};
            const Texel texel{getTexel(clampTo(left + offsetX, width), clampTo(top + offsetY, height))};
            for (size_t i{}; i < result.size(); ++i)
                result[i] += texel[i] * weight;
        }
        return result;
    }

    void blend(kxui::Color& target, const Texel& source)
    {
        const auto mix{[alpha = source[3]](uint8_t before, float value)
        {
            const float result{value * alpha + static_cast<float>(before) / 255.f * (1.f - alpha)};
            return static_cast<uint8_t>(std::lround(std::clamp(result, 0.f, 1.f) * 255.f));
        }};
        target = {mix(target.r, source[0]), mix(target.g, source[1]), mix(target.b, source[2]), 255};
    }

    template<typename Shade>
    void fill_triangle(std::array<Point, 3> points, const PixelRect& clip, const Shade& shade)
    {
        std::array<size_t, 3> order{0, 1, 2};
        if (get_area(points[0], points[1], points[2]) < 0)
        {
            std::swap(points[1], points[2]);
            std::swap(order[1], order[2]);
        }
        const auto area{get_area(points[0], points[1], points[2])};
        if (area == 0)
            return;

        const auto [minX, maxX]{std::ranges::minmax({points[0].x, points[1].x, points[2].x})};
        const auto [minY, maxY]{std::ranges::minmax({points[0].y, points[1].y, points[2].y})};
        for (auto y{std::max(clip.top, minY / kSteps)}; y < std::min(clip.bottom, maxY / kSteps + 1); ++y)
            for (auto x{std::max(clip.left, minX / kSteps)}; x < std::min(clip.right, maxX / kSteps + 1); ++x)
            {
                const Point          center{x * kSteps + kSteps / 2, y * kSteps + kSteps / 2};
                std::array<float, 3> weights{};
                bool                 inside{true};
                for (size_t i{}; i < 3 && inside; ++i)
                {
                    // The weight of a corner is the part of the area on the other side of the opposite edge.
                    const auto& from{points[(i + 1) % 3]};
                    const auto& to{points[(i + 2) % 3]};
                    const auto  part{get_area(from, to, center)};
                    inside = part > 0 || (part == 0 && owns_edge(from, to));
                    weights[order[i]] = static_cast<float>(part) / static_cast<float>(area);
                }
                if (inside)
                    shade(x, y, weights);
            }
    }

    void SoftwareRenderer::SetTexture(kxui::TextureId id, Image texture)
    {
        mTextures[id] = std::move(texture);
    }

    Image SoftwareRenderer::Render(const kxui::DrawData& drawData, kxui::Color background) const
    {
        const float scale{drawData.scale};
        Image       result{
            static_cast<size_t>(std::lround(drawData.displaySize.x * scale)),
            static_cast<size_t>(std::lround(drawData.displaySize.y * scale)), {}
        };
        result.pixels.assign(result.width * result.height, background);

        const auto toPixel{[scale](float value, size_t limit)
        {
            return static_cast<int64_t>(std::round(std::clamp(value * scale, 0.f, static_cast<float>(limit))));
        }};
        const auto toPoint{[scale](kxui::Vec2 position)
        {
            return Point{std::llround(position.x * scale * kSteps), std::llround(position.y * scale * kSteps)};
        }};
        const auto& font{drawData.fontTexture};
        for (const auto& command : drawData.commands)
        {
            const auto&     area{command.clipRect};
            const PixelRect clip{
                toPixel(area.x, result.width), toPixel(area.y, result.height), toPixel(area.x + area.width, result.width),
                toPixel(area.y + area.height, result.height)
            };
            const auto texture{mTextures.find(command.texture)};
            const bool isFont{command.texture == kxui::TextureId::FontAtlas};
            if (!isFont && texture == mTextures.end())
                continue;

            const auto getColor{[&](kxui::Vec2 uv)
            {
                if (isFont)
                    return sample(font.width, font.height, uv, [&font](size_t x, size_t y)
                    {
                        return Texel{1.f, 1.f, 1.f, static_cast<float>(font.pixels[y * font.width + x]) / 255.f};
                    });
                const auto& image{texture->second};
                return sample(image.width, image.height, uv, [&image](size_t x, size_t y)
                {
                    return to_texel(image.pixels[y * image.width + x]);
                });
            }};
            for (uint32_t i{command.indexOffset}; i + 2 < command.indexOffset + command.indexCount; i += 3)
            {
                const std::array corners{
                    &drawData.vertices[drawData.indices[i]], &drawData.vertices[drawData.indices[i + 1]],
                    &drawData.vertices[drawData.indices[i + 2]]
                };
                const std::array colors{to_texel(corners[0]->color), to_texel(corners[1]->color), to_texel(corners[2]->color)};
                const auto       shade{[&](int64_t x, int64_t y, const std::array<float, 3>& weights)
                {
                    const kxui::Vec2 uv{corners[0]->uv * weights[0] + corners[1]->uv * weights[1] + corners[2]->uv * weights[2]};
                    Texel            color{getColor(uv)};
                    for (size_t channel{}; channel < color.size(); ++channel)
                        color[channel] *= colors[0][channel] * weights[0] + colors[1][channel] * weights[1] + colors[2][channel] * weights[2];
                    blend(result.pixels[static_cast<size_t>(y) * result.width + static_cast<size_t>(x)], color);
                }};
                fill_triangle({toPoint(corners[0]->position), toPoint(corners[1]->position), toPoint(corners[2]->position)}, clip, shade);
            }
        }
        return result;
    }
}
