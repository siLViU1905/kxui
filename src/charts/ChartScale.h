#pragma once

#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "kxui/charts/ChartData.h"

namespace kxui::details
{
    // Larger values would overflow in calculations with ranges.
    bool is_usable(double value);

    // A single value gets some space around it.
    ChartRange make_range(double min, double max);

    // An axis is even in its own units, which are powers of ten when it is logarithmic and the values themselves otherwise.
    // Values that are not above zero become minus infinity on a logarithmic one.
    double     to_axis(double value, bool logarithmic);
    double     from_axis(double value, bool logarithmic);
    ChartRange to_axis(const ChartRange& range, bool logarithmic);
    ChartRange from_axis(const ChartRange& range, bool logarithmic);

    // Converts between the values of an axis and the screen. Double precision, because values that are far outside of a zoomed
    // view do not fit into a float.
    class AxisScale
    {
    public:
        AxisScale() = default;
        // The length is negative for an axis that points up.
        AxisScale(const ChartRange& range, double start, double length, bool logarithmic);

        const ChartRange& GetRange() const;
        // In the units of the axis.
        const ChartRange& GetAxisRange() const;
        bool              IsLogarithmic() const;
        // Whether a value has a place on the axis, inside of the range or not.
        bool              CanShow(double value) const;

        // Infinite for values that cannot be shown.
        double ToScreen(double value) const;
        double ToValue(double position) const;
        // Units of the axis per pixel, without the direction.
        double GetPixelSize() const;
        // Values per pixel around a value.
        double GetPixelSizeAt(double value) const;

    private:
        ChartRange mRange;
        ChartRange mAxisRange;
        double     mStart{};
        double     mLength{};
        bool       mLogarithmic{};
    };

    struct ScreenPoint
    {
        double x{};
        double y{};

        constexpr bool operator==(const ScreenPoint&) const = default;
    };

    // The smallest of 1, 2 or 5 times a power of ten that is at least minimum.
    double get_nice_step(double minimum);
    // The multiples of step inside of the range.
    std::vector<double> get_ticks(const ChartRange& range, double step);
    struct LogTick
    {
        double value{};
        // To the neighbors, for format_tick.
        double step{};
    };

    // Powers of ten, or also 2 and 5 times those, at least minimum pixels apart. Even steps where less than that is visible.
    std::vector<LogTick> get_log_ticks(const AxisScale& scale, double minimum);
    // With as many decimals as the step needs.
    std::string format_tick(double value, double step);
    // As exactly as the pointer can tell values apart, without zeros at the end.
    std::string format_value(double value, double pixelSize);

    // Moves the range into the limits. Not longer than them, and long enough for the precision of the values.
    ChartRange clamp_range(const ChartRange& range, const ChartRange& limits, bool logarithmic = false);

    // The part of the line inside of the rectangle, or nothing.
    std::optional<std::pair<ScreenPoint, ScreenPoint>> clip_line(ScreenPoint from, ScreenPoint to, const Rect& area);

    // Moves the parts of the line that are above or below the area to its edge, and cuts the ones at its sides. The line also
    // gets a point wherever it crosses base, so that the space between both can be filled. The points have to be sorted by x.
    std::vector<ScreenPoint> fit_line(std::span<const ScreenPoint> points, const Rect& area, double base);

    // Leaves out points that make no visible difference, so that the number depends on the width in pixels. The points have
    // to be sorted by x.
    std::vector<ScreenPoint> reduce_points(std::span<const ScreenPoint> points);
}
