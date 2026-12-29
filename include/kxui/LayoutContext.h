#pragma once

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
        const Theme& GetTheme() const;

    private:
        FontAtlas&   mFont;
        const Theme& mTheme;
        float        mScale;
    };
}
