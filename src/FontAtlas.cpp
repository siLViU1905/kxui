#include "kxui/FontAtlas.h"

#include <algorithm>
#include <format>
#include <fstream>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "Log.h"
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
                             mVersion(1)
    {
        Allocate(details::kWhiteBlockSize, details::kWhiteBlockSize);
        for (uint32_t row{}; row < details::kWhiteBlockSize; ++row)
            std::fill_n(mPixels.begin() + row * details::kAtlasWidth, details::kWhiteBlockSize, uint8_t{255});
    }

    FontAtlas::~FontAtlas() = default;

    Result<std::unique_ptr<FontAtlas>> FontAtlas::create(const std::filesystem::path& path)
    {
        std::unique_ptr<FontAtlas> atlas{new FontAtlas()};

        FT_Library library{};
        if (FT_Init_FreeType(&library))
            return std::unexpected(Error{ErrorCode::FontLoadFailed, "Cannot initialize FreeType"});
        atlas->mLibrary.reset(library);

        if (auto font{atlas->AddFont(path)}; !font)
            return std::unexpected(std::move(font.error()));
        return atlas;
    }

    Result<FontId> FontAtlas::AddFont(const std::filesystem::path& path)
    {
        constexpr size_t kMaxFonts{256};
        if (mFonts.size() == kMaxFonts)
            return std::unexpected(Error{ErrorCode::FontLoadFailed, "Too many fonts"});

        return LoadFont(path).transform([this](Font font)
        {
            mFonts.push_back(std::move(font));
            return static_cast<FontId>(mFonts.size() - 1);
        });
    }

    Result<void> FontAtlas::AddFallback(const std::filesystem::path& path)
    {
        return LoadFont(path).transform([this](Font font)
        {
            mFallbacks.push_back(std::move(font));
            // Characters that were missing until now may exist in the new font.
            mGlyphs.clear();
        });
    }

    Result<FontAtlas::Font> FontAtlas::LoadFont(const std::filesystem::path& path) const
    {
        auto data{details::read_file(path)};
        if (!data)
            return std::unexpected(std::move(data.error()));

        Font font;
        font.data = std::move(*data);

        FT_Face face{};
        if (FT_New_Memory_Face(mLibrary.get(), reinterpret_cast<const FT_Byte*>(font.data.data()),
                               static_cast<FT_Long>(font.data.size()), 0, &face))
            return std::unexpected(Error{ErrorCode::FontLoadFailed, std::format("{} is not a usable font", path.string())});
        font.face.reset(face);

        if (!FT_IS_SCALABLE(face))
            return std::unexpected(Error{ErrorCode::FontLoadFailed, std::format("{} is not scalable", path.string())});
        // Unlike string(), this works for every path on Windows.
        KXUI_LOG(Info, "font", "Loaded {}", reinterpret_cast<const char*>(path.u8string().c_str()));
        return font;
    }

    Glyph FontAtlas::GetGlyph(char32_t codepoint, uint32_t pixelSize, FontId font)
    {
        const uint64_t key{static_cast<uint64_t>(font) << 56 | static_cast<uint64_t>(pixelSize) << 32 | codepoint};
        if (const auto found{mGlyphs.find(key)}; found != mGlyphs.end())
            return found->second;

        return mGlyphs.emplace(key, Rasterize(codepoint, pixelSize, font)).first->second;
    }

    FontMetrics FontAtlas::GetMetrics(uint32_t pixelSize, FontId font)
    {
        auto& selected{mFonts[static_cast<size_t>(font)]};
        if (!selected.SelectSize(pixelSize))
            return {};

        const auto& metrics{selected.face->size->metrics};
        return {static_cast<float>(metrics.ascender) / 64.f, static_cast<float>(metrics.height) / 64.f};
    }

    Vec2 FontAtlas::MeasureText(std::string_view text, uint32_t pixelSize, FontId font)
    {
        const float lineHeight{GetMetrics(pixelSize, font).lineHeight};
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
            lineWidth += GetGlyph(codepoint, pixelSize, font).advance;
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

    bool FontAtlas::Font::SelectSize(uint32_t pixelSize)
    {
        if (selectedSize == pixelSize)
            return true;
        if (FT_Set_Pixel_Sizes(face.get(), 0, pixelSize))
            return false;

        selectedSize = pixelSize;
        return true;
    }

    FontAtlas::Font& FontAtlas::FindFont(char32_t codepoint, FontId font)
    {
        auto& selected{mFonts[static_cast<size_t>(font)]};
        if (FT_Get_Char_Index(selected.face.get(), codepoint))
            return selected;

        const auto fallback{
            std::ranges::find_if(mFallbacks, [codepoint](const Font& candidate)
            {
                return FT_Get_Char_Index(candidate.face.get(), codepoint) != 0;
            })
        };
        if (fallback == mFallbacks.end())
        {
            KXUI_LOG(Warning, "font", "No font has the character U+{:04X}", static_cast<uint32_t>(codepoint));
            return selected;
        }
        return *fallback;
    }

    Glyph FontAtlas::Rasterize(char32_t codepoint, uint32_t pixelSize, FontId font)
    {
        auto& selected{FindFont(codepoint, font)};
        if (!selected.SelectSize(pixelSize) ||
            FT_Load_Char(selected.face.get(), codepoint, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))
            return {};

        const auto& slot{*selected.face->glyph};
        const auto& bitmap{slot.bitmap};

        Glyph glyph;
        glyph.advance = static_cast<float>(slot.advance.x) / 64.f;
        if (!bitmap.width || !bitmap.rows || bitmap.pixel_mode != FT_PIXEL_MODE_GRAY)
            return glyph;

        const auto rect{Allocate(bitmap.width, bitmap.rows)};
        if (!rect)
        {
            KXUI_LOG(Warning, "font", "The atlas has no space for the character U+{:04X}", static_cast<uint32_t>(codepoint));
            return glyph;
        }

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
            KXUI_LOG(Debug, "font", "The atlas grew to {}x{}", details::kAtlasWidth, mHeight);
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
