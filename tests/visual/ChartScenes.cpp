#include <cmath>
#include <vector>

#include <kxui/charts/ChartBuilder.h>

#include "VisualTest.h"

namespace visual
{
    TEST_F(VisualTest, Charts)
    {
        std::vector<kxui::ChartPoint> wave;
        std::vector<kxui::ChartPoint> cloud;
        for (int i{}; i <= 60; ++i)
        {
            const double x{i / 10.};
            wave.push_back({x, std::sin(x) * 3. + 1.});
            cloud.push_back({x, std::sin(x * 7.) * 2. + 2.});
        }
        Show(kxui::chart()
            .Area("Area", wave)
            .Line("Line", {{0., 4.}, {2., -1.}, {4., 3.}, {6., 0.}})
            .Scatter("Points", cloud)
            .XAxis({.title = "Time (s)"})
            .YAxis({.title = "Value"})
            .Grow());
        Check("chart_lines");

        Show(kxui::column()
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::chart()
                .Height(180.f)
                .Bars("2025", kxui::make_chart_points(std::vector{42., 55., 61.}))
                .Bars("2026", kxui::make_chart_points(std::vector{51., 49., 73.}))
                .XAxis({.categories = {"January", "February", "March"}}))
            .Child(kxui::chart()
                .Height(180.f)
                .Histogram("Requests", {{1., 3.}, {10., 200.}, {100., 45.}, {1000., 0.}})
                .XAxis({.logarithmic = true})
                .YAxis({.logarithmic = true})));
        MovePointer({300.f, 280.f});
        Check("chart_bars");
    }
}
