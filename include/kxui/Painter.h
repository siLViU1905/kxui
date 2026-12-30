#pragma once

#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "kxui/DrawData.h"
#include "kxui/FontAtlas.h"
#include "kxui/Theme.h"

namespace kxui
{
    class Painter
    {
    public:
        // Appends to drawData, using its scale and display size.
        // Content of other viewports is appended to viewports.
        Painter(DrawData& drawData, std::vector<Viewport>& viewports, FontAtlas& font, const Theme& theme);

        void FillRect(const Rect& rect, Color color, float radius = 0.f);
        // Colors are given clockwise from the top left corner and blend linearly along each axis.
        void FillGradient(const Rect& rect, const std::array<Color, 4>& corners);
        void DrawImage(const Rect& rect, TextureId texture, Color tint = {255, 255, 255});
        // Extends past both ends by half the width, so that connected lines leave no gap.
        void DrawLine(Vec2 from, Vec2 to, float width, Color color);
        // The polygon has to be convex, or at least visible as a whole from its first point, like a slice of a circle.
        void FillPolygon(std::span<const Vec2> points, Color color);
        void DrawString(Vec2 position, std::string_view text, float fontSize, Color color,
                        FontId font = FontId::Default);
        void Finish();

        // Moves and fades everything drawn until the matching PopLayer. Layers combine when nested.
        void PushLayer(Vec2 offset, float opacity);
        void PopLayer();

        // Limits drawing to the intersection of rect and the current clip.
        void PushClip(const Rect& rect);
        void PopClip();

        // Until the matching PopViewport, everything goes to a separate viewport and is clipped to rect instead of
        // the current clip. Coordinates stay the same.
        void PushViewport(ViewportId id, ViewportKind kind, const Rect& rect, Color background);
        // Continues a viewport that was painted earlier in the same frame, or the main one if it does not exist.
        void ResumeViewport(ViewportId id);
        void PopViewport();

        const Theme& GetTheme() const;
        // Replaces the theme until the matching PopTheme. It has to live that long.
        void         PushTheme(const Theme& theme);
        void         PopTheme();

    private:
        struct Layer
        {
            Vec2  offset;
            float opacity{1.f};
        };

        DrawData&       GetTarget();
        const DrawData& GetTarget() const;
        void  SelectTexture(TextureId texture);
        void  CloseCommand();
        // True when nothing of rect, given without the layer offset, would be visible.
        bool  IsClipped(const Rect& rect) const;
        Color Fade(Color color) const;
        Vec2 Snap(Vec2 position) const;
        Vec2 ToUv(Vec2 texel) const;
        void AddQuad(const Rect& rect, Vec2 uvMin, Vec2 uvMax, const std::array<Color, 4>& corners);
        void AddQuad(const Rect& rect, Vec2 uvMin, Vec2 uvMax, Color color);

        DrawData&              mMainDrawData;
        std::vector<Viewport>& mViewports;
        // Indices into mViewports. Empty while painting the main viewport.
        std::vector<size_t>    mTargets;
        FontAtlas&             mFont;
        // The theme of the context, then the ones pushed by styled widgets.
        std::vector<const Theme*> mThemes;
        std::vector<Layer>     mLayers;
        std::vector<Rect>      mClips;
    };
}
