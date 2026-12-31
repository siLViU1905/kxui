#include "kxui/Painter.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <ranges>
#include <utility>

#include "TextSize.h"
#include "Utf8.h"

namespace kxui
{
    namespace details
    {
        constexpr size_t kMainTarget{std::numeric_limits<size_t>::max()};

        // A point on the outline of a rounded rectangle, which can be moved towards the inside or the outside.
        struct OutlinePoint
        {
            // Where the arc of the corner has its center.
            Vec2  center;
            Vec2  direction;
            // Where both edges move when they move by one.
            Vec2  diagonal;
            float radius{};

            // Past the center of the arc, the corner stays square.
            Vec2 At(float distance) const
            {
                const float length{radius + distance};
                return center + (length < 0.f || radius <= 0.f ? diagonal : direction) * length;
            }
        };

        // Calls visit for every point, clockwise from the right edge, and returns how many there are.
        template<typename Visit>
        uint32_t visit_outline(const Rect& rect, const CornerRadii& radii, float scale, Visit visit)
        {
            struct Corner
            {
                Vec2  position;
                Vec2  diagonal;
                float radius{};
            };

            const Vec2   max{rect.x + rect.width, rect.y + rect.height};
            const Corner corners[]{
                {max, {1.f, 1.f}, radii.bottomRight},
                {{rect.x, max.y}, {-1.f, 1.f}, radii.bottomLeft},
                {{rect.x, rect.y}, {-1.f, -1.f}, radii.topLeft},
                {{max.x, rect.y}, {1.f, -1.f}, radii.topRight}
            };
            uint32_t count{};
            for (uint32_t corner{}; corner < 4; ++corner)
            {
                const auto& [position, diagonal, radius]{corners[corner]};
                if (radius <= 0.f)
                {
                    visit(OutlinePoint{position, diagonal, diagonal, 0.f});
                    ++count;
                    continue;
                }

                const Vec2 center{position - diagonal * radius};
                const auto segments{static_cast<uint32_t>(std::ceil(2.f * std::sqrt(radius * scale))) + 2};
                for (uint32_t i{}; i <= segments; ++i)
                {
                    const float turn{static_cast<float>(corner) + static_cast<float>(i) / static_cast<float>(segments)};
                    const float angle{turn * std::numbers::pi_v<float> / 2.f};
                    visit(OutlinePoint{center, {std::cos(angle), std::sin(angle)}, diagonal, radius});
                }
                count += segments + 1;
            }
            return count;
        }
    }

    Painter::Painter(DrawData& drawData, std::vector<Viewport>& viewports, FontAtlas& font, const Theme& theme)
        : mMainDrawData(drawData),
          mViewports(viewports),
          mFont(font),
          mThemes({&theme}),
          mLayers(1),
          mClips{{0.f, 0.f, drawData.displaySize.x, drawData.displaySize.y}}
    {
    }

    CornerRadii Painter::FitRadii(const CornerRadii& radii, const Rect& rect, float scale) const
    {
        const float halfPixel{0.5f / GetTarget().scale};
        const auto  limit{[halfPixel](float radius) { return radius <= halfPixel ? 0.f : radius; }};
        if (radii == CornerRadii{radii.topLeft})
            return limit(std::min({radii.topLeft * scale, rect.width / 2.f, rect.height / 2.f}));

        const CornerRadii wanted{
            std::max(0.f, radii.topLeft * scale), std::max(0.f, radii.topRight * scale), std::max(0.f, radii.bottomRight * scale),
            std::max(0.f, radii.bottomLeft * scale)
        };
        // All corners shrink by the same factor, so that the shape stays similar.
        float      factor{1.f};
        const auto fit{[&factor](float length, float sum)
        {
            if (sum > length)
                factor = std::min(factor, length / sum);
        }};
        fit(rect.width, wanted.topLeft + wanted.topRight);
        fit(rect.width, wanted.bottomLeft + wanted.bottomRight);
        fit(rect.height, wanted.topLeft + wanted.bottomLeft);
        fit(rect.height, wanted.topRight + wanted.bottomRight);
        return {
            limit(wanted.topLeft * factor), limit(wanted.topRight * factor), limit(wanted.bottomRight * factor),
            limit(wanted.bottomLeft * factor)
        };
    }

    template<typename MakeVertex>
    void Painter::AddRounded(const Rect& rect, const CornerRadii& radii, MakeVertex makeVertex)
    {
        // The outline is doubled into an opaque inner ring and a transparent outer ring one pixel apart,
        // which antialiases the corners without multisampling.
        const float halfPixel{0.5f / GetTarget().scale};
        auto&       vertices{GetTarget().vertices};
        const auto  base{static_cast<uint32_t>(vertices.size())};
        const auto  pointCount{details::visit_outline(rect, radii, GetTarget().scale, [&](const details::OutlinePoint& point)
        {
            vertices.push_back(makeVertex(point.At(-halfPixel)));
            vertices.push_back(makeVertex(point.At(halfPixel)));
            vertices.back().color.a = 0;
        })};

        auto& indices{GetTarget().indices};
        for (uint32_t i{2}; i < pointCount; ++i)
            indices.insert(indices.end(), {base, base + (i - 1) * 2, base + i * 2});
        ConnectRings(base, pointCount, 2);
    }

    void Painter::ConnectRings(uint32_t base, uint32_t pointCount, uint32_t rings)
    {
        auto& indices{GetTarget().indices};
        for (uint32_t i{}; i < pointCount; ++i)
            for (uint32_t ring{}; ring + 1 < rings; ++ring)
            {
                const uint32_t inner{base + i * rings + ring};
                const uint32_t nextInner{base + (i + 1) % pointCount * rings + ring};
                indices.insert(indices.end(), {inner, inner + 1, nextInner + 1, inner, nextInner + 1, nextInner});
            }
    }

    void Painter::FillRect(const Rect& rect, Color color, const CornerRadii& radii)
    {
        color = Fade(color);
        if (color.a == 0 || IsClipped(rect))
            return;

        const Rect snapped{Snap(ToTarget(rect))};
        if (snapped.width <= 0.f || snapped.height <= 0.f)
            return;

        SelectTexture(TextureId::FontAtlas);
        const Vec2 white{ToUv(mFont.GetWhitePixel())};
        const auto fitted{FitRadii(radii, snapped, GetLayerScale())};
        if (fitted == CornerRadii{})
            AddQuad(snapped, white, white, color);
        else
            AddRounded(snapped, fitted, [white, color](Vec2 position) { return DrawVertex{position, white, color}; });
    }

    void Painter::StrokeRect(const Rect& rect, float width, Color color, const CornerRadii& radii)
    {
        if (width <= 0.f || IsClipped(rect))
            return;

        const Rect snapped{Snap(ToTarget(rect))};
        if (snapped.width <= 0.f || snapped.height <= 0.f)
            return;

        // Whole pixels keep the inner edge as sharp as the outer one.
        const float scale{GetTarget().scale};
        const float line{std::max(1.f, std::round(width * GetLayerScale() * scale)) / scale};
        if (2.f * line >= std::min(snapped.width, snapped.height))
        {
            FillRect(rect, color, radii);
            return;
        }

        color = Fade(color);
        if (color.a == 0)
            return;

        SelectTexture(TextureId::FontAtlas);
        const Vec2  white{ToUv(mFont.GetWhitePixel())};
        const float halfPixel{0.5f / scale};
        const Color transparent{color.r, color.g, color.b, 0};
        const std::pair<float, Color> rings[]{
            {-line - halfPixel, transparent}, {-line + halfPixel, color}, {-halfPixel, color}, {halfPixel, transparent}
        };
        auto&      vertices{GetTarget().vertices};
        const auto base{static_cast<uint32_t>(vertices.size())};
        const auto count{details::visit_outline(snapped, FitRadii(radii, snapped, GetLayerScale()), scale, [&](const details::OutlinePoint& point)
        {
            for (const auto& [distance, ringColor] : rings)
                vertices.push_back({point.At(distance), white, ringColor});
        })};
        ConnectRings(base, count, static_cast<uint32_t>(std::size(rings)));
    }

    void Painter::FillGradient(const Rect& rect, const std::array<Color, 4>& corners, const CornerRadii& radii)
    {
        if (IsClipped(rect))
            return;

        const Rect snapped{Snap(ToTarget(rect))};
        const Vec2 white{ToUv(mFont.GetWhitePixel())};
        const auto fitted{FitRadii(radii, snapped, GetLayerScale())};
        SelectTexture(TextureId::FontAtlas);
        if (fitted == CornerRadii{})
        {
            AddQuad(snapped, white, white, {Fade(corners[0]), Fade(corners[1]), Fade(corners[2]), Fade(corners[3])});
            return;
        }
        if (snapped.width <= 0.f || snapped.height <= 0.f)
            return;

        AddRounded(snapped, fitted, [&](Vec2 position)
        {
            const float x{std::clamp((position.x - snapped.x) / snapped.width, 0.f, 1.f)};
            const float y{std::clamp((position.y - snapped.y) / snapped.height, 0.f, 1.f)};
            return DrawVertex{position, white, Fade(mix(mix(corners[0], corners[1], x), mix(corners[3], corners[2], x), y))};
        });
    }

    void Painter::DrawImage(const Rect& rect, TextureId texture, Color tint, const CornerRadii& radii)
    {
        if (IsClipped(rect))
            return;

        const Rect target{ToTarget(rect)};
        const auto fitted{FitRadii(radii, target, GetLayerScale())};
        SelectTexture(texture);
        if (fitted == CornerRadii{})
        {
            AddQuad(target, {0.f, 0.f}, {1.f, 1.f}, Fade(tint));
            return;
        }

        AddRounded(target, fitted, [&target, color = Fade(tint)](Vec2 position)
        {
            const Vec2 uv{(position.x - target.x) / target.width, (position.y - target.y) / target.height};
            return DrawVertex{position, {std::clamp(uv.x, 0.f, 1.f), std::clamp(uv.y, 0.f, 1.f)}, color};
        });
    }

    void Painter::DrawShadow(const Rect& rect, const Shadow& shadow, const CornerRadii& radii)
    {
        // Enough for the straight pieces between the rings to look like a smooth curve.
        constexpr uint32_t kRings{9};

        const Rect moved{rect.x + shadow.offset.x, rect.y + shadow.offset.y, rect.width, rect.height};
        const Rect edge{moved.Inset(Edges::all(-shadow.spread))};
        const auto grow{[&shadow](float radius) { return radius > 0.f ? std::max(0.f, radius + shadow.spread) : 0.f; }};
        const CornerRadii grown{grow(radii.topLeft), grow(radii.topRight), grow(radii.bottomRight), grow(radii.bottomLeft)};
        const float       blur{shadow.blur * GetLayerScale()};
        if (blur * GetTarget().scale <= 1.f)
        {
            FillRect(edge, shadow.color, grown);
            return;
        }

        const Color color{Fade(shadow.color)};
        if (color.a == 0 || edge.width <= 0.f || edge.height <= 0.f || IsClipped(edge.Inset(Edges::all(-shadow.blur))))
            return;

        // Blurring rounds the corners as well.
        const auto        soften{[&shadow](float radius) { return std::max(radius, shadow.blur); }};
        const CornerRadii soft{soften(grown.topLeft), soften(grown.topRight), soften(grown.bottomRight), soften(grown.bottomLeft)};
        const Rect        target{ToTarget(edge)};
        const float       depth{std::min({blur, target.width / 2.f, target.height / 2.f})};
        const Vec2        white{ToUv(mFont.GetWhitePixel())};

        std::array<std::pair<float, Color>, kRings> rings;
        for (uint32_t i{}; i < kRings; ++i)
        {
            const float distance{std::lerp(-depth, blur, static_cast<float>(i) / static_cast<float>(kRings - 1))};
            const float progress{(distance + blur) / (2.f * blur)};
            const float strength{1.f - progress * progress * (3.f - 2.f * progress)};
            const auto  alpha{static_cast<uint8_t>(std::lround(static_cast<float>(color.a) * std::clamp(strength, 0.f, 1.f)))};
            rings[i] = {distance, {color.r, color.g, color.b, alpha}};
        }

        SelectTexture(TextureId::FontAtlas);
        auto&      vertices{GetTarget().vertices};
        const auto base{static_cast<uint32_t>(vertices.size())};
        const auto count{details::visit_outline(target, FitRadii(soft, target, GetLayerScale()), GetTarget().scale, [&](const details::OutlinePoint& point)
        {
            for (const auto& [distance, ringColor] : rings)
                vertices.push_back({point.At(distance), white, ringColor});
        })};
        auto& indices{GetTarget().indices};
        for (uint32_t i{2}; i < count; ++i)
            indices.insert(indices.end(), {base, base + (i - 1) * kRings, base + i * kRings});
        ConnectRings(base, count, kRings);
    }

    void Painter::DrawLine(Vec2 from, Vec2 to, float width, Color color)
    {
        from = ToTarget(from);
        to = ToTarget(to);
        width *= GetLayerScale();
        const Vec2  delta{to - from};
        const float length{std::hypot(delta.x, delta.y)};
        color = Fade(color);
        if (length <= 0.f || color.a == 0)
            return;

        SelectTexture(TextureId::FontAtlas);
        const Vec2  direction{delta * (1.f / length)};
        const Vec2  normal{-direction.y, direction.x};
        const Vec2  start{from - direction * (width / 2.f)};
        const Vec2  end{to + direction * (width / 2.f)};
        const Vec2  white{ToUv(mFont.GetWhitePixel())};
        const float halfPixel{0.5f / GetTarget().scale};
        const float inner{std::max(0.f, width / 2.f - halfPixel)};
        const float outer{width / 2.f + halfPixel};
        const Color transparent{color.r, color.g, color.b, 0};
        const auto  base{static_cast<uint32_t>(GetTarget().vertices.size())};

        // Four parallel edges, where the outer two are transparent to antialias the sides.
        const std::pair<float, Color> edges[]{{-outer, transparent}, {-inner, color}, {inner, color}, {outer, transparent}};
        for (const auto& [distance, edgeColor] : edges)
        {
            GetTarget().vertices.push_back({start + normal * distance, white, edgeColor});
            GetTarget().vertices.push_back({end + normal * distance, white, edgeColor});
        }
        for (uint32_t i{base}; i < base + 6; i += 2)
            GetTarget().indices.insert(GetTarget().indices.end(), {i, i + 1, i + 3, i, i + 3, i + 2});
    }

    void Painter::FillPolygon(std::span<const Vec2> points, Color color)
    {
        // Limits how far sharp corners reach.
        constexpr float kMinMiter{0.25f};

        color = Fade(color);
        if (points.size() < 3 || color.a == 0)
            return;

        const auto [left, right]{std::ranges::minmax(points | std::views::transform(&Vec2::x))};
        const auto [top, bottom]{std::ranges::minmax(points | std::views::transform(&Vec2::y))};
        float      area{};
        for (size_t i{}; i < points.size(); ++i)
        {
            const Vec2 from{points[i] - points[0]};
            const Vec2 to{points[(i + 1) % points.size()] - points[0]};
            area += from.x * to.y - from.y * to.x;
        }
        if (area == 0.f || IsClipped({left, top, right - left, bottom - top}))
            return;

        // Points outwards for either order of the points.
        const float side{area > 0.f ? 1.f : -1.f};
        const auto  getNormal{[points, side](size_t from, size_t to)
        {
            const Vec2  delta{points[to] - points[from]};
            const float length{std::hypot(delta.x, delta.y)};
            return length > 0.f ? Vec2{delta.y, -delta.x} * (side / length) : Vec2{};
        }};

        SelectTexture(TextureId::FontAtlas);
        const Vec2  white{ToUv(mFont.GetWhitePixel())};
        const float halfPixel{0.5f / GetTarget().scale};
        const Color transparent{color.r, color.g, color.b, 0};
        const auto  count{static_cast<uint32_t>(points.size())};
        const auto  base{static_cast<uint32_t>(GetTarget().vertices.size())};

        // Antialiased like the corners in FillRect, with an opaque inner and a transparent outer ring.
        for (size_t i{}; i < points.size(); ++i)
        {
            const Vec2  before{getNormal((i + points.size() - 1) % points.size(), i)};
            const Vec2  after{getNormal(i, (i + 1) % points.size())};
            const float miter{std::max(kMinMiter, 1.f + before.x * after.x + before.y * after.y)};
            const Vec2  outwards{(before + after) * (halfPixel / miter)};
            GetTarget().vertices.push_back({ToTarget(points[i]) - outwards, white, color});
            GetTarget().vertices.push_back({ToTarget(points[i]) + outwards, white, transparent});
        }

        auto& indices{GetTarget().indices};
        for (uint32_t i{2}; i < count; ++i)
            indices.insert(indices.end(), {base, base + (i - 1) * 2, base + i * 2});
        for (uint32_t i{}; i < count; ++i)
        {
            const uint32_t inner{base + i * 2};
            const uint32_t nextInner{base + (i + 1) % count * 2};
            indices.insert(indices.end(), {inner, inner + 1, nextInner + 1, inner, nextInner + 1, nextInner});
        }
    }

    void Painter::FillBetween(std::span<const Vec2> first, std::span<const Vec2> second, Color color)
    {
        color = Fade(color);
        const size_t count{std::min(first.size(), second.size())};
        if (count < 2 || color.a == 0)
            return;

        SelectTexture(TextureId::FontAtlas);
        const Vec2 white{ToUv(mFont.GetWhitePixel())};
        const auto base{static_cast<uint32_t>(GetTarget().vertices.size())};
        for (size_t i{}; i < count; ++i)
        {
            GetTarget().vertices.push_back({ToTarget(first[i]), white, color});
            GetTarget().vertices.push_back({ToTarget(second[i]), white, color});
        }

        auto& indices{GetTarget().indices};
        for (uint32_t i{}; i + 1 < static_cast<uint32_t>(count); ++i)
        {
            const uint32_t start{base + i * 2};
            indices.insert(indices.end(), {start, start + 1, start + 3, start, start + 3, start + 2});
        }
    }

    void Painter::DrawPolyline(std::span<const Vec2> points, float width, Color color, bool closed)
    {
        // Limits how far sharp corners reach.
        constexpr float kMinMiter{0.25f};

        color = Fade(color);
        if (color.a == 0 || width <= 0.f)
            return;

        // Repeated points have no direction.
        std::vector<Vec2> path;
        path.reserve(points.size());
        for (const Vec2 point : points)
            if (path.empty() || path.back() != point)
                path.push_back(point);
        if (closed && path.size() > 1 && path.front() == path.back())
            path.pop_back();
        if (path.size() < 2)
            return;
        closed = closed && path.size() > 2;

        const auto [left, right]{std::ranges::minmax(path | std::views::transform(&Vec2::x))};
        const auto [top, bottom]{std::ranges::minmax(path | std::views::transform(&Vec2::y))};
        if (IsClipped(Rect{left, top, right - left, bottom - top}.Inset(Edges::all(-width - 1.f))))
            return;

        SelectTexture(TextureId::FontAtlas);
        width *= GetLayerScale();
        const Vec2  white{ToUv(mFont.GetWhitePixel())};
        const float halfPixel{0.5f / GetTarget().scale};
        const float inner{std::max(0.f, width / 2.f - halfPixel)};
        const float outer{width / 2.f + halfPixel};
        const Color transparent{color.r, color.g, color.b, 0};
        const auto  count{static_cast<uint32_t>(path.size())};
        const auto  base{static_cast<uint32_t>(GetTarget().vertices.size())};
        const auto  getNormal{[&path](size_t from, size_t to)
        {
            const Vec2  delta{path[to] - path[from]};
            const float length{std::hypot(delta.x, delta.y)};
            return Vec2{-delta.y, delta.x} * (1.f / length);
        }};

        // Four parallel edges as in DrawLine, bent at every point.
        const std::pair<float, Color> edges[]{{-outer, transparent}, {-inner, color}, {inner, color}, {outer, transparent}};
        for (uint32_t i{}; i < count; ++i)
        {
            const bool  first{!closed && i == 0};
            const bool  last{!closed && i + 1 == count};
            const Vec2  before{first ? getNormal(0, 1) : getNormal((i + count - 1) % count, i)};
            const Vec2  after{last ? before : getNormal(i, (i + 1) % count)};
            const float miter{std::max(kMinMiter, 1.f + before.x * after.x + before.y * after.y)};
            const Vec2  normal{(before + after) * (1.f / miter)};
            for (const auto& [distance, edgeColor] : edges)
                GetTarget().vertices.push_back({ToTarget(path[i]) + normal * distance, white, edgeColor});
        }

        auto& indices{GetTarget().indices};
        for (uint32_t i{}; i < (closed ? count : count - 1); ++i)
            for (uint32_t edge{}; edge < 3; ++edge)
            {
                const uint32_t from{base + i * 4 + edge};
                const uint32_t to{base + (i + 1) % count * 4 + edge};
                indices.insert(indices.end(), {from, to, to + 1, from, to + 1, from + 1});
            }
    }

    void Painter::DrawBezier(Vec2 from, Vec2 controlFrom, Vec2 controlTo, Vec2 to, float width, Color color)
    {
        constexpr float kMaxSegments{128.f};

        const auto  distance{[](Vec2 a, Vec2 b) { return std::hypot(b.x - a.x, b.y - a.y); }};
        const float length{(distance(from, controlFrom) + distance(controlFrom, controlTo) + distance(controlTo, to)) * GetLayerScale() * GetTarget().scale};
        const auto  segments{static_cast<size_t>(std::clamp(2.f * std::sqrt(length), 4.f, kMaxSegments))};

        std::vector<Vec2> points;
        points.reserve(segments + 1);
        for (size_t i{}; i <= segments; ++i)
            points.push_back(bezier_point(from, controlFrom, controlTo, to, static_cast<float>(i) / static_cast<float>(segments)));
        DrawPolyline(points, width, color);
    }

    std::vector<Vec2> Painter::MakeCircle(Vec2 center, float radius) const
    {
        const auto        count{static_cast<size_t>(std::ceil(6.f * std::sqrt(std::max(0.f, radius) * GetLayerScale() * GetTarget().scale))) + 8};
        std::vector<Vec2> points;
        points.reserve(count);
        for (size_t i{}; i < count; ++i)
        {
            const float angle{static_cast<float>(i) / static_cast<float>(count) * 2.f * std::numbers::pi_v<float>};
            points.push_back(center + Vec2{std::cos(angle), std::sin(angle)} * radius);
        }
        return points;
    }

    void Painter::FillCircle(Vec2 center, float radius, Color color)
    {
        FillPolygon(MakeCircle(center, radius), color);
    }

    void Painter::DrawCircle(Vec2 center, float radius, float width, Color color)
    {
        DrawPolyline(MakeCircle(center, radius), width, color, true);
    }

    void Painter::DrawString(Vec2 position, std::string_view text, float fontSize, Color color, std::optional<FontId> font)
    {
        color = Fade(color);
        if (color.a == 0)
            return;

        SelectTexture(TextureId::FontAtlas);
        position = ToTarget(position);
        const FontId   usedFont{font.value_or(GetTheme().font)};
        const float    layerScale{GetLayerScale()};
        const float    scale{GetTarget().scale};
        const float    toLogical{1.f / scale};
        // Scaled text keeps the proportions it was measured with.
        const uint32_t layoutSize{details::to_pixel_size(fontSize, scale)};
        const uint32_t pixelSize{details::to_pixel_size(fontSize * layerScale, scale)};
        const float    lineHeight{layerScale == 1.f ? std::round(mFont.GetMetrics(layoutSize, usedFont).lineHeight)
                                                    : mFont.GetMetrics(layoutSize, usedFont).lineHeight * layerScale};
        const auto     metrics{mFont.GetMetrics(pixelSize, usedFont)};
        const Vec2     origin{std::round(position.x * scale), std::round(position.y * scale + metrics.ascender)};
        const float    clipTop{mClips.back().y * scale};
        const float    clipBottom{(mClips.back().y + mClips.back().height) * scale};
        Vec2           pen{origin};

        while (!text.empty())
        {
            const auto codepoint{details::next_codepoint(text)};
            if (codepoint == U'\n')
            {
                pen = {origin.x, pen.y + lineHeight};
                continue;
            }

            if (pen.y - metrics.ascender > clipBottom)
                return;
            const bool  above{pen.y - metrics.ascender + metrics.lineHeight < clipTop};
            const auto  glyph{mFont.GetGlyph(codepoint, pixelSize, usedFont)};
            const auto& atlasRect{glyph.atlasRect};
            if (atlasRect.width > 0.f && !above)
            {
                // The scaled advances are fractions of pixels, which would blur the glyphs.
                const Vec2 pixel{pixelSize == layoutSize ? pen : Vec2{std::round(pen.x), pen.y}};
                const Vec2 corner{(pixel + glyph.bearing) * toLogical};
                AddQuad({corner.x, corner.y, atlasRect.width * toLogical, atlasRect.height * toLogical},
                        ToUv(atlasRect.Position()), ToUv(atlasRect.Position() + atlasRect.Size()), color);
            }
            pen.x += pixelSize == layoutSize ? glyph.advance : mFont.GetGlyph(codepoint, layoutSize, usedFont).advance * layerScale;
        }
    }

    void Painter::Finish()
    {
        CloseCommand();
    }

    void Painter::PushLayer(Vec2 offset, float opacity, float scale)
    {
        const auto& parent{mLayers.back()};
        mLayers.push_back({
            {parent.transform.ToOuter(offset), parent.transform.scale * scale}, parent.opacity * opacity
        });
    }

    void Painter::PopLayer()
    {
        mLayers.pop_back();
    }

    void Painter::PushClip(const Rect& rect)
    {
        const auto& current{mClips.back()};
        const Rect  target{ToTarget(rect)};
        const float left{std::max(current.x, target.x)};
        const float top{std::max(current.y, target.y)};
        const float right{std::min(current.x + current.width, target.x + target.width)};
        const float bottom{std::min(current.y + current.height, target.y + target.height)};
        mClips.push_back({left, top, std::max(0.f, right - left), std::max(0.f, bottom - top)});
    }

    void Painter::PopClip()
    {
        mClips.pop_back();
    }

    void Painter::PushViewport(ViewportId id, ViewportKind kind, const Rect& rect, Color background)
    {
        auto& viewport{mViewports.emplace_back(id, kind, rect, background)};
        viewport.drawData.displaySize = rect.Size();
        viewport.drawData.scale = mMainDrawData.scale;
        mTargets.push_back(mViewports.size() - 1);
        mLayers.push_back({{Vec2{} - rect.Position()}, mLayers.back().opacity});
        mClips.push_back({0.f, 0.f, rect.width, rect.height});
    }

    void Painter::ResumeViewport(ViewportId id)
    {
        const auto found{std::ranges::find(mViewports, id, &Viewport::id)};
        const Rect rect{
            found != mViewports.end() ? found->rect
                                      : Rect{0.f, 0.f, mMainDrawData.displaySize.x, mMainDrawData.displaySize.y}
        };
        mTargets.push_back(found != mViewports.end() ? static_cast<size_t>(found - mViewports.begin()) : details::kMainTarget);
        mLayers.push_back({{Vec2{} - rect.Position()}, mLayers.back().opacity});
        mClips.push_back({0.f, 0.f, rect.width, rect.height});
    }

    void Painter::PopViewport()
    {
        CloseCommand();
        mTargets.pop_back();
        mLayers.pop_back();
        mClips.pop_back();
    }

    const Theme& Painter::GetTheme() const
    {
        return *mThemes.back();
    }

    void Painter::PushTheme(const Theme& theme)
    {
        mThemes.push_back(&theme);
    }

    void Painter::PopTheme()
    {
        mThemes.pop_back();
    }

    DrawData& Painter::GetTarget()
    {
        return mTargets.empty() || mTargets.back() == details::kMainTarget ? mMainDrawData : mViewports[mTargets.back()].drawData;
    }

    const DrawData& Painter::GetTarget() const
    {
        return mTargets.empty() || mTargets.back() == details::kMainTarget ? mMainDrawData : mViewports[mTargets.back()].drawData;
    }

    void Painter::SelectTexture(TextureId texture)
    {
        auto& commands{GetTarget().commands};
        if (!commands.empty() && commands.back().texture == texture && commands.back().clipRect == mClips.back())
            return;

        CloseCommand();
        commands.push_back({mClips.back(), texture, static_cast<uint32_t>(GetTarget().indices.size()), 0});
    }

    void Painter::CloseCommand()
    {
        if (GetTarget().commands.empty())
            return;

        auto& command{GetTarget().commands.back()};
        command.indexCount = static_cast<uint32_t>(GetTarget().indices.size()) - command.indexOffset;
    }

    bool Painter::IsClipped(const Rect& rect) const
    {
        const auto& clip{mClips.back()};
        const Rect  target{ToTarget(rect)};
        return target.x >= clip.x + clip.width || target.y >= clip.y + clip.height || target.x + target.width <= clip.x ||
               target.y + target.height <= clip.y;
    }

    Vec2 Painter::ToTarget(Vec2 position) const
    {
        return mLayers.back().transform.ToOuter(position);
    }

    Rect Painter::ToTarget(const Rect& rect) const
    {
        return mLayers.back().transform.ToOuter(rect);
    }

    float Painter::GetLayerScale() const
    {
        return mLayers.back().transform.scale;
    }

    Color Painter::Fade(Color color) const
    {
        const float alpha{static_cast<float>(color.a) * std::clamp(mLayers.back().opacity, 0.f, 1.f)};
        color.a = static_cast<uint8_t>(std::lround(alpha));
        return color;
    }

    Vec2 Painter::Snap(Vec2 position) const
    {
        const float scale{GetTarget().scale};
        return {std::round(position.x * scale) / scale, std::round(position.y * scale) / scale};
    }

    Rect Painter::Snap(const Rect& rect) const
    {
        const Vec2 min{Snap(rect.Position())};
        const Vec2 max{Snap(rect.Position() + rect.Size())};
        return {min.x, min.y, max.x - min.x, max.y - min.y};
    }

    Vec2 Painter::ToUv(Vec2 texel) const
    {
        const auto texture{mFont.GetTexture()};
        return {texel.x / static_cast<float>(texture.width), texel.y / static_cast<float>(texture.height)};
    }

    void Painter::AddQuad(const Rect& rect, Vec2 uvMin, Vec2 uvMax, Color color)
    {
        AddQuad(rect, uvMin, uvMax, {color, color, color, color});
    }

    void Painter::AddQuad(const Rect& rect, Vec2 uvMin, Vec2 uvMax, const std::array<Color, 4>& corners)
    {
        const auto  base{static_cast<uint32_t>(GetTarget().vertices.size())};
        const float right{rect.x + rect.width};
        const float bottom{rect.y + rect.height};

        GetTarget().vertices.push_back({{rect.x, rect.y}, uvMin, corners[0]});
        GetTarget().vertices.push_back({{right, rect.y}, {uvMax.x, uvMin.y}, corners[1]});
        GetTarget().vertices.push_back({{right, bottom}, uvMax, corners[2]});
        GetTarget().vertices.push_back({{rect.x, bottom}, {uvMin.x, uvMax.y}, corners[3]});
        GetTarget().indices.insert(GetTarget().indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
}
