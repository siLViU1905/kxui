#include "DemoUi.h"

#include <cmath>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include <kxui/charts/ChartBuilder.h>

namespace demo
{
    namespace details
    {
        constexpr size_t kSampleCount{20000};

        // Slow waves with small and fast ones on top, so that there is something to find by zooming.
        std::vector<kxui::ChartPoint> make_signal(double phase)
        {
            std::vector<kxui::ChartPoint> points;
            points.reserve(kSampleCount);
            for (size_t i{}; i < kSampleCount; ++i)
            {
                const double time{static_cast<double>(i) / 1000.};
                points.push_back({
                    time, 20. + 6. * std::sin(time * 0.7 + phase) + 2. * std::sin(time * 2.3 + phase * 3.) + 0.25 * std::sin(time * 40.)
                });
            }
            return points;
        }
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildChartsPage()
    {
        kxui::Chart* signals{};
        auto         lines{
            kxui::chart()
            .Bind(signals)
            .Height(300.f)
            .Area("Inside", details::make_signal(0.))
            .Line("Outside", details::make_signal(2.))
            .XAxis({.title = "Time (s)"})
            .YAxis({.title = "Temperature (°C)"})
        };
        auto bars{
            kxui::chart()
            .Height(260.f)
            .Bars("2025", kxui::make_chart_points(std::vector{42., 55., 61., 48., 70., 82.}))
            .Bars("2026", kxui::make_chart_points(std::vector{51., 49., 73., 66., 85., 97.}))
            .XAxis({.categories = {"January", "February", "March", "April", "May", "June"}})
            .YAxis({.format = [](double value) { return std::format("{:.0f} k", value); }})
            .Zoom(kxui::ChartZoom::X)
        };

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(std::move(lines))
            .Child(kxui::row()
                .Child(kxui::button("Show everything").OnClick([signals] { signals->SetView({}); })))
            .Child(std::move(bars))
            .Child(kxui::label("The wheel zooms, also over the labels of a single axis. Drag to move, hold Shift and drag to zoom to "
                               "an area, and double-click to show everything. Click a name to hide its data.")
                .FontSize(14.f).TextColor({128, 136, 156}))
            .Build();
    }
}
