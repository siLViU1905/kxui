#pragma once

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

        Vec2         MeasureText(std::string_view text, float fontSize) const;
        // Replaces spaces with line breaks where needed. Words that are too long are split.
        std::string  WrapText(std::string_view text, float fontSize, float maxWidth) const;
        const Theme& GetTheme() const;

    private:
        FontAtlas&   mFont;
        const Theme& mTheme;
        float        mScale;
    };
}
