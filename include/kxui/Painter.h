#pragma once

#include <array>
#include <optional>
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

        // Radii that do not fit are reduced.
        void FillRect(const Rect& rect, Color color, const CornerRadii& radii = {});
        // An outline that lies completely inside of rect.
        void StrokeRect(const Rect& rect, float width, Color color, const CornerRadii& radii = {});
        // Colors are given clockwise from the top left corner and blend linearly along each axis.
        void FillGradient(const Rect& rect, const std::array<Color, 4>& corners, const CornerRadii& radii = {});
        void DrawImage(const Rect& rect, TextureId texture, Color tint = {255, 255, 255}, const CornerRadii& radii = {});
        // The shadow of a rectangle, which has to be drawn afterwards. It also lies below the rectangle, so it shows
        // through a translucent one.
        void DrawShadow(const Rect& rect, const Shadow& shadow, const CornerRadii& radii = {});
        // Extends past both ends by half the width, so that connected lines leave no gap.
        void DrawLine(Vec2 from, Vec2 to, float width, Color color);
        // Joins the points without overlaps, so that translucent colors stay even. A closed line returns to its start.
        void DrawPolyline(std::span<const Vec2> points, float width, Color color, bool closed = false);
        // A cubic curve that starts towards controlFrom and arrives from controlTo.
        void DrawBezier(Vec2 from, Vec2 controlFrom, Vec2 controlTo, Vec2 to, float width, Color color);
        // Unlike a rounded rectangle, circles do not snap to pixels.
        void FillCircle(Vec2 center, float radius, Color color);
        // The width extends equally to both sides of the radius.
        void DrawCircle(Vec2 center, float radius, float width, Color color);
        // The polygon has to be convex, or at least visible as a whole from its first point, like a slice of a circle.
        void FillPolygon(std::span<const Vec2> points, Color color);
        // The space between two lines with the same number of points. The edges are not smoothed, so that several fills can
        // touch each other. A line on top hides that.
        void FillBetween(std::span<const Vec2> first, std::span<const Vec2> second, Color color);
        // Without a font, the one of the theme is used.
        void DrawString(Vec2 position, std::string_view text, float fontSize, Color color,
                        std::optional<FontId> font = {});
        void Finish();

        // Moves, scales and fades everything drawn until the matching PopLayer. Layers combine when nested. Scaled text
        // stays sharp, because its glyphs are rendered at the resulting size.
        void PushLayer(Vec2 offset, float opacity, float scale = 1.f);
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
            ContentTransform transform;
            float            opacity{1.f};
        };

        DrawData&       GetTarget();
        const DrawData& GetTarget() const;
        void  SelectTexture(TextureId texture);
        void  CloseCommand();
        // True when nothing of rect, given in the coordinates of the layer, would be visible.
        bool  IsClipped(const Rect& rect) const;
        // From the coordinates of the current layer to the ones of the target.
        Vec2  ToTarget(Vec2 position) const;
        Rect  ToTarget(const Rect& rect) const;
        float GetLayerScale() const;
        Color Fade(Color color) const;
        Vec2 Snap(Vec2 position) const;
        Rect Snap(const Rect& rect) const;
        Vec2 ToUv(Vec2 texel) const;
        // In the units of the target. Radii too small to see become zero.
        CornerRadii FitRadii(const CornerRadii& radii, const Rect& rect, float scale) const;
        // Fills an outline with an antialiased edge. The function returns the vertex for a position.
        template<typename MakeVertex>
        void AddRounded(const Rect& rect, const CornerRadii& radii, MakeVertex makeVertex);
        // Connects rings of vertices that were added point by point, each with one vertex per ring.
        void ConnectRings(uint32_t base, uint32_t pointCount, uint32_t rings);
        std::vector<Vec2> MakeCircle(Vec2 center, float radius) const;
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
