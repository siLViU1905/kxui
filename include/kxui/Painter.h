#pragma once

#include <string_view>

#include "kxui/DrawData.h"
#include "kxui/FontAtlas.h"
#include "kxui/Theme.h"

namespace kxui
{
    class Painter
    {
    public:
        // Appends to drawData, using its scale and display size.
        Painter(DrawData& drawData, FontAtlas& font, const Theme& theme);

        void FillRect(const Rect& rect, Color color, float radius = 0.f);
        void DrawString(Vec2 position, std::string_view text, float fontSize, Color color);
        void Finish();

        const Theme& GetTheme() const;

    private:
        Vec2 Snap(Vec2 position) const;
        Vec2 ToUv(Vec2 texel) const;
        void AddQuad(const Rect& rect, Vec2 uvMin, Vec2 uvMax, Color color);

        DrawData&    mDrawData;
        FontAtlas&   mFont;
        const Theme& mTheme;
    };
}
