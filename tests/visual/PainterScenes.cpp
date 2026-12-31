#include <array>
#include <functional>
#include <utility>

#include "VisualTest.h"

namespace visual
{
    class DrawingWidget : public kxui::Widget
    {
    public:
        explicit DrawingWidget(std::function<void(kxui::Painter&)> draw) : mDraw(std::move(draw)) {}

    protected:
        kxui::Vec2 MeasureContent(const kxui::LayoutContext& layout, float maxWidth) override { return {maxWidth, 100.f}; }
        void       PaintContent(kxui::Painter& painter) const override { mDraw(painter); }

    private:
        std::function<void(kxui::Painter&)> mDraw;
    };

    TEST_F(VisualTest, Painter)
    {
        Show(std::make_unique<DrawingWidget>([](kxui::Painter& painter)
        {
            constexpr kxui::Color red{222, 88, 88};
            constexpr kxui::Color green{46, 160, 90};
            constexpr kxui::Color blue{92, 140, 245};
            constexpr kxui::Color faded{92, 140, 245, 110};

            painter.FillRect({20.f, 20.f, 90.f, 60.f}, red, {20.f, 0.f, 20.f, 0.f});
            painter.StrokeRect({130.f, 20.f, 90.f, 60.f}, 3.f, green, 12.f);
            painter.DrawShadow({250.f, 25.f, 80.f, 50.f}, {.blur = 14.f}, 8.f);
            painter.FillGradient({250.f, 25.f, 80.f, 50.f}, {red, blue, green, red}, 8.f);
            painter.DrawImage({360.f, 20.f, 96.f, 72.f}, kPicture, {255, 255, 255}, 16.f);

            painter.DrawLine({20.f, 110.f}, {110.f, 160.f}, 4.f, blue);
            painter.DrawPolyline(std::array<kxui::Vec2, 4>{{{130.f, 160.f}, {160.f, 110.f}, {190.f, 160.f}, {220.f, 110.f}}}, 8.f, faded);
            painter.DrawBezier({250.f, 160.f}, {290.f, 80.f}, {300.f, 200.f}, {340.f, 110.f}, 3.f, green);
            painter.FillPolygon(std::array<kxui::Vec2, 3>{{{360.f, 160.f}, {405.f, 105.f}, {450.f, 160.f}}}, red);

            painter.FillCircle({50.f, 220.f}, 30.f, blue);
            painter.DrawCircle({130.f, 220.f}, 28.f, 5.f, green);
            const std::array<kxui::Vec2, 3> top{{{180.f, 220.f}, {230.f, 190.f}, {280.f, 225.f}}};
            const std::array<kxui::Vec2, 3> bottom{{{180.f, 250.f}, {230.f, 250.f}, {280.f, 250.f}}};
            painter.FillBetween(top, bottom, faded);

            painter.PushClip({310.f, 200.f, 60.f, 40.f});
            painter.FillCircle({340.f, 220.f}, 32.f, red);
            painter.PopClip();
            painter.PushLayer({390.f, 190.f}, 0.5f, 2.f);
            painter.FillRect({0.f, 0.f, 30.f, 30.f}, blue, 6.f);
            painter.DrawString({4.f, 5.f}, "x2", 14.f, {255, 255, 255});
            painter.PopLayer();

            for (int i{}; i <= static_cast<int>(kxui::IconId::Warning); ++i)
                kxui::paint_icon(painter, static_cast<kxui::IconId>(i), {20.f + static_cast<float>(i) * 21.f, 290.f, 18.f, 18.f},
                                 {230, 232, 238});
        }));
        Check("painter");
    }
}
