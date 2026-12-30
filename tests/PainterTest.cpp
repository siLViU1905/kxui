#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

namespace
{
    class PolygonWidget : public kxui::Widget
    {
    public:
        explicit PolygonWidget(std::vector<kxui::Vec2> points) : mPoints(std::move(points)) {}

    protected:
        kxui::Vec2 MeasureContent(const kxui::LayoutContext& layout, float maxWidth) override { return {100.f, 100.f}; }
        void       PaintContent(kxui::Painter& painter) const override { painter.FillPolygon(mPoints, {255, 0, 0}); }

    private:
        std::vector<kxui::Vec2> mPoints;
    };
}

TEST(Painter, FillsPolygonsInEitherOrder)
{
    const auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
    ASSERT_TRUE(context) << context.error().message;
    (*context)->SetDisplay({100.f, 100.f}, 1.f);

    std::vector<kxui::Vec2> square{{20.f, 20.f}, {60.f, 20.f}, {60.f, 60.f}, {20.f, 60.f}};
    for (int i{}; i < 2; ++i)
    {
        (*context)->SetRoot(std::make_unique<PolygonWidget>(square));
        (*context)->Update();

        // The opaque part ends half a pixel inside of the outline, and the transparent edge half a pixel outside.
        const auto& vertices{(*context)->GetDrawData().vertices};
        ASSERT_EQ(vertices.size(), 8);
        for (const auto& vertex : vertices)
        {
            const float margin{vertex.color.a == 0 ? -0.5f : 0.5f};
            const auto  isAt{[margin](float value)
            {
                return std::abs(value - (20.f + margin)) < 1e-3f || std::abs(value - (60.f - margin)) < 1e-3f;
            }};
            EXPECT_TRUE(isAt(vertex.position.x) && isAt(vertex.position.y));
        }
        std::ranges::reverse(square);
    }

    using Points = std::vector<kxui::Vec2>;
    // Nothing to fill.
    for (const auto& points : {Points{}, Points{{1.f, 1.f}, {9.f, 9.f}}, Points{{1.f, 1.f}, {5.f, 5.f}, {9.f, 9.f}}})
    {
        (*context)->SetRoot(std::make_unique<PolygonWidget>(points));
        (*context)->Update();
        EXPECT_TRUE((*context)->GetDrawData().vertices.empty());
    }
}

namespace
{
    class DrawingWidget : public kxui::Widget
    {
    public:
        explicit DrawingWidget(std::function<void(kxui::Painter&)> draw) : mDraw(std::move(draw)) {}

    protected:
        kxui::Vec2 MeasureContent(const kxui::LayoutContext& layout, float maxWidth) override { return {100.f, 100.f}; }
        void       PaintContent(kxui::Painter& painter) const override { mDraw(painter); }

    private:
        std::function<void(kxui::Painter&)> mDraw;
    };

    std::vector<kxui::DrawVertex> draw(std::function<void(kxui::Painter&)> function)
    {
        const auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        (*context)->SetDisplay({100.f, 100.f}, 1.f);
        (*context)->SetRoot(std::make_unique<DrawingWidget>(std::move(function)));
        (*context)->Update();
        return (*context)->GetDrawData().vertices;
    }

    float distance(kxui::Vec2 a, kxui::Vec2 b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }
}

TEST(Painter, JoinsPolylinesAtTheirCorners)
{
    const std::vector<kxui::Vec2> corner{{10.f, 10.f}, {50.f, 10.f}, {50.f, 10.f}, {50.f, 50.f}};
    const auto                    open{draw([&](kxui::Painter& painter) { painter.DrawPolyline(corner, 4.f, {255, 0, 0}); })};
    // The repeated point is skipped, and every other one has four edges.
    ASSERT_EQ(open.size(), 12);
    const auto isAt{[&open](kxui::Vec2 position)
    {
        return std::ranges::any_of(open, [position](const auto& vertex) { return distance(vertex.position, position) < 1e-3f; });
    }};
    EXPECT_TRUE(isAt({52.5f, 7.5f}));
    EXPECT_TRUE(isAt({47.5f, 12.5f}));

    EXPECT_TRUE(draw([](kxui::Painter& painter) { painter.DrawPolyline(std::vector<kxui::Vec2>(3), 4.f, {255, 0, 0}); }).empty());
}

TEST(Painter, DrawsCurvesAndCircles)
{
    const auto curve{draw([](kxui::Painter& painter)
    {
        painter.DrawBezier({10.f, 10.f}, {50.f, 10.f}, {50.f, 90.f}, {90.f, 90.f}, 2.f, {255, 0, 0});
    })};
    ASSERT_GT(curve.size(), 16);
    // The ends keep the direction of the control points.
    EXPECT_NEAR(curve.front().position.x, 10.f, 0.2f);
    EXPECT_NEAR(curve.back().position.x, 90.f, 0.2f);

    constexpr kxui::Vec2 kCenter{50.f, 50.f};
    const auto           ring{draw([=](kxui::Painter& painter) { painter.DrawCircle(kCenter, 20.f, 4.f, {255, 0, 0}); })};
    const auto           disc{draw([=](kxui::Painter& painter) { painter.FillCircle(kCenter, 20.f, {255, 0, 0}); })};
    ASSERT_FALSE(ring.empty() || disc.empty());
    for (const auto& vertex : ring)
        EXPECT_NEAR(distance(vertex.position, kCenter), 20.f, 2.7f);
    for (const auto& vertex : disc)
        EXPECT_NEAR(distance(vertex.position, kCenter), 20.f, 0.7f);
}

TEST(Painter, ScalesLayers)
{
    const auto bounds{[](const std::vector<kxui::DrawVertex>& vertices)
    {
        const auto [left, right]{std::ranges::minmax(vertices, {}, [](const auto& vertex) { return vertex.position.x; })};
        return kxui::Vec2{left.position.x, right.position.x};
    }};
    const auto scaled{[&](std::function<void(kxui::Painter&)> function)
    {
        return bounds(draw([&](kxui::Painter& painter)
        {
            painter.PushLayer({10.f, 10.f}, 1.f, 2.f);
            function(painter);
            painter.PopLayer();
        }));
    }};

    EXPECT_EQ(scaled([](kxui::Painter& painter) { painter.FillRect({5.f, 5.f, 20.f, 20.f}, {255, 0, 0}); }), (kxui::Vec2{20.f, 60.f}));
    const auto circle{scaled([](kxui::Painter& painter) { painter.FillCircle({20.f, 20.f}, 10.f, {255, 0, 0}); })};
    EXPECT_NEAR(circle.x, 29.5f, 0.1f);
    EXPECT_NEAR(circle.y, 70.5f, 0.1f);

    // Scaled text is twice as wide as it was measured, apart from the rounding of the last glyph.
    const auto text{[](kxui::Painter& painter) { painter.DrawString({}, "mmmmm", 8.f, {255, 0, 0}); }};
    const auto normal{bounds(draw(text))};
    const auto large{scaled(text)};
    EXPECT_NEAR(large.y - large.x, 2.f * (normal.y - normal.x), 3.f);
}

TEST(Painter, RoundsEachCornerOnItsOwn)
{
    constexpr kxui::Color kRed{255, 0, 0};
    const auto            reaches{[](const std::vector<kxui::DrawVertex>& vertices, kxui::Vec2 position)
    {
        return std::ranges::any_of(vertices, [position](const auto& vertex)
        {
            return vertex.color.a > 0 && distance(vertex.position, position) < 1.f;
        });
    }};
    const auto shape{draw([=](kxui::Painter& painter) { painter.FillRect({10.f, 10.f, 80.f, 60.f}, kRed, {20.f, 0.f, 0.f, 20.f}); })};
    EXPECT_FALSE(reaches(shape, {10.f, 10.f}));
    EXPECT_TRUE(reaches(shape, {90.f, 10.f}));
    EXPECT_TRUE(reaches(shape, {90.f, 70.f}));
    EXPECT_FALSE(reaches(shape, {10.f, 70.f}));

    // Radii that are too large share the edge, so the arcs meet at a quarter of it.
    const auto shrunk{draw([=](kxui::Painter& painter) { painter.FillRect({0.f, 0.f, 80.f, 80.f}, kRed, {100.f, 300.f, 0.f, 0.f}); })};
    EXPECT_TRUE(reaches(shrunk, {20.f, 0.f}));
    EXPECT_TRUE(reaches(shrunk, {80.f, 80.f}));
}

TEST(Painter, StrokesInsideOfTheRectangle)
{
    constexpr kxui::Rect kArea{10.f, 10.f, 60.f, 40.f};
    for (const auto& radii : {kxui::CornerRadii{}, kxui::CornerRadii{2.f}, kxui::CornerRadii{12.f, 0.f, 30.f, 1.f}})
    {
        const auto vertices{draw([&](kxui::Painter& painter) { painter.StrokeRect(kArea, 6.f, {255, 0, 0}, radii); })};
        ASSERT_FALSE(vertices.empty());
        for (const auto& vertex : vertices)
        {
            // Half a pixel of antialiasing on both sides.
            EXPECT_TRUE(kArea.Inset(kxui::Edges::all(-0.51f)).Contains(vertex.position));
            if (radii == kxui::CornerRadii{})
            {
                EXPECT_FALSE(kArea.Inset(kxui::Edges::all(6.51f)).Contains(vertex.position));
            }
        }
    }

    // A line wider than the rectangle fills it.
    EXPECT_EQ(draw([&](kxui::Painter& painter) { painter.StrokeRect(kArea, 50.f, {255, 0, 0}); }).size(), 4);
    EXPECT_TRUE(draw([&](kxui::Painter& painter) { painter.StrokeRect(kArea, 0.f, {255, 0, 0}); }).empty());
}

TEST(Painter, RoundsGradientsAndImages)
{
    constexpr kxui::Rect  kArea{10.f, 10.f, 80.f, 80.f};
    constexpr kxui::Color kTop{200, 0, 0};
    constexpr kxui::Color kBottom{0, 0, 200};
    const auto gradient{draw([=](kxui::Painter& painter) { painter.FillGradient(kArea, {kTop, kTop, kBottom, kBottom}, 20.f); })};
    ASSERT_GT(gradient.size(), 4);
    for (const auto& vertex : gradient)
        EXPECT_NEAR(vertex.color.b, std::clamp((vertex.position.y - 10.f) / 80.f, 0.f, 1.f) * 200.f, 1.1f);

    const auto image{draw([=](kxui::Painter& painter) { painter.DrawImage(kArea, kxui::TextureId{3}, {255, 255, 255}, 20.f); })};
    ASSERT_GT(image.size(), 4);
    for (const auto& vertex : image)
        EXPECT_NEAR(vertex.uv.x, std::clamp((vertex.position.x - 10.f) / 80.f, 0.f, 1.f), 1e-3f);
}

TEST(Painter, ShadowsFadeOut)
{
    constexpr kxui::Rect kArea{30.f, 30.f, 40.f, 40.f};
    const kxui::Shadow   shadow{.color = {0, 0, 0, 200}, .blur = 10.f, .offset = {0.f, 5.f}};
    const auto           vertices{draw([&](kxui::Painter& painter) { painter.DrawShadow(kArea, shadow, 6.f); })};
    ASSERT_FALSE(vertices.empty());
    const auto bottom{std::ranges::max(vertices, {}, [](const auto& vertex) { return vertex.position.y; })};
    EXPECT_NEAR(bottom.position.y, 85.f, 1e-3f);
    EXPECT_EQ(bottom.color.a, 0);
    EXPECT_EQ(std::ranges::max(vertices, {}, [](const auto& vertex) { return vertex.color.a; }).color.a, 200);

    // Without blur it is an ordinary rectangle.
    EXPECT_EQ(draw([&](kxui::Painter& painter) { painter.DrawShadow(kArea, {.blur = 0.f}); }).size(), 4);
    // A blur larger than the rectangle stays weak.
    const auto weak{draw([&](kxui::Painter& painter) { painter.DrawShadow({45.f, 45.f, 4.f, 4.f}, {.color = {0, 0, 0, 200}, .blur = 40.f}); })};
    EXPECT_LT(std::ranges::max(weak, {}, [](const auto& vertex) { return vertex.color.a; }).color.a, 130);
}
