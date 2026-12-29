#include "kxui/FontAtlas.h"

#include <algorithm>
#include <format>
#include <fstream>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "Utf8.h"

namespace kxui
{
    namespace details
    {
        constexpr uint32_t kAtlasWidth{1024};
        constexpr uint32_t kInitialAtlasHeight{256};
        // The smallest maxImageDimension2D a Vulkan device may report.
        constexpr uint32_t kMaxAtlasHeight{4096};
        constexpr uint32_t kWhiteBlockSize{3};
        constexpr uint32_t kGlyphSpacing{1};

        Result<std::vector<std::byte>> read_file(const std::filesystem::path& path)
        {
            std::ifstream file{path, std::ios::binary | std::ios::ate};
            const auto    size{file ? static_cast<std::streamoff>(file.tellg()) : -1};
            if (size <= 0)
                return std::unexpected(Error{ErrorCode::FileNotFound, std::format("Cannot read {}", path.string())});

            std::vector<std::byte> data(static_cast<size_t>(size));
            file.seekg(0);
            if (!file.read(reinterpret_cast<char*>(data.data()), size))
                return std::unexpected(Error{ErrorCode::FileNotFound, std::format("Cannot read {}", path.string())});

            return data;
        }
    }

    void FontAtlas::LibraryDeleter::operator()(FT_LibraryRec_* library) const
    {
        FT_Done_FreeType(library);
    }

    void FontAtlas::FaceDeleter::operator()(FT_FaceRec_* face) const
    {
        FT_Done_Face(face);
    }

    FontAtlas::FontAtlas() : mPixels(details::kAtlasWidth * details::kInitialAtlasHeight),
                             mHeight(details::kInitialAtlasHeight),
                             mShelfX(0),
                             mShelfY(0),
                             mShelfHeight(0),
                             mSelectedSize(0),
                             mVersion(1)
    {
        Allocate(details::kWhiteBlockSize, details::kWhiteBlockSize);
        for (uint32_t row{}; row < details::kWhiteBlockSize; ++row)
            std::fill_n(mPixels.begin() + row * details::kAtlasWidth, details::kWhiteBlockSize, uint8_t{255});
    }

    FontAtlas::~FontAtlas() = default;

    Result<std::unique_ptr<FontAtlas>> FontAtlas::create(const std::filesystem::path& path)
    {
        auto data{details::read_file(path)};
        if (!data)
            return std::unexpected(std::move(data.error()));

        std::unique_ptr<FontAtlas> atlas{new FontAtlas()};
        atlas->mFontData = std::move(*data);

        FT_Library library{};
        if (FT_Init_FreeType(&library))
            return std::unexpected(Error{ErrorCode::FontLoadFailed, "Cannot initialize FreeType"});
        atlas->mLibrary.reset(library);

        FT_Face    face{};
        const auto error{
            FT_New_Memory_Face(library, reinterpret_cast<const FT_Byte*>(atlas->mFontData.data()),
                               static_cast<FT_Long>(atlas->mFontData.size()), 0, &face)
        };
        if (error)
            return std::unexpected(Error{ErrorCode::FontLoadFailed, std::format("{} is not a usable font", path.string())});
        atlas->mFace.reset(face);

        if (!FT_IS_SCALABLE(face))
            return std::unexpected(Error{ErrorCode::FontLoadFailed, std::format("{} is not scalable", path.string())});

        return atlas;
    }

    Glyph FontAtlas::GetGlyph(char32_t codepoint, uint32_t pixelSize)
    {
        const uint64_t key{static_cast<uint64_t>(pixelSize) << 32 | codepoint};
        if (const auto found{mGlyphs.find(key)}; found != mGlyphs.end())
            return found->second;

        return mGlyphs.emplace(key, Rasterize(codepoint, pixelSize)).first->second;
    }

    FontMetrics FontAtlas::GetMetrics(uint32_t pixelSize)
    {
        if (!SelectSize(pixelSize))
            return {};

        const auto& metrics{mFace->size->metrics};
        return {static_cast<float>(metrics.ascender) / 64.f, static_cast<float>(metrics.height) / 64.f};
    }

    Vec2 FontAtlas::MeasureText(std::string_view text, uint32_t pixelSize)
    {
        const float lineHeight{GetMetrics(pixelSize).lineHeight};
        Vec2        size{0.f, lineHeight};
        float       lineWidth{};

        while (!text.empty())
        {
            const auto codepoint{details::next_codepoint(text)};
            if (codepoint == U'\n')
            {
                lineWidth = 0.f;
                size.y += lineHeight;
                continue;
            }
            lineWidth += GetGlyph(codepoint, pixelSize).advance;
            size.x = std::max(size.x, lineWidth);
        }
        return size;
    }

    Vec2 FontAtlas::GetWhitePixel() const
    {
        constexpr float center{details::kWhiteBlockSize / 2.f};
        return {center, center};
    }

    FontTexture FontAtlas::GetTexture() const
    {
        return {mPixels, details::kAtlasWidth, mHeight, mVersion};
    }

    bool FontAtlas::SelectSize(uint32_t pixelSize)
    {
        if (mSelectedSize == pixelSize)
            return true;
        if (FT_Set_Pixel_Sizes(mFace.get(), 0, pixelSize))
            return false;

        mSelectedSize = pixelSize;
        return true;
    }

    Glyph FontAtlas::Rasterize(char32_t codepoint, uint32_t pixelSize)
    {
        if (!SelectSize(pixelSize) || FT_Load_Char(mFace.get(), codepoint, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))
            return {};

        const auto& slot{*mFace->glyph};
        const auto& bitmap{slot.bitmap};

        Glyph glyph;
        glyph.advance = static_cast<float>(slot.advance.x) / 64.f;
        if (!bitmap.width || !bitmap.rows || bitmap.pixel_mode != FT_PIXEL_MODE_GRAY)
            return glyph;

        const auto rect{Allocate(bitmap.width, bitmap.rows)};
        if (!rect)
            return glyph;

        glyph.atlasRect = *rect;
        glyph.bearing = {static_cast<float>(slot.bitmap_left), static_cast<float>(-slot.bitmap_top)};

        const auto left{static_cast<size_t>(rect->x)};
        const auto top{static_cast<size_t>(rect->y)};
        for (size_t row{}; row < bitmap.rows; ++row)
        {
            const auto* source{bitmap.buffer + static_cast<std::ptrdiff_t>(row) * bitmap.pitch};
            std::copy_n(source, bitmap.width, mPixels.data() + (top + row) * details::kAtlasWidth + left);
        }
        ++mVersion;
        return glyph;
    }

    std::optional<Rect> FontAtlas::Allocate(uint32_t width, uint32_t height)
    {
        if (width > details::kAtlasWidth || height > details::kMaxAtlasHeight)
            return std::nullopt;

        if (mShelfX + width > details::kAtlasWidth)
        {
            mShelfX = 0;
            mShelfY += mShelfHeight;
            mShelfHeight = 0;
        }

        while (mShelfY + height > mHeight)
        {
            if (mHeight == details::kMaxAtlasHeight)
                return std::nullopt;
            mHeight *= 2;
            mPixels.resize(static_cast<size_t>(details::kAtlasWidth) * mHeight);
        }

        const Rect rect{
            static_cast<float>(mShelfX), static_cast<float>(mShelfY),
            static_cast<float>(width), static_cast<float>(height)
        };
        mShelfX += width + details::kGlyphSpacing;
        mShelfHeight = std::max(mShelfHeight, height + details::kGlyphSpacing);
        return rect;
    }
}
