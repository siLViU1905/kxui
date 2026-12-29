#include "kxui/LayoutContext.h"

#include "TextSize.h"

namespace kxui
{
    LayoutContext::LayoutContext(FontAtlas& font, const Theme& theme, float scale) : mFont(font),
                                                                                    mTheme(theme),
                                                                                    mScale(scale)
    {
    }

    Vec2 LayoutContext::MeasureText(std::string_view text, float fontSize) const
    {
        return mFont.MeasureText(text, details::to_pixel_size(fontSize, mScale)) * (1.f / mScale);
    }

    const Theme& LayoutContext::GetTheme() const
    {
        return mTheme;
    }
}
