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

    // Returned by Context::LoadFont.
    enum class FontId : uint8_t
    {
        Default = 0
    };

    // Rasterizes glyphs the first time they are used and grows when it runs out of space.
    class FontAtlas
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(FontAtlas)
        ~FontAtlas();

        static Result<std::unique_ptr<FontAtlas>> create(const std::filesystem::path& path);

        Result<FontId> AddFont(const std::filesystem::path& path);
        // Used for characters that the selected font does not have.
        Result<void>   AddFallback(const std::filesystem::path& path);

        Glyph       GetGlyph(char32_t codepoint, uint32_t pixelSize, FontId font = FontId::Default);
        FontMetrics GetMetrics(uint32_t pixelSize, FontId font = FontId::Default);
        Vec2        MeasureText(std::string_view text, uint32_t pixelSize, FontId font = FontId::Default);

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

        struct Font
        {
            std::vector<std::byte>                    data;
            std::unique_ptr<FT_FaceRec_, FaceDeleter> face;
            uint32_t                                  selectedSize{};

            bool SelectSize(uint32_t pixelSize);
        };

        Result<Font>        LoadFont(const std::filesystem::path& path) const;
        Font&               FindFont(char32_t codepoint, FontId font);
        Glyph               Rasterize(char32_t codepoint, uint32_t pixelSize, FontId font);
        std::optional<Rect> Allocate(uint32_t width, uint32_t height);

        std::unique_ptr<FT_LibraryRec_, LibraryDeleter>  mLibrary;
        std::vector<Font>                                mFonts;
        std::vector<Font>                                mFallbacks;
        std::unordered_map<uint64_t, Glyph>              mGlyphs;
        std::vector<uint8_t>                             mPixels;
        uint32_t                                         mHeight;
        uint32_t                                         mShelfX;
        uint32_t                                         mShelfY;
        uint32_t                                         mShelfHeight;
        uint64_t                                         mVersion;
    };
}
