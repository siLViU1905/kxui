#include "ChartScale.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>

namespace kxui
{
    std::vector<ChartPoint> make_chart_points(std::span<const double> values)
    {
        std::vector<ChartPoint> points;
        points.reserve(values.size());
        for (const double value : values)
            points.push_back({static_cast<double>(points.size()), value});
        return points;
    }

    std::vector<ChartPoint> make_chart_bins(std::span<const double> values, size_t count)
    {
        // Tolerates rounding, so that a value at the start of a bin does not fall into the one before.
        constexpr double kTolerance{1e-9};

        double min{std::numeric_limits<double>::infinity()};
        double max{-min};
        size_t used{};
        for (const double value : values)
        {
            if (!details::is_usable(value))
                continue;
            min = std::min(min, value);
            max = std::max(max, value);
            ++used;
        }
        if (used == 0)
            return {};

        const auto range{details::make_range(min, max)};
        double     width{range.Length() / static_cast<double>(std::max<size_t>(1, count))};
        // The bins start at base plus multiples of width, which only stay round without a base.
        double     base{range.min};
        double     first{};
        if (count == 0)
        {
            // The rule of Sturges.
            width = details::get_nice_step(range.Length() / (std::ceil(std::log2(static_cast<double>(used))) + 1.));
            base = 0.;
            first = std::floor(range.min / width + kTolerance);
            count = static_cast<size_t>(std::floor(range.max / width + kTolerance) - first) + 1;
        }

        std::vector<ChartPoint> bins;
        for (size_t i{}; i <= count; ++i)
            bins.push_back({base + (first + static_cast<double>(i)) * width, 0.});
        for (const double value : values)
            if (details::is_usable(value))
            {
                const double index{std::floor((value - base) / width + kTolerance) - first};
                bins[static_cast<size_t>(std::clamp(index, 0., static_cast<double>(count - 1)))].y += 1.;
            }
        return bins;
    }
}

namespace kxui::details
{
    bool is_usable(double value)
    {
        // False for NaN as well.
        return std::abs(value) <= 1e300;
    }

    ChartRange make_range(double min, double max)
    {
        if (min > max)
            return {0., 1.};
        const double largest{std::max(std::abs(min), std::abs(max))};
        if (max - min > largest * 1e-12)
            return {min, max};
        const double space{std::max(0.5, largest * 0.05)};
        return {min - space, max + space};
    }

    double AxisScale::ToScreen(double value) const
    {
        return start + (value - range.min) / range.Length() * length;
    }

    double AxisScale::ToValue(double position) const
    {
        return length != 0. ? range.min + (position - start) / length * range.Length() : range.min;
    }

    double AxisScale::GetPixelSize() const
    {
        return length != 0. ? range.Length() / std::abs(length) : 0.;
    }

    double get_nice_step(double minimum)
    {
        const double power{std::pow(10., std::floor(std::log10(minimum)))};
        for (const double factor : {1., 2., 5.})
            // Tolerates rounding, so that 0.2 does not become 0.5.
            if (power * factor >= minimum * (1. - 1e-9))
                return power * factor;
        return power * 10.;
    }

    std::vector<double> get_ticks(const ChartRange& range, double step)
    {
        constexpr double kTolerance{1e-6};
        constexpr int    kMaxTicks{1000};

        std::vector<double> ticks;
        const double        first{std::ceil(range.min / step - kTolerance)};
        const double        last{std::floor(range.max / step + kTolerance)};
        for (int i{}; i < kMaxTicks && first + i <= last; ++i)
            // Adding zero turns -0 into 0.
            ticks.push_back((first + i) * step + 0.);
        return ticks;
    }

    std::string format_tick(double value, double step)
    {
        constexpr double kMaxPlain{1e9};
        constexpr double kMinPlain{1e-6};

        const int decimals{std::max(0, -static_cast<int>(std::floor(std::log10(step) + 1e-9)))};
        if (value == 0.)
            return "0";
        if (std::abs(value) < kMaxPlain && step >= kMinPlain)
            return std::format("{:.{}f}", value, decimals);
        // As many digits as it takes to tell neighbors apart.
        const int digits{static_cast<int>(std::ceil(std::log10(std::abs(value) / step) + 1e-9)) + 1};
        return std::format("{:.{}g}", value, std::clamp(digits, 1, std::numeric_limits<double>::max_digits10));
    }

    std::string format_value(double value, double pixelSize)
    {
        auto text{format_tick(value, pixelSize > 0. ? pixelSize / 10. : 1.)};
        if (text.contains('.') && !text.contains('e'))
        {
            text.erase(text.find_last_not_of('0') + 1);
            if (text.ends_with('.'))
                text.pop_back();
        }
        return text == "-0" ? "0" : text;
    }

    ChartRange clamp_range(const ChartRange& range, const ChartRange& limits)
    {
        constexpr double kMaxZoom{1e6};
        constexpr double kPrecision{1e-12};

        const double largest{std::max(std::abs(limits.min), std::abs(limits.max))};
        const double shortest{std::min(limits.Length(), std::max(limits.Length() / kMaxZoom, largest * kPrecision))};
        if (range.Length() >= limits.Length())
            return limits;

        const double length{std::max(range.Length(), shortest)};
        const double center{range.min + range.Length() / 2.};
        const double min{std::clamp(center - length / 2., limits.min, std::max(limits.min, limits.max - length))};
        return {min, min + length};
    }

    std::optional<std::pair<ScreenPoint, ScreenPoint>> clip_line(ScreenPoint from, ScreenPoint to, const Rect& area)
    {
        const double deltaX{to.x - from.x};
        const double deltaY{to.y - from.y};
        double       enter{0.};
        double       leave{1.};

        // For every side, how fast the line moves out through it and how far it is from it.
        const std::array<std::pair<double, double>, 4> sides{{
            {-deltaX, from.x - area.x}, {deltaX, area.x + area.width - from.x}, {-deltaY, from.y - area.y},
            {deltaY, area.y + area.height - from.y}
        }};
        for (const auto& [speed, distance] : sides)
        {
            if (speed == 0. && distance < 0.)
                return std::nullopt;
            if (speed < 0.)
                enter = std::max(enter, distance / speed);
            else if (speed > 0.)
                leave = std::min(leave, distance / speed);
        }
        if (enter > leave)
            return std::nullopt;

        // Points that stay have to keep their exact value, because lines are joined where they are equal.
        const auto at{[&](double progress) -> ScreenPoint { return {from.x + deltaX * progress, from.y + deltaY * progress}; }};
        return std::pair{enter > 0. ? at(enter) : from, leave < 1. ? at(leave) : to};
    }

    std::vector<ScreenPoint> fit_line(std::span<const ScreenPoint> points, const Rect& area, double base)
    {
        const double left{area.x};
        const double right{left + area.width};
        const double top{area.y};
        const double bottom{top + area.height};

        std::vector<ScreenPoint> result;
        const auto               add{[&](double x, double y)
        {
            const ScreenPoint point{std::clamp(x, left, right), std::clamp(y, top, bottom)};
            if (result.empty() || result.back() != point)
                result.push_back(point);
        }};
        for (size_t i{1}; i < points.size(); ++i)
        {
            const auto& from{points[i - 1]};
            const auto& to{points[i]};
            if (to.x < left || from.x > right)
                continue;

            // How far along the line it reaches each of them.
            std::array<double, 5> crossings{};
            size_t                count{};
            const auto            cross{[&](double start, double end, double value)
            {
                if ((start < value && end > value) || (start > value && end < value))
                    crossings[count++] = (value - start) / (end - start);
            }};
            cross(from.x, to.x, left);
            cross(from.x, to.x, right);
            for (const double level : {top, bottom, base})
                cross(from.y, to.y, level);
            std::ranges::sort(std::span{crossings}.first(count));

            const auto addVisible{[&](double x, double y)
            {
                constexpr double kTolerance{1e-3};
                if (x >= left - kTolerance && x <= right + kTolerance)
                    add(x, y);
            }};
            addVisible(from.x, from.y);
            for (const double progress : std::span{crossings}.first(count))
                addVisible(from.x + (to.x - from.x) * progress, from.y + (to.y - from.y) * progress);
            addVisible(to.x, to.y);
        }
        return result;
    }

    std::vector<ScreenPoint> reduce_points(std::span<const ScreenPoint> points)
    {
        std::vector<ScreenPoint> result;
        for (size_t begin{}; begin < points.size();)
        {
            // Of all points in the same column of pixels, only the ends and the extremes matter.
            const double column{std::floor(points[begin].x)};
            size_t       lowest{begin};
            size_t       highest{begin};
            size_t       end{begin};
            for (; end < points.size() && std::floor(points[end].x) == column; ++end)
            {
                if (points[end].y < points[lowest].y)
                    lowest = end;
                if (points[end].y > points[highest].y)
                    highest = end;
            }

            std::array<size_t, 4> kept{begin, lowest, highest, end - 1};
            std::ranges::sort(kept);
            for (size_t i{}; i < kept.size(); ++i)
                if (i == 0 || kept[i] != kept[i - 1])
                    result.push_back(points[kept[i]]);
            begin = end;
        }
        return result;
    }
}
