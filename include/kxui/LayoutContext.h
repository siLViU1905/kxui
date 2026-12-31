#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "kxui/FontAtlas.h"
#include "kxui/Theme.h"

namespace kxui
{
    class LayoutContext
    {
    public:
        LayoutContext(FontAtlas& font, const Theme& theme, float scale);

        // Without a font, these use the one of the theme, like Painter::DrawString.
        Vec2         MeasureText(std::string_view text, float fontSize, std::optional<FontId> font = {}) const;
        // Replaces spaces with line breaks where needed. Words that are too long overflow.
        std::string  WrapText(std::string_view text, float fontSize, float maxWidth,
                              std::optional<FontId> font = {}) const;
        // Cuts every line that is too long and ends it with an ellipsis, which is all that stays when nothing else fits.
        std::string  ElideText(std::string_view text, float fontSize, float maxWidth,
                               std::optional<FontId> font = {}) const;
        const Theme& GetTheme() const;
        LayoutContext WithTheme(const Theme& theme) const;

    private:
        FontAtlas& mFont;
        Theme      mTheme;
        float      mScale;
    };
}
