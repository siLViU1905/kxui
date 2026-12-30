#include "kxui/LayoutContext.h"

#include "TextSize.h"
#include "Utf8.h"

namespace kxui
{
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
        // Absorbs rounding, so that text measured at its own width does not wrap.
        constexpr float kTolerance{0.01f};

        const FontId          usedFont{font.value_or(mTheme.font)};
        const uint32_t        pixelSize{details::to_pixel_size(fontSize, mScale)};
        const float           limit{maxWidth * mScale + kTolerance};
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

    const Theme& LayoutContext::GetTheme() const
    {
        return mTheme;
    }

    LayoutContext LayoutContext::WithTheme(const Theme& theme) const
    {
        return {mFont, theme, mScale};
    }
}
