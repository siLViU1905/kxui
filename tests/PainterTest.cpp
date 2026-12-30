#include <algorithm>
#include <cmath>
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
