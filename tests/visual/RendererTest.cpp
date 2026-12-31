#include <algorithm>
#include <array>

#include <gtest/gtest.h>

#include "SoftwareRenderer.h"

namespace visual
{
    constexpr std::array<uint8_t, 1> kWhite{255};

    // Two triangles with a translucent color, which would show where they overlap or leave a gap.
    kxui::DrawData make_quad(const kxui::Rect& rect, const kxui::Rect& clip)
    {
        constexpr kxui::Color color{255, 255, 255, 128};

        kxui::DrawData drawData;
        drawData.displaySize = {16.f, 16.f};
        drawData.fontTexture = {kWhite, 1, 1, 1};
        for (const kxui::Vec2 corner : {
                 rect.Position(), kxui::Vec2{rect.x + rect.width, rect.y}, rect.Position() + rect.Size(),
                 kxui::Vec2{rect.x, rect.y + rect.height}
             })
            drawData.vertices.push_back({corner, {0.5f, 0.5f}, color});
        drawData.indices = {0, 1, 2, 0, 2, 3};
        drawData.commands.push_back({clip, kxui::TextureId::FontAtlas, 0, 6});
        return drawData;
    }

    TEST(SoftwareRenderer, FillsEveryPixelOnce)
    {
        const auto image{SoftwareRenderer{}.Render(make_quad({2.f, 3.f, 10.f, 10.f}, {0.f, 0.f, 16.f, 16.f}), {0, 0, 0})};
        ASSERT_EQ(image.pixels.size(), 256);
        EXPECT_EQ(std::ranges::count(image.pixels, kxui::Color{128, 128, 128}), 100);
        EXPECT_EQ(std::ranges::count(image.pixels, kxui::Color{0, 0, 0}), 156);
        EXPECT_EQ(image.pixels[3 * 16 + 2], (kxui::Color{128, 128, 128}));
    }

    TEST(SoftwareRenderer, StaysInsideOfTheClip)
    {
        const auto image{SoftwareRenderer{}.Render(make_quad({-50.f, -50.f, 100.f, 100.f}, {4.f, 4.f, 2.f, 3.f}), {0, 0, 0})};
        EXPECT_EQ(std::ranges::count(image.pixels, kxui::Color{128, 128, 128}), 6);
    }

    TEST(SoftwareRenderer, ComparesImages)
    {
        const Image image{2, 1, {{10, 10, 10}, {200, 0, 0}}};
        auto        other{image};
        other.pixels[0].g = 15;
        EXPECT_EQ(compare_images(image, other)->count, 0);
        other.pixels[1].b = 100;
        const auto difference{compare_images(image, other)};
        EXPECT_EQ(difference->count, 1);
        EXPECT_EQ(difference->image.pixels[1], (kxui::Color{255, 0, 0}));
        EXPECT_FALSE(compare_images(image, Image{1, 2, image.pixels}));
    }
}
