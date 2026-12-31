#include "kxui/LayoutContext.h"

#include "TextSize.h"
#include "Utf8.h"

namespace kxui
{
    namespace details
    {
        // Absorbs rounding, so that text measured at its own width does not wrap or lose its end.
        constexpr float kWidthTolerance{0.01f};
    }

    LayoutContext::LayoutContext(FontAtlas& font, const Theme& theme, float scale) : mFont(font),
                                                                                    mTheme(theme),
                                                                                    mScale(scale)
    {
    }

    Vec2 LayoutContext::MeasureText(std::string_view text, float fontSize, std::optional<FontId> font) const
    {
        return mFont.MeasureText(text, details::to_pixel_size(fontSize, mScale), font.value_or(mTheme.font)) * (1.f / mScale);
    }

    std::string LayoutContext::WrapText(std::string_view text, float fontSize, float maxWidth,
                                        std::optional<FontId> font) const
    {
        const FontId          usedFont{font.value_or(mTheme.font)};
        const uint32_t        pixelSize{details::to_pixel_size(fontSize, mScale)};
        const float           limit{maxWidth * mScale + details::kWidthTolerance};
        std::string           result;
        std::optional<size_t> lastSpace;
        float                 widthUpToSpace{};
        float                 lineWidth{};
        const auto            startLine{[&](float width)
        {
            lastSpace.reset();
            lineWidth = width;
        }};

        result.reserve(text.size());
        while (!text.empty())
        {
            const auto rest{text};
            const auto codepoint{details::next_codepoint(text)};
            const auto bytes{rest.substr(0, rest.size() - text.size())};
            if (codepoint == U'\n')
            {
                result += '\n';
                startLine(0.f);
                continue;
            }

            const float advance{mFont.GetGlyph(codepoint, pixelSize, usedFont).advance};
            if (lineWidth + advance > limit)
            {
                if (codepoint == U' ')
                {
                    result += '\n';
                    startLine(0.f);
                    continue;
                }
                if (lastSpace)
                {
                    result[*lastSpace] = '\n';
                    startLine(lineWidth - widthUpToSpace);
                }
            }

            lineWidth += advance;
            if (codepoint == U' ')
            {
                lastSpace = result.size();
                widthUpToSpace = lineWidth;
            }
            result += bytes;
        }
        return result;
    }

    std::string LayoutContext::ElideText(std::string_view text, float fontSize, float maxWidth,
                                         std::optional<FontId> font) const
    {
        constexpr char32_t kEllipsis{0x2026};

        const FontId   usedFont{font.value_or(mTheme.font)};
        const uint32_t pixelSize{details::to_pixel_size(fontSize, mScale)};
        const float    limit{maxWidth * mScale + details::kWidthTolerance};
        const float    ellipsisWidth{mFont.GetGlyph(kEllipsis, pixelSize, usedFont).advance};
        std::string    result;
        // Where the ellipsis goes if the line turns out to be too long.
        size_t         cut{};
        float          lineWidth{};
        bool           elided{};

        result.reserve(text.size());
        while (!text.empty())
        {
            const auto rest{text};
            const auto codepoint{details::next_codepoint(text)};
            if (codepoint == U'\n')
            {
                result += '\n';
                cut = result.size();
                lineWidth = 0.f;
                elided = false;
                continue;
            }
            if (elided)
                continue;

            lineWidth += mFont.GetGlyph(codepoint, pixelSize, usedFont).advance;
            if (lineWidth > limit)
            {
                result.resize(cut);
                result += details::encode(kEllipsis);
                elided = true;
                continue;
            }

            result += rest.substr(0, rest.size() - text.size());
            if (lineWidth + ellipsisWidth <= limit)
                cut = result.size();
        }
        return result;
    }

    const Theme& LayoutContext::GetTheme() const
    {
        return mTheme;
    }

    LayoutContext LayoutContext::WithTheme(const Theme& theme) const
    {
        return {mFont, theme, mScale};
    }
}
