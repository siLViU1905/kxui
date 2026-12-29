#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "kxui/Core.h"
#include "kxui/DrawData.h"

struct FT_LibraryRec_;
struct FT_FaceRec_;

namespace kxui
{
    // All metrics are in framebuffer pixels.
    struct Glyph
    {
        Rect  atlasRect;
        Vec2  bearing;
        float advance{};
    };

    struct FontMetrics
    {
        float ascender{};
        float lineHeight{};
    };

    // Rasterizes glyphs the first time they are used and grows when it runs out of space.
    class FontAtlas
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(FontAtlas)
        ~FontAtlas();

        static Result<std::unique_ptr<FontAtlas>> create(const std::filesystem::path& path);

        Glyph       GetGlyph(char32_t codepoint, uint32_t pixelSize);
        FontMetrics GetMetrics(uint32_t pixelSize);
        Vec2        MeasureText(std::string_view text, uint32_t pixelSize);

        Vec2        GetWhitePixel() const;
        FontTexture GetTexture() const;

    private:
        struct LibraryDeleter
        {
            void operator()(FT_LibraryRec_* library) const;
        };

        struct FaceDeleter
        {
            void operator()(FT_FaceRec_* face) const;
        };

        FontAtlas();

        bool                SelectSize(uint32_t pixelSize);
        Glyph               Rasterize(char32_t codepoint, uint32_t pixelSize);
        std::optional<Rect> Allocate(uint32_t width, uint32_t height);

        std::vector<std::byte>                           mFontData;
        std::unique_ptr<FT_LibraryRec_, LibraryDeleter>  mLibrary;
        std::unique_ptr<FT_FaceRec_, FaceDeleter>        mFace;
        std::unordered_map<uint64_t, Glyph>              mGlyphs;
        std::vector<uint8_t>                             mPixels;
        uint32_t                                         mHeight;
        uint32_t                                         mShelfX;
        uint32_t                                         mShelfY;
        uint32_t                                         mShelfHeight;
        uint32_t                                         mSelectedSize;
        uint64_t                                         mVersion;
    };
}
