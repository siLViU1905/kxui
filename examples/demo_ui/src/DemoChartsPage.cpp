#include "DemoUi.h"

#include <cmath>
#include <format>
#include <random>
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

        std::vector<double> make_durations()
        {
            std::mt19937                  random{3};
            std::lognormal_distribution<> duration{3.2, 0.35};
            std::vector<double>           values(5000);
            for (auto& value : values)
                value = duration(random);
            return values;
        }

        // Points around a line, always the same ones.
        std::vector<kxui::ChartPoint> make_cloud(uint32_t seed, double slope, double spread)
        {
            std::mt19937                  random{seed};
            std::normal_distribution<>    noise{0., spread};
            std::vector<kxui::ChartPoint> points;
            for (int i{}; i < 300; ++i)
            {
                const double height{170. + noise(random)};
                points.push_back({height, 65. + (height - 170.) * slope + noise(random) * 0.7});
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
        auto scatter{
            kxui::chart()
            .Height(260.f)
            .Scatter("First group", details::make_cloud(1, 0.9, 8.))
            .Scatter("Second group", details::make_cloud(2, 0.4, 5.))
            .XAxis({.title = "Height (cm)"})
            .YAxis({.title = "Weight (kg)"})
        };
        auto histogram{
            kxui::chart()
            .Height(260.f)
            .Histogram("Requests", kxui::make_chart_bins(details::make_durations(), 60))
            .XAxis({.title = "Duration (ms)"})
            .YAxis({.title = "Requests"})
        };
        auto logarithmic{
            kxui::chart()
            .Height(260.f)
            .Line("Copy", {{1., 90.}, {10., 100.}, {100., 180.}, {1000., 950.}, {10000., 9800.}, {100000., 104000.}})
            .Line("Move", {{1., 40.}, {10., 41.}, {100., 43.}, {1000., 60.}, {10000., 240.}, {100000., 2100.}})
            .XAxis({.title = "Elements", .logarithmic = true})
            .YAxis({.title = "Time (ns), both axes are logarithmic", .logarithmic = true})
        };

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(std::move(lines))
            .Child(kxui::row()
                .Child(kxui::button("Show everything").OnClick([signals] { signals->SetView({}); })))
            .Child(std::move(bars))
            .Child(std::move(scatter))
            .Child(std::move(histogram))
            .Child(std::move(logarithmic))
            .Child(kxui::label("The wheel zooms, also over the labels of a single axis. Drag to move, hold Shift and drag to zoom to "
                               "an area, and double-click to show everything. Click a name to hide its data.")
                .FontSize(14.f).TextColor({128, 136, 156}))
            .Build();
    }
}
