#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "kxui/Geometry.h"

namespace kxui
{
    struct ChartPoint
    {
        double x{};
        // A value that is not finite leaves a gap.
        double y{};

        constexpr bool operator==(const ChartPoint&) const = default;
    };

    // Numbers the values from 0, for data without its own x values.
    std::vector<ChartPoint> make_chart_points(std::span<const double> values);

    // Counts how many values fall into each part of their range, for ChartKind::Histogram. Without a number of bins, it follows
    // from the number of values, and the bins start at round values. Values that are not finite are left out.
    std::vector<ChartPoint> make_chart_bins(std::span<const double> values, size_t count = 0);

    enum class ChartKind : uint8_t
    {
        Line,
        // A line with the space down to zero filled.
        Area,
        // Points on their own, in any order.
        Scatter,
        // Start at zero. Several series share the space around a value of x side by side.
        Bars,
        // Bars without space between them. Each point is the start of a bin with its height, and the bin ends where the next
        // one starts. The last point only ends the bin before. See make_chart_bins.
        Histogram
    };

    struct ChartSeries
    {
        std::string             name;
        ChartKind               kind{ChartKind::Line};
        std::vector<ChartPoint> points;
        // Without one, the position of the series picks one of eight colors that suit the theme.
        std::optional<Color>    color;
        // Of the line.
        float                   width{2.f};
        // The user can change it in the legend.
        bool                    visible{true};
    };

    struct ChartRange
    {
        double min{};
        double max{};

        constexpr double Length() const { return max - min; }
        constexpr bool   operator==(const ChartRange&) const = default;
    };

    struct ChartAxis
    {
        std::string                        title;
        // Names for the values 0, 1, 2 and so on, instead of numbers. Only for the horizontal axis.
        std::vector<std::string>           categories;
        // Writes the values of the axis and of the tooltip.
        std::function<std::string(double)> format;
        // What the axis shows without zoom. Follows the data when empty.
        std::optional<ChartRange>          range;
        // Gives every power of ten the same space. Values that are not above zero have no place on it and leave a gap. Bars
        // and areas start at the lower edge. Not together with categories.
        bool                               logarithmic{};
    };

    // The visible part. An empty range shows everything, including data that is added later.
    struct ChartView
    {
        std::optional<ChartRange> x;
        std::optional<ChartRange> y;

        constexpr bool operator==(const ChartView&) const = default;
    };

    // Which axes the user can zoom and move.
    enum class ChartZoom : uint8_t
    {
        None,
        X,
        Y,
        Both
    };
}
