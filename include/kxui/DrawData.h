#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "kxui/Geometry.h"

namespace kxui
{
    // Issued by the renderer backend.
    enum class TextureId : uint64_t
    {
        FontAtlas = 0
    };

    struct DrawVertex
    {
        Vec2  position;
        Vec2  uv;
        Color color;
    };

    struct DrawCommand
    {
        Rect      clipRect;
        TextureId texture{TextureId::FontAtlas};
        uint32_t  indexOffset{};
        uint32_t  indexCount{};
    };

    // Single channel coverage. Backends upload it again whenever version changes.
    struct FontTexture
    {
        std::span<const uint8_t> pixels;
        uint32_t                 width{};
        uint32_t                 height{};
        uint64_t                 version{};
    };

    // Positions and clip rects are in logical units. Multiply by scale to get framebuffer pixels.
    struct DrawData
    {
        std::vector<DrawVertex>  vertices;
        std::vector<uint32_t>    indices;
        std::vector<DrawCommand> commands;
        FontTexture              fontTexture;
        Vec2                     displaySize;
        float                    scale{1.f};
        uint64_t                 version{};
    };
}
