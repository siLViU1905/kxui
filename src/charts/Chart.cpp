#include "kxui/charts/Chart.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

#include "../Log.h"
#include "ChartScale.h"
#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float  kChartHeight{280.f};
        constexpr float  kChartWidth{480.f};
        // The space for labels grows in steps, so that the plot does not jitter while the view moves.
        constexpr float  kLabelStep{12.f};
        constexpr float  kMinTickDistance{80.f};
        constexpr float  kMinCategoryDistance{24.f};
        constexpr float  kDragDistance{4.f};
        constexpr float  kPanStep{40.f};
        constexpr double kZoomStep{1.15};
        // The free space above and below the data.
        constexpr double kMargin{0.05};

        // Neighbors stay apart with color blindness too, as long as the order stays the same.
        constexpr std::array<Color, 8> kDarkColors{{
            {51, 140, 237}, {231, 102, 36}, {0, 168, 136}, {210, 142, 5}, {226, 77, 139}, {10, 172, 35}, {152, 135, 239},
            {235, 98, 99}
        }};
        constexpr std::array<Color, 8> kLightColors{{
            {37, 125, 224}, {244, 114, 48}, {0, 184, 148}, {242, 166, 0}, {238, 127, 172}, {0, 138, 23}, {106, 76, 226},
            {236, 70, 71}
        }};

        struct ChartTick
        {
            double      value{};
            std::string text;
            float       width{};
        };

        struct LegendItem
        {
            size_t series{};
            Rect   bounds;
        };

        struct ChartFrame
        {
            Rect                    plot;
            AxisScale               x;
            AxisScale               y;
            std::vector<ChartTick>  xTicks;
            std::vector<ChartTick>  yTicks;
            std::vector<LegendItem> legend;
            // Positions of the axis titles.
            Vec2                    xTitle;
            Vec2                    yTitle;
            float                   fontSize{};
            float                   lineHeight{};

            // Too small to show anything.
            bool IsEmpty() const
            {
                return plot.width < 1.f || plot.height < 1.f;
            }
        };

        // What the tooltip shows.
        struct ChartHover
        {
            struct Point
            {
                size_t     series{};
                ChartPoint point;
            };

            double                    x{};
            std::vector<Point>        points;
            // Of the first histogram.
            std::optional<ChartRange> bin;
        };

        // Static, because the other libraries have helpers with the same names.
        static bool is_valid(const std::optional<ChartRange>& range, bool logarithmic = false)
        {
            return range && is_usable(range->min) && is_usable(range->max) && range->min < range->max &&
                   (!logarithmic || range->min > 0.);
        }

        static void sort_points(std::vector<ChartPoint>& points)
        {
            std::erase_if(points, [](const ChartPoint& point) { return !is_usable(point.x); });
            if (!std::ranges::is_sorted(points, {}, &ChartPoint::x))
                std::ranges::stable_sort(points, {}, &ChartPoint::x);
        }

        static std::span<const ChartPoint> get_points_between(const std::vector<ChartPoint>& points, double min, double max)
        {
            const auto first{std::ranges::lower_bound(points, min, {}, &ChartPoint::x)};
            const auto last{std::ranges::upper_bound(points, max, {}, &ChartPoint::x)};
            return first < last ? std::span{first, last} : std::span<const ChartPoint>{};
        }

        // The point at x, or as close to it as the screen can show.
        static const ChartPoint* find_point(const std::vector<ChartPoint>& points, double x, double tolerance)
        {
            const ChartPoint* best{};
            for (const auto& point : get_points_between(points, x - tolerance, x + tolerance))
                if (is_usable(point.y) && (!best || std::abs(point.x - x) < std::abs(best->x - x)))
                    best = &point;
            return best;
        }

        // The points between gaps on the screen, with one more on each side for the lines that lead out of the view.
        static std::vector<std::vector<ScreenPoint>> get_runs(const ChartSeries& series, const AxisScale& x, const AxisScale& y)
        {
            const auto& points{series.points};
            auto        first{std::ranges::lower_bound(points, x.GetRange().min, {}, &ChartPoint::x)};
            auto        end{std::ranges::upper_bound(points, x.GetRange().max, {}, &ChartPoint::x)};
            if (first != points.begin())
                --first;
            if (end != points.end())
                ++end;

            std::vector<std::vector<ScreenPoint>> runs;
            bool                                  connected{};
            for (auto point{first}; point != end; ++point)
            {
                if (!x.CanShow(point->x) || !y.CanShow(point->y))
                {
                    connected = false;
                    continue;
                }
                if (!std::exchange(connected, true))
                    runs.emplace_back();
                runs.back().push_back({x.ToScreen(point->x), y.ToScreen(point->y)});
            }
            return runs;
        }

        static bool has_line(const ChartSeries& series)
        {
            return series.kind == ChartKind::Line || series.kind == ChartKind::Area;
        }

        static Vec2 to_vec2(ScreenPoint point)
        {
            return {static_cast<float>(point.x), static_cast<float>(point.y)};
        }

        // The visible values and those at a distance from them, in the units of the axis.
        static ChartRange widen(const AxisScale& scale, double distance)
        {
            const auto& range{scale.GetAxisRange()};
            return from_axis({range.min - distance, range.max + distance}, scale.IsLogarithmic());
        }

        // The index of the bin around x, if it has a height.
        static std::optional<size_t> find_bin(const std::vector<ChartPoint>& bins, double x)
        {
            const auto after{std::ranges::upper_bound(bins, x, {}, &ChartPoint::x)};
            if (after == bins.begin() || after == bins.end() || !is_usable(std::prev(after)->y))
                return std::nullopt;
            return static_cast<size_t>(after - bins.begin()) - 1;
        }

        // Draws bars that share a column of pixels as one.
        class ThinBars
        {
        public:
            ThinBars(Painter& painter, Color color) : mPainter(painter), mColor(color) {}

            void Add(const Rect& bar)
            {
                if (!mPending || mPending->x != bar.x)
                {
                    Flush();
                    mPending = bar;
                    return;
                }
                const float top{std::min(mPending->y, bar.y)};
                mPending->height = std::max(mPending->y + mPending->height, bar.y + bar.height) - top;
                mPending->y = top;
            }

            void Flush()
            {
                if (mPending)
                    mPainter.FillRect(*std::exchange(mPending, {}), mColor);
            }

        private:
            Painter&            mPainter;
            Color               mColor;
            std::optional<Rect> mPending;
        };

        static Color fade(Color color, float opacity)
        {
            color.a = static_cast<uint8_t>(std::lround(static_cast<float>(color.a) * opacity));
            return color;
        }

        static bool is_dark(Color color)
        {
            return color.r * 299 + color.g * 587 + color.b * 114 < 128 * 1000;
        }

        // Where a line around this position starts, on whole units so that it stays sharp.
        static float align_line(float position, float width)
        {
            return std::round(position - (width - 1.f) / 2.f);
        }

        static Rect make_area(Vec2 a, Vec2 b)
        {
            return {std::min(a.x, b.x), std::min(a.y, b.y), std::abs(a.x - b.x), std::abs(a.y - b.y)};
        }

        static Vec2 clamp_to(const Rect& area, Vec2 point)
        {
            return {
                std::clamp(point.x, area.x, area.x + area.width), std::clamp(point.y, area.y, area.y + area.height)
            };
        }

        static std::string describe_x(const ChartAxis& axis, const AxisScale& scale, double value)
        {
            if (const double index{std::round(value)};
                index == value && index >= 0. && index < static_cast<double>(axis.categories.size()))
                return axis.categories[static_cast<size_t>(index)];
            return axis.format ? axis.format(value) : format_value(value, scale.GetPixelSizeAt(value));
        }

        static std::string describe_y(const ChartAxis& axis, const AxisScale& scale, double value)
        {
            return axis.format ? axis.format(value) : format_value(value, scale.GetPixelSizeAt(value));
        }
    }

    Chart::Chart() : mZoom(ChartZoom::Both),
                     mHeight(details::kChartHeight),
                     mGesture(Gesture::None),
                     mDoubleClicked(false)
    {
    }

    std::span<const ChartSeries> Chart::GetSeries() const
    {
        return mSeries;
    }

    void Chart::SetSeries(std::vector<ChartSeries> series)
    {
        mSeries = std::move(series);
        for (auto& entry : mSeries)
            details::sort_points(entry.points);
        mHoveredItem.reset();
        mPressedItem.reset();
        InvalidateData();
    }

    size_t Chart::AddSeries(ChartSeries series)
    {
        details::sort_points(series.points);
        mSeries.push_back(std::move(series));
        InvalidateData();
        return mSeries.size() - 1;
    }

    bool Chart::SetPoints(size_t series, std::vector<ChartPoint> points)
    {
        if (series >= mSeries.size())
        {
            KXUI_LOG(Warning, "charts", "Points were ignored, because there is no series {}", series);
            return false;
        }

        details::sort_points(points);
        mSeries[series].points = std::move(points);
        InvalidateData();
        return true;
    }

    bool Chart::AddPoint(size_t series, ChartPoint point, size_t maxPoints)
    {
        if (series >= mSeries.size())
        {
            KXUI_LOG(Warning, "charts", "A point was ignored, because there is no series {}", series);
            return false;
        }

        auto& points{mSeries[series].points};
        if (details::is_usable(point.x))
            points.insert(std::ranges::upper_bound(points, point.x, {}, &ChartPoint::x), point);
        if (maxPoints > 0 && points.size() > maxPoints)
            points.erase(points.begin(), points.end() - static_cast<std::ptrdiff_t>(maxPoints));
        InvalidateData();
        return true;
    }

    bool Chart::SetSeriesVisible(size_t series, bool visible)
    {
        if (series >= mSeries.size())
            return false;

        if (std::exchange(mSeries[series].visible, visible) != visible)
            InvalidateData();
        return true;
    }

    void Chart::SetXAxis(ChartAxis axis)
    {
        mXAxis = std::move(axis);
        InvalidateData();
    }

    void Chart::SetYAxis(ChartAxis axis)
    {
        mYAxis = std::move(axis);
        InvalidateData();
    }

    const ChartView& Chart::GetView() const
    {
        return mView;
    }

    void Chart::SetView(const ChartView& view)
    {
        const ChartView valid{
            .x = details::is_valid(view.x) ? view.x : std::nullopt, .y = details::is_valid(view.y) ? view.y : std::nullopt
        };
        if (mView == valid)
            return;

        mView = valid;
        InvalidatePaint();
    }

    ChartRange Chart::GetVisibleX() const
    {
        const auto limits{GetLimitsX()};
        return mView.x ? details::clamp_range(*mView.x, limits, IsLogX()) : limits;
    }

    ChartRange Chart::GetVisibleY() const
    {
        const auto limits{GetLimitsY()};
        return mView.y ? details::clamp_range(*mView.y, limits, IsLogY()) : limits;
    }

    void Chart::SetZoom(ChartZoom zoom)
    {
        mZoom = zoom;
    }

    void Chart::SetLegend(std::optional<bool> visible)
    {
        mLegend = visible;
        InvalidatePaint();
    }

    void Chart::SetHeight(float height)
    {
        mHeight = height;
        InvalidateLayout();
    }

    void Chart::SetOnViewChange(OnViewChange onViewChange)
    {
        mOnViewChange = std::move(onViewChange);
    }

    Rect Chart::GetPlotArea() const
    {
        return GetContext() ? CreateFrame().plot : Rect{};
    }

    CursorShape Chart::GetCursorShape() const
    {
        return mHoveredItem ? CursorShape::Hand : CursorShape::Arrow;
    }

    Vec2 Chart::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return {std::min(maxWidth, details::kChartWidth), mHeight};
    }

    void Chart::InvalidateData()
    {
        mExtent.reset();
        InvalidatePaint();
    }

    bool Chart::CanZoom(ChartZoom axis) const
    {
        return mZoom == ChartZoom::Both || mZoom == axis;
    }

    bool Chart::IsLogX() const
    {
        return mXAxis.logarithmic && mXAxis.categories.empty();
    }

    bool Chart::IsLogY() const
    {
        return mYAxis.logarithmic;
    }

    const Chart::Extent& Chart::GetExtent() const
    {
        if (mExtent)
            return *mExtent;

        constexpr double kInfinity{std::numeric_limits<double>::infinity()};

        // In the units of the axes, which leaves the same space on a logarithmic one.
        const bool          logX{IsLogX()};
        const bool          logY{IsLogY()};
        ChartRange          x{kInfinity, -kInfinity};
        ChartRange          y{kInfinity, -kInfinity};
        std::vector<double> positions;
        bool                fromZero{};
        bool                hasScatter{};
        for (const auto& series : mSeries)
        {
            if (!series.visible || series.points.empty())
                continue;
            for (const auto& point : series.points)
                if (const double position{details::to_axis(point.x, logX)}; std::isfinite(position))
                {
                    x.min = std::min(x.min, position);
                    x.max = std::max(x.max, position);
                    if (series.kind == ChartKind::Bars)
                        positions.push_back(position);
                }
            // The last point of a histogram has no height.
            const std::span heights{series.points};
            for (const auto& point : heights.first(heights.size() - (series.kind == ChartKind::Histogram ? 1 : 0)))
                if (const double position{details::to_axis(point.y, logY)}; details::is_usable(position))
                {
                    y.min = std::min(y.min, position);
                    y.max = std::max(y.max, position);
                }
            fromZero |= series.kind != ChartKind::Line && series.kind != ChartKind::Scatter;
            hasScatter |= series.kind == ChartKind::Scatter;
        }

        Extent extent;
        if (!positions.empty())
        {
            std::ranges::sort(positions);
            double distance{kInfinity};
            for (size_t i{1}; i < positions.size(); ++i)
                if (positions[i] > positions[i - 1])
                    distance = std::min(distance, positions[i] - positions[i - 1]);
            if (distance == kInfinity)
                distance = 1.;
            extent.barDistance = distance;
            x.min = std::min(x.min, positions.front() - distance / 2.);
            x.max = std::max(x.max, positions.back() + distance / 2.);
        }
        if (fromZero && !logY)
        {
            y.min = std::min(y.min, 0.);
            y.max = std::max(y.max, 0.);
        }

        extent.x = details::make_range(x.min, x.max);
        extent.y = details::make_range(y.min, y.max);
        if (hasScatter)
        {
            // Points at the sides would be cut in half.
            const double space{extent.x.Length() * details::kMargin};
            extent.x = {extent.x.min - space, extent.x.max + space};
        }
        const double margin{extent.y.Length() * details::kMargin};
        // What starts at zero stands on the edge.
        if (!fromZero || logY || extent.y.min < 0.)
            extent.y.min -= margin;
        if (!fromZero || logY || extent.y.max > 0.)
            extent.y.max += margin;
        // There is no zero to start at, but the smallest value should be visible as well.
        if (fromZero && logY)
            extent.y.min -= std::log10(2.);
        extent.x = details::from_axis(extent.x, logX);
        extent.y = details::from_axis(extent.y, logY);
        return mExtent.emplace(extent);
    }

    ChartRange Chart::GetLimitsX() const
    {
        return details::is_valid(mXAxis.range, IsLogX()) ? *mXAxis.range : GetExtent().x;
    }

    ChartRange Chart::GetLimitsY() const
    {
        return details::is_valid(mYAxis.range, IsLogY()) ? *mYAxis.range : GetExtent().y;
    }

    details::ChartFrame Chart::CreateFrame() const
    {
        const auto          layout{GetLayoutContext()};
        const auto&         style{layout.GetTheme().modules.Get<ChartStyle>()};
        const Rect          area{GetBounds().Inset(Edges::all(style.padding))};
        details::ChartFrame frame;
        frame.fontSize = layout.GetTheme().fontSize * style.fontScale;
        frame.lineHeight = layout.MeasureText("", frame.fontSize).y;
        const auto getWidth{[&](std::string_view text) { return layout.MeasureText(text, frame.fontSize).x; }};

        float top{area.y};
        if (mLegend.value_or(mSeries.size() > 1) && !mSeries.empty())
        {
            Vec2 position{area.x, top};
            for (size_t i{}; i < mSeries.size(); ++i)
            {
                const float width{style.swatchWidth + style.swatchGap + getWidth(mSeries[i].name)};
                if (position.x > area.x && position.x + width > area.x + area.width)
                    position = {area.x, position.y + frame.lineHeight + 4.f};
                frame.legend.push_back({i, {position.x, position.y, width, frame.lineHeight}});
                position.x += width + style.legendGap;
            }
            top = position.y + frame.lineHeight + style.padding;
        }
        if (!mYAxis.title.empty())
        {
            frame.yTitle = {area.x, top};
            top += frame.lineHeight + style.labelGap;
        }
        else
            // Half of the label at the top reaches over the plot.
            top += frame.lineHeight / 2.f;

        float bottom{area.y + area.height};
        if (!mXAxis.title.empty())
        {
            bottom -= frame.lineHeight;
            frame.xTitle.y = bottom;
            bottom -= 4.f;
        }
        bottom -= frame.lineHeight + style.labelGap;

        frame.plot = {area.x, top, area.width, bottom - top};
        if (frame.IsEmpty())
        {
            frame.plot = {area.x, top, 0.f, 0.f};
            return frame;
        }

        frame.y = {GetVisibleY(), bottom, top - bottom, IsLogY()};
        const double yDistance{frame.lineHeight * 2.5};
        float        labelWidth{};
        const auto   addY{[&](double value, double step)
        {
            auto        text{mYAxis.format ? mYAxis.format(value) : details::format_tick(value, step)};
            const float width{getWidth(text)};
            labelWidth = std::max(labelWidth, width);
            frame.yTicks.push_back({value, std::move(text), width});
        }};
        if (IsLogY())
            for (const auto& [value, step] : details::get_log_ticks(frame.y, yDistance))
                addY(value, step);
        else
        {
            const double step{details::get_nice_step(frame.y.GetPixelSize() * yDistance)};
            for (const double value : details::get_ticks(frame.y.GetRange(), step))
                addY(value, step);
        }
        labelWidth = std::ceil(labelWidth / details::kLabelStep) * details::kLabelStep + style.labelGap;
        frame.plot.x += labelWidth;
        frame.plot.width -= labelWidth;
        if (frame.IsEmpty())
        {
            frame.plot.width = 0.f;
            return frame;
        }

        frame.x = {GetVisibleX(), frame.plot.x, frame.plot.width, IsLogX()};
        frame.xTitle.x = frame.plot.x + (frame.plot.width - getWidth(mXAxis.title)) / 2.f;
        if (IsLogX())
        {
            AddLogTicks(frame);
            return frame;
        }

        const auto& categories{mXAxis.categories};
        double      xStep{
            details::get_nice_step(frame.x.GetPixelSize() *
                                   (categories.empty() ? details::kMinTickDistance : details::kMinCategoryDistance))
        };
        if (!categories.empty())
            xStep = std::max(1., xStep);
        // Takes larger steps until the labels fit next to each other.
        while (true)
        {
            float widest{};
            frame.xTicks.clear();
            for (const double value : details::get_ticks(frame.x.GetRange(), xStep))
            {
                if (!categories.empty() && (value < 0. || value >= static_cast<double>(categories.size())))
                    continue;
                auto text{
                    !categories.empty() ? categories[static_cast<size_t>(value)]
                    : mXAxis.format     ? mXAxis.format(value)
                                        : details::format_tick(value, xStep)
                };
                const float width{getWidth(text)};
                widest = std::max(widest, width);
                frame.xTicks.push_back({value, std::move(text), width});
            }
            if (frame.xTicks.size() < 2 || widest + style.padding <= xStep / frame.x.GetPixelSize())
                return frame;
            xStep = details::get_nice_step(xStep * 1.1);
        }
    }

    void Chart::AddLogTicks(details::ChartFrame& frame) const
    {
        const auto  layout{GetLayoutContext()};
        const float gap{layout.GetTheme().modules.Get<ChartStyle>().padding};
        // Takes larger steps until the labels fit next to each other.
        for (double distance{details::kMinTickDistance};; distance *= 1.5)
        {
            bool   fits{true};
            double free{-std::numeric_limits<double>::infinity()};
            frame.xTicks.clear();
            for (const auto& [value, step] : details::get_log_ticks(frame.x, distance))
            {
                auto         text{mXAxis.format ? mXAxis.format(value) : details::format_tick(value, step)};
                const float  width{layout.MeasureText(text, frame.fontSize).x};
                const double left{frame.x.ToScreen(value) - width / 2.f};
                fits &= left >= free;
                free = left + width + gap;
                frame.xTicks.push_back({value, std::move(text), width});
            }
            if (fits || distance > frame.plot.width)
                return;
        }
    }

    std::optional<size_t> Chart::FindLegendItem(const details::ChartFrame& frame, Vec2 position) const
    {
        for (const auto& [series, bounds] : frame.legend)
            if (bounds.Inset(Edges::all(-3.f)).Contains(position))
                return series;
        return std::nullopt;
    }

    std::optional<details::ChartHover> Chart::FindScatterHover(const details::ChartFrame& frame) const
    {
        constexpr double kMinReach{8.};

        const auto                         theme{GetTheme()};
        double                             distance{std::max<double>(kMinReach, theme.modules.Get<ChartStyle>().scatterRadius)};
        const double                       from{frame.x.ToValue(mPointer->x - distance)};
        const double                       to{frame.x.ToValue(mPointer->x + distance)};
        std::optional<details::ChartHover> hover;
        for (size_t i{}; i < mSeries.size(); ++i)
        {
            if (!mSeries[i].visible || mSeries[i].kind != ChartKind::Scatter)
                continue;
            for (const auto& point : details::get_points_between(mSeries[i].points, from, to))
            {
                const double length{std::hypot(frame.x.ToScreen(point.x) - mPointer->x, frame.y.ToScreen(point.y) - mPointer->y)};
                if (!frame.y.CanShow(point.y) || length > distance)
                    continue;
                distance = length;
                hover = details::ChartHover{.x = point.x, .points = {{i, point}}};
            }
        }
        return hover;
    }

    std::optional<details::ChartHover> Chart::FindHover(const details::ChartFrame& frame) const
    {
        if (!mPointer || mGesture != Gesture::None || !frame.plot.Contains(*mPointer))
            return std::nullopt;
        if (auto hover{FindScatterHover(frame)})
            return hover;

        const double          pointer{frame.x.ToValue(mPointer->x)};
        const auto            getDistance{[&](double x) { return std::abs(frame.x.ToScreen(x) - mPointer->x); }};
        std::optional<double> best;
        const auto            offer{[&](const ChartPoint& point)
        {
            const bool visible{point.x >= frame.x.GetRange().min && point.x <= frame.x.GetRange().max};
            if (visible && (!best || getDistance(point.x) < getDistance(*best)))
                best = point.x;
        }};
        const auto hasValue{[&frame](const ChartPoint& point) { return frame.x.CanShow(point.x) && frame.y.CanShow(point.y); }};
        for (const auto& series : mSeries)
        {
            if (!series.visible || series.kind == ChartKind::Scatter || series.kind == ChartKind::Histogram)
                continue;
            // The closest points with a value on both sides.
            const auto middle{std::ranges::lower_bound(series.points, pointer, {}, &ChartPoint::x)};
            if (const auto after{std::find_if(middle, series.points.end(), hasValue)}; after != series.points.end())
                offer(*after);
            const auto before{std::find_if(std::reverse_iterator{middle}, series.points.rend(), hasValue)};
            if (before != series.points.rend())
                offer(*before);
        }

        details::ChartHover hover{.x = best.value_or(pointer)};
        for (size_t i{}; i < mSeries.size(); ++i)
        {
            const auto& [name, kind, points, color, width, visible]{mSeries[i]};
            if (!visible || kind == ChartKind::Scatter)
                continue;
            if (kind != ChartKind::Histogram)
            {
                if (const auto* point{details::find_point(points, hover.x, frame.x.GetPixelSizeAt(hover.x) / 2.)})
                    hover.points.push_back({i, *point});
            }
            else if (const auto bin{details::find_bin(points, hover.x)})
            {
                hover.points.push_back({i, points[*bin]});
                if (!best && !hover.bin)
                    hover.bin = ChartRange{points[*bin].x, points[*bin + 1].x};
            }
        }
        return hover.points.empty() ? std::nullopt : std::optional{std::move(hover)};
    }

    void Chart::HandleInteractionChanged()
    {
        Control::HandleInteractionChanged();
        if (!IsPressed())
        {
            mGesture = Gesture::None;
            mPressedItem.reset();
        }
        if (!IsHovered())
        {
            mPointer.reset();
            mHoveredItem.reset();
        }
        InvalidatePaint();
    }

    void Chart::HandleHover(Vec2 position)
    {
        mPointer = position;
        mHoveredItem = FindLegendItem(CreateFrame(), position);
        InvalidatePaint();
    }

    void Chart::HandlePress(Vec2 position, int clickCount)
    {
        const auto frame{CreateFrame()};
        mPointer = position;
        mGestureStart = position;
        mDoubleClicked = clickCount == 2;
        mPressedItem = FindLegendItem(frame, position);
        if (mPressedItem)
            mGesture = Gesture::Toggle;
        else if (mZoom == ChartZoom::None)
            mGesture = Gesture::None;
        else if (GetContext()->GetPressModifiers().shift && frame.plot.Contains(position))
            mGesture = Gesture::SelectArea;
        else
            mGesture = Gesture::Move;
        InvalidatePaint();
    }

    void Chart::HandleDrag(Vec2 position)
    {
        const Vec2 moved{position - mGestureStart};
        if (std::hypot(moved.x, moved.y) >= details::kDragDistance)
            mDoubleClicked = false;
        const auto previous{std::exchange(mPointer, position)};
        if (mGesture == Gesture::Move && previous)
            HandlePan(position - *previous);
        InvalidatePaint();
    }

    void Chart::HandleRelease(Vec2 position)
    {
        HandleDrag(position);
        switch (std::exchange(mGesture, Gesture::None))
        {
            case Gesture::Toggle:
                if (const auto item{std::exchange(mPressedItem, {})}; item && FindLegendItem(CreateFrame(), position) == item)
                    SetSeriesVisible(*item, !mSeries[*item].visible);
                break;
            case Gesture::SelectArea:
                ZoomToArea();
                break;
            case Gesture::Move:
                // Only now, because two quick drags from the same place are no double click.
                if (mDoubleClicked)
                    ChangeView({});
                break;
            case Gesture::None:
                break;
        }
    }

    bool Chart::HandlesDragging() const
    {
        return true;
    }

    bool Chart::HandlesPanning() const
    {
        return mZoom != ChartZoom::None;
    }

    void Chart::HandlePan(Vec2 delta)
    {
        const auto frame{CreateFrame()};
        if (frame.IsEmpty())
            return;

        auto       view{mView};
        const auto move{[](const details::AxisScale& scale, double pixels)
        {
            const auto&  range{scale.GetAxisRange()};
            const double distance{pixels * scale.GetPixelSize()};
            return details::from_axis({range.min + distance, range.max + distance}, scale.IsLogarithmic());
        }};
        // Without zoom there is nowhere to go.
        if (view.x && CanZoom(ChartZoom::X))
            view.x = move(frame.x, -delta.x);
        if (view.y && CanZoom(ChartZoom::Y))
            view.y = move(frame.y, delta.y);
        ChangeView(view);
    }

    bool Chart::HandleScroll(Vec2 lines)
    {
        const auto pointer{GetContext()->GetMousePosition()};
        const auto frame{CreateFrame()};
        if (!pointer || frame.IsEmpty())
            return false;

        const Vec2 position{FromWindow(*pointer)};
        // Over the labels of one axis, the other one stays.
        const bool zoomsX{CanZoom(ChartZoom::X) && position.x >= frame.plot.x};
        const bool zoomsY{CanZoom(ChartZoom::Y) && position.y < frame.plot.y + frame.plot.height};
        if (position.y < frame.plot.y || (!zoomsX && !zoomsY))
            return false;

        const double factor{std::pow(details::kZoomStep, lines.y)};
        if (lines.y != 0.f)
            ZoomAt(frame, position, zoomsX ? factor : 1., zoomsY ? factor : 1.);
        if (lines.x != 0.f)
            HandlePan({lines.x * details::kPanStep, 0.f});
        return true;
    }

    bool Chart::HandleKey(const KeyPressed& event)
    {
        if (event.key == Key::Escape && mGesture == Gesture::SelectArea)
        {
            mGesture = Gesture::None;
            InvalidatePaint();
            return true;
        }
        if (mZoom == ChartZoom::None || event.shortcut || event.alt)
            return false;

        const auto zoom{[this](double factor)
        {
            const auto frame{CreateFrame()};
            if (!frame.IsEmpty())
                ZoomAt(frame, frame.plot.Position() + frame.plot.Size() * 0.5f, CanZoom(ChartZoom::X) ? factor : 1.,
                       CanZoom(ChartZoom::Y) ? factor : 1.);
        }};
        switch (event.key)
        {
            case Key::Equal: zoom(details::kZoomStep); return true;
            case Key::Minus: zoom(1. / details::kZoomStep); return true;
            case Key::Home: ChangeView({}); return true;
            case Key::Left: HandlePan({details::kPanStep, 0.f}); return true;
            case Key::Right: HandlePan({-details::kPanStep, 0.f}); return true;
            case Key::Up: HandlePan({0.f, details::kPanStep}); return true;
            case Key::Down: HandlePan({0.f, -details::kPanStep}); return true;
            default:
                return false;
        }
    }

    void Chart::ZoomAt(const details::ChartFrame& frame, Vec2 position, double factorX, double factorY)
    {
        const auto zoom{[](std::optional<ChartRange>& view, const details::AxisScale& scale, double at, double factor)
        {
            if (factor == 1.)
                return;
            const bool       logarithmic{scale.IsLogarithmic()};
            const auto&      range{scale.GetAxisRange()};
            const double     anchor{std::clamp(details::to_axis(scale.ToValue(at), logarithmic), range.min, range.max)};
            const ChartRange zoomed{anchor - (anchor - range.min) / factor, anchor + (range.max - anchor) / factor};
            view = details::from_axis(zoomed, logarithmic);
        }};
        auto view{mView};
        zoom(view.x, frame.x, position.x, factorX);
        zoom(view.y, frame.y, position.y, factorY);
        ChangeView(view);
    }

    void Chart::ZoomToArea()
    {
        const auto frame{CreateFrame()};
        if (!mPointer || frame.IsEmpty())
            return;

        const Rect area{details::make_area(mGestureStart, details::clamp_to(frame.plot, *mPointer))};
        auto       view{mView};
        // Too small in one direction means that only the other one was meant.
        if (CanZoom(ChartZoom::X) && area.width >= details::kDragDistance)
            view.x = ChartRange{frame.x.ToValue(area.x), frame.x.ToValue(area.x + area.width)};
        if (CanZoom(ChartZoom::Y) && area.height >= details::kDragDistance)
            view.y = ChartRange{frame.y.ToValue(area.y + area.height), frame.y.ToValue(area.y)};
        ChangeView(view);
    }

    void Chart::ChangeView(ChartView view)
    {
        const auto limit{[](std::optional<ChartRange>& range, const ChartRange& limits, bool logarithmic)
        {
            if (!range)
                return;
            range = details::clamp_range(*range, limits, logarithmic);
            // From here on it follows the data again.
            if (*range == limits)
                range.reset();
        }};
        limit(view.x, GetLimitsX(), IsLogX());
        limit(view.y, GetLimitsY(), IsLogY());
        if (mView == view)
            return;

        mView = view;
        InvalidatePaint();
        // Copied first, because the handler may replace itself.
        if (const auto handler{mOnViewChange})
            handler(view);
    }

    Color Chart::GetSeriesColor(size_t series, const Theme& theme) const
    {
        if (mSeries[series].color)
            return *mSeries[series].color;

        const auto& style{theme.modules.Get<ChartStyle>()};
        if (!style.seriesColors.empty())
            return style.seriesColors[series % style.seriesColors.size()];
        const bool  dark{details::is_dark(style.background.value_or(theme.field))};
        const auto& colors{dark ? details::kDarkColors : details::kLightColors};
        return colors[series % colors.size()];
    }

    void Chart::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<ChartStyle>()};
        const auto  frame{CreateFrame()};

        PaintFocusRing(painter, GetBounds(), theme.fieldRadius);
        painter.PushClip(GetBounds());
        painter.FillRect(GetBounds(), style.background.value_or(theme.field), theme.fieldRadius);
        PaintLegend(painter, frame);
        if (!frame.IsEmpty())
        {
            const auto hover{FindHover(frame)};
            PaintAxes(painter, frame);
            painter.PushClip(frame.plot);
            PaintBars(painter, frame, hover ? &*hover : nullptr);
            PaintHistograms(painter, frame, hover ? &*hover : nullptr);
            PaintAreas(painter, frame);
            PaintLines(painter, frame);
            PaintScatter(painter, frame);
            if (mGesture == Gesture::SelectArea && mPointer)
            {
                Rect area{details::make_area(mGestureStart, details::clamp_to(frame.plot, *mPointer))};
                if (!CanZoom(ChartZoom::X))
                    area = {frame.plot.x, area.y, frame.plot.width, area.height};
                if (!CanZoom(ChartZoom::Y))
                    area = {area.x, frame.plot.y, area.width, frame.plot.height};
                const Color color{style.selectionArea.value_or(theme.accent)};
                painter.FillRect(area, details::fade(color, 0.16f));
                const std::array<Vec2, 4> outline{{
                    area.Position(), {area.x + area.width, area.y}, area.Position() + area.Size(), {area.x, area.y + area.height}
                }};
                painter.DrawPolyline(outline, 1.f, color, true);
            }
            painter.PopClip();
            if (hover)
                PaintTooltip(painter, frame, *hover);
        }
        painter.PopClip();
    }

    void Chart::PaintLegend(Painter& painter, const details::ChartFrame& frame) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<ChartStyle>()};
        for (const auto& [index, bounds] : frame.legend)
        {
            const auto& series{mSeries[index]};
            const float opacity{series.visible ? 1.f : theme.disabledOpacity};
            const Color swatch{details::fade(GetSeriesColor(index, theme), opacity)};
            const auto  paintSwatch{[&, middle = bounds.y + bounds.height / 2.f](float height, Color color)
            {
                painter.FillRect({bounds.x, middle - height / 2.f, style.swatchWidth, height}, color, 2.f);
            }};
            switch (series.kind)
            {
                case ChartKind::Line: paintSwatch(3.f, swatch); break;
                case ChartKind::Area:
                    paintSwatch(10.f, details::fade(swatch, style.areaOpacity));
                    paintSwatch(3.f, swatch);
                    break;
                case ChartKind::Scatter:
                    painter.FillCircle({bounds.x + style.swatchWidth / 2.f, bounds.y + bounds.height / 2.f}, 4.f, swatch);
                    break;
                case ChartKind::Bars:
                case ChartKind::Histogram: paintSwatch(10.f, swatch); break;
            }
            const Color color{mHoveredItem == index ? theme.focusRing : style.title.value_or(theme.text)};
            painter.DrawString({bounds.x + style.swatchWidth + style.swatchGap, bounds.y}, series.name, frame.fontSize,
                               details::fade(color, opacity));
        }
    }

    void Chart::PaintAxes(Painter& painter, const details::ChartFrame& frame) const
    {
        const auto&  theme{painter.GetTheme()};
        const auto&  style{theme.modules.Get<ChartStyle>()};
        const auto&  plot{frame.plot};
        const Color  background{style.background.value_or(theme.field)};
        const Color  grid{style.grid.value_or(mix(background, theme.text, 0.1f))};
        const Color  axis{style.axis.value_or(mix(background, theme.text, 0.35f))};
        const Color  label{style.label.value_or(theme.placeholder)};
        const Color  title{style.title.value_or(theme.text)};
        const float  bottom{plot.y + plot.height};

        for (const auto& [value, text, textWidth] : frame.yTicks)
        {
            const auto y{static_cast<float>(frame.y.ToScreen(value))};
            const bool  zero{value == 0.};
            const float width{zero ? style.axisLineWidth : style.gridLineWidth};
            painter.FillRect({plot.x, details::align_line(y, width), plot.width, width}, zero ? axis : grid);
            painter.DrawString({plot.x - style.labelGap - textWidth, y - frame.lineHeight / 2.f}, text, frame.fontSize, label);
        }

        const auto& bounds{GetBounds()};
        float       free{bounds.x};
        for (const auto& [value, text, width] : frame.xTicks)
        {
            const auto x{static_cast<float>(frame.x.ToScreen(value))};
            // Categories stand on their own, without a position on a scale.
            if (mXAxis.categories.empty())
                painter.FillRect({details::align_line(x, style.gridLineWidth), plot.y, style.gridLineWidth, plot.height}, grid);
            // The outer labels move inwards instead of over the edge.
            const float left{std::clamp(x - width / 2.f, bounds.x, std::max(bounds.x, bounds.x + bounds.width - width - 4.f))};
            if (left < free)
                continue;
            painter.DrawString({left, plot.y + plot.height + style.labelGap}, text, frame.fontSize, label);
            free = left + width + 4.f;
        }
        painter.FillRect({plot.x, details::align_line(bottom, style.axisLineWidth), plot.width, style.axisLineWidth}, axis);

        if (!mXAxis.title.empty())
            painter.DrawString(frame.xTitle, mXAxis.title, frame.fontSize, title);
        if (!mYAxis.title.empty())
            painter.DrawString(frame.yTitle, mYAxis.title, frame.fontSize, title);
    }

    void Chart::PaintBars(Painter& painter, const details::ChartFrame& frame, const details::ChartHover* hover) const
    {
        // Wider bars have a gap between them.
        constexpr double kMinGapWidth{6.};

        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<ChartStyle>()};
        const auto  count{std::ranges::count_if(mSeries, [](const ChartSeries& series)
        {
            return series.visible && series.kind == ChartKind::Bars && !series.points.empty();
        })};
        if (count == 0)
            return;

        const double plotLeft{frame.plot.x};
        const double plotRight{plotLeft + frame.plot.width};
        const double plotTop{frame.plot.y};
        const double plotBottom{plotTop + frame.plot.height};
        const double pixel{frame.x.GetPixelSize()};
        const double group{GetExtent().barDistance * std::clamp(style.barShare, 0.f, 1.f)};
        const double total{group / pixel};
        const double width{total / static_cast<double>(count)};
        const double gap{width > kMinGapWidth ? std::min(style.barGap / 2., width / 4.) : 0.};
        const double zero{std::clamp(frame.y.ToScreen(0.), plotTop, plotBottom)};

        size_t slot{};
        for (size_t i{}; i < mSeries.size(); ++i)
        {
            const auto& series{mSeries[i]};
            if (!series.visible || series.kind != ChartKind::Bars || series.points.empty())
                continue;

            const Color  color{GetSeriesColor(i, theme)};
            const double offset{static_cast<double>(slot++) * width - total / 2.};
            const double reach{group / 2.};
            details::ThinBars thin{painter, color};
            const auto   covered{details::widen(frame.x, reach)};
            for (const auto& point : details::get_points_between(series.points, covered.min, covered.max))
            {
                if (!frame.y.CanShow(point.y))
                    continue;
                const double value{std::clamp(frame.y.ToScreen(point.y), plotTop, plotBottom)};
                double       left{frame.x.ToScreen(point.x) + offset + gap};
                double       right{left + width - 2. * gap};
                if (width < 1.)
                {
                    left = std::floor(left);
                    right = left + 1.;
                }
                left = std::max(left, plotLeft);
                right = std::min(right, plotRight);
                if (left >= right)
                    continue;

                const Rect bar{
                    static_cast<float>(left), static_cast<float>(std::min(value, zero)), static_cast<float>(right - left),
                    static_cast<float>(std::abs(value - zero))
                };
                if (width >= 1.)
                {
                    const bool hovered{hover && std::abs(point.x - hover->x) <= frame.x.GetPixelSizeAt(hover->x) / 2.};
                    painter.FillRect(bar, hovered ? mix(color, theme.text, 0.25f) : color);
                }
                else
                    thin.Add(bar);
            }
            thin.Flush();
        }
    }

    void Chart::PaintHistograms(Painter& painter, const details::ChartFrame& frame, const details::ChartHover* hover) const
    {
        // Wider bins have a line between them.
        constexpr double kMinLineWidth{4.};

        const auto&  theme{painter.GetTheme()};
        const auto&  style{theme.modules.Get<ChartStyle>()};
        const auto   isShown{[](const ChartSeries& series) { return series.visible && series.kind == ChartKind::Histogram; }};
        const bool   overlap{std::ranges::count_if(mSeries, isShown) > 1};
        const double plotLeft{frame.plot.x};
        const double plotRight{plotLeft + frame.plot.width};
        const double plotTop{frame.plot.y};
        const double plotBottom{plotTop + frame.plot.height};
        const double zero{std::clamp(frame.y.ToScreen(0.), plotTop, plotBottom)};
        for (size_t i{}; i < mSeries.size(); ++i)
        {
            if (!isShown(mSeries[i]))
                continue;

            const Color       color{details::fade(GetSeriesColor(i, theme), overlap ? style.histogramOpacity : 1.f)};
            const auto&       bins{mSeries[i].points};
            details::ThinBars thin{painter, color};
            for (size_t j{}; j + 1 < bins.size(); ++j)
            {
                if (!frame.y.CanShow(bins[j].y) || bins[j + 1].x <= frame.x.GetRange().min || bins[j].x >= frame.x.GetRange().max)
                    continue;
                double left{frame.x.ToScreen(bins[j].x)};
                double right{frame.x.ToScreen(bins[j + 1].x)};
                if (left >= right)
                    continue;

                const bool wide{right - left >= 1.};
                if (!wide)
                {
                    left = std::floor(left);
                    right = left + 1.;
                }
                else if (right - left > kMinLineWidth)
                    right -= 1.;
                left = std::max(left, plotLeft);
                right = std::min(right, plotRight);
                if (left >= right)
                    continue;

                const double value{std::clamp(frame.y.ToScreen(bins[j].y), plotTop, plotBottom)};
                const Rect   bar{
                    static_cast<float>(left), static_cast<float>(std::min(value, zero)), static_cast<float>(right - left),
                    static_cast<float>(std::abs(value - zero))
                };
                const bool hovered{hover && hover->x >= bins[j].x && hover->x < bins[j + 1].x};
                if (wide)
                    painter.FillRect(bar, hovered ? mix(color, theme.text, 0.25f) : color);
                else
                    thin.Add(bar);
            }
            thin.Flush();
        }
    }

    void Chart::PaintAreas(Painter& painter, const details::ChartFrame& frame) const
    {
        const auto&  theme{painter.GetTheme()};
        const auto&  style{theme.modules.Get<ChartStyle>()};
        const double top{frame.plot.y};
        const double zero{std::clamp(frame.y.ToScreen(0.), top, top + frame.plot.height)};
        for (size_t i{}; i < mSeries.size(); ++i)
        {
            const auto& series{mSeries[i]};
            if (!series.visible || series.kind != ChartKind::Area)
                continue;

            for (const auto& run : details::get_runs(series, frame.x, frame.y))
            {
                std::vector<Vec2> line;
                std::vector<Vec2> base;
                for (const auto& point : details::fit_line(details::reduce_points(run), frame.plot, zero))
                {
                    line.push_back(details::to_vec2(point));
                    base.push_back({line.back().x, static_cast<float>(zero)});
                }
                painter.FillBetween(line, base, details::fade(GetSeriesColor(i, theme), style.areaOpacity));
            }
        }
    }

    void Chart::PaintLines(Painter& painter, const details::ChartFrame& frame) const
    {
        const auto& theme{painter.GetTheme()};
        for (size_t i{}; i < mSeries.size(); ++i)
        {
            const auto& series{mSeries[i]};
            if (!series.visible || !details::has_line(series))
                continue;

            const Color color{GetSeriesColor(i, theme)};
            // Lines are cut a little outside of the plot, where their ends are not visible.
            const Rect  area{frame.plot.Inset(Edges::all(-series.width - 2.f))};
            const auto  paintRun{[&](std::span<const details::ScreenPoint> run)
            {
                if (run.size() == 1)
                {
                    if (area.Contains(details::to_vec2(run.front())))
                        painter.FillCircle(details::to_vec2(run.front()), std::max(series.width, 2.f), color);
                    return;
                }

                const auto                  points{details::reduce_points(run)};
                std::vector<Vec2>           path;
                std::optional<details::ScreenPoint> last;
                const auto                  flush{[&]
                {
                    painter.DrawPolyline(path, series.width, color);
                    path.clear();
                }};
                for (size_t j{1}; j < points.size(); ++j)
                {
                    const auto line{details::clip_line(points[j - 1], points[j], area)};
                    if (!line)
                        continue;
                    if (last != line->first)
                    {
                        flush();
                        path.push_back(details::to_vec2(line->first));
                    }
                    path.push_back(details::to_vec2(line->second));
                    last = line->second;
                }
                flush();
            }};

            for (const auto& run : details::get_runs(series, frame.x, frame.y))
                paintRun(run);
        }
    }

    void Chart::PaintScatter(Painter& painter, const details::ChartFrame& frame) const
    {
        // More points than this are drawn as rectangles, each for a row of neighbors.
        constexpr size_t kMaxCircles{4000};

        const auto&  theme{painter.GetTheme()};
        const float  radius{theme.modules.Get<ChartStyle>().scatterRadius};
        const double reach{radius * frame.x.GetPixelSize()};
        const Rect   area{frame.plot.Inset(Edges::all(-radius))};
        // Points this close to each other look like one.
        const float  cell{std::max(1.f, radius / 2.f)};
        const auto   columns{static_cast<size_t>(area.width / cell) + 1};
        const auto   rows{static_cast<size_t>(area.height / cell) + 1};
        for (size_t i{}; i < mSeries.size(); ++i)
        {
            const auto& series{mSeries[i]};
            if (!series.visible || series.kind != ChartKind::Scatter)
                continue;

            std::vector<bool> taken(columns * rows);
            std::vector<Vec2> centers;
            const auto        covered{details::widen(frame.x, reach)};
            for (const auto& point : details::get_points_between(series.points, covered.min, covered.max))
            {
                if (!frame.y.CanShow(point.y))
                    continue;
                const Vec2 center{details::to_vec2({frame.x.ToScreen(point.x), frame.y.ToScreen(point.y)})};
                if (!area.Contains(center))
                    continue;

                const auto column{static_cast<size_t>((center.x - area.x) / cell)};
                const auto row{static_cast<size_t>((center.y - area.y) / cell)};
                const auto index{std::min(row, rows - 1) * columns + std::min(column, columns - 1)};
                if (taken[index])
                    continue;
                taken[index] = true;
                centers.push_back(center);
            }

            const Color color{GetSeriesColor(i, theme)};
            if (centers.size() <= kMaxCircles)
            {
                for (const auto& center : centers)
                    painter.FillCircle(center, radius, color);
                continue;
            }

            const Vec2 origin{area.Position() + Vec2{cell / 2.f - radius, cell / 2.f - radius}};
            for (size_t row{}; row < rows; ++row)
                for (size_t column{}; column < columns; ++column)
                {
                    const size_t start{column};
                    while (column < columns && taken[row * columns + column])
                        ++column;
                    if (column > start)
                        painter.FillRect({
                            origin.x + static_cast<float>(start) * cell, origin.y + static_cast<float>(row) * cell,
                            static_cast<float>(column - start - 1) * cell + 2.f * radius, 2.f * radius
                        }, color);
                }
        }
    }

    void Chart::PaintTooltip(Painter& painter, const details::ChartFrame& frame, const details::ChartHover& hover) const
    {
        struct Row
        {
            Color       color;
            std::string name;
            std::string value;
            float       nameWidth{};
            float       valueWidth{};
        };

        constexpr float kSwatch{8.f};
        constexpr float kColumnGap{12.f};

        const auto& theme{painter.GetTheme()};
        const auto& style{theme.modules.Get<ChartStyle>()};
        const auto  layout{GetLayoutContext()};
        const auto  getWidth{[&](std::string_view text) { return layout.MeasureText(text, frame.fontSize).x; }};
        const auto  screenX{static_cast<float>(frame.x.ToScreen(hover.x))};

        // The line goes below all points.
        if (std::ranges::any_of(hover.points, [this](const auto& entry) { return details::has_line(mSeries[entry.series]); }))
            painter.FillRect({std::round(screenX), frame.plot.y, 1.f, frame.plot.height},
                             style.marker.value_or(details::fade(theme.text, 0.35f)));

        const auto       describe{[&](double x) { return details::describe_x(mXAxis, frame.x, x); }};
        const auto       title{
            hover.bin ? std::format("{} to {}", describe(hover.bin->min), describe(hover.bin->max)) : describe(hover.x)
        };
        std::vector<Row> rows;
        float            nameWidth{};
        float            valueWidth{};
        for (const auto& [index, point] : hover.points)
        {
            const auto& series{mSeries[index]};
            const Color color{GetSeriesColor(index, theme)};
            const Vec2  position{details::to_vec2({frame.x.ToScreen(point.x), frame.y.ToScreen(point.y)})};
            const bool  scattered{series.kind == ChartKind::Scatter};
            const float radius{scattered ? style.scatterRadius + 1.5f : style.pointRadius};
            if ((details::has_line(series) || scattered) && frame.plot.Inset(Edges::all(-1.f)).Contains(position))
            {
                painter.FillCircle(position, radius + 2.f, style.background.value_or(theme.field));
                painter.FillCircle(position, radius, color);
            }

            auto        value{details::describe_y(mYAxis, frame.y, point.y)};
            const float width{getWidth(value)};
            rows.push_back({color, series.name, std::move(value), getWidth(series.name), width});
            nameWidth = std::max(nameWidth, rows.back().nameWidth);
            valueWidth = std::max(valueWidth, width);
        }

        const float rowWidth{kSwatch + style.swatchGap + nameWidth + (nameWidth > 0.f ? kColumnGap : 0.f) + valueWidth};
        const float rowHeight{frame.lineHeight + 2.f};
        const Vec2  size{
            std::max(getWidth(title), rowWidth) + style.tooltipPadding.left + style.tooltipPadding.right,
            rowHeight * static_cast<float>(rows.size() + 1) + style.tooltipPadding.top + style.tooltipPadding.bottom
        };
        // On the other side of the pointer when there is no space, and never outside of the widget.
        const auto& bounds{GetBounds()};
        float       left{screenX + style.tooltipDistance};
        if (left + size.x > bounds.x + bounds.width - 4.f)
            left = screenX - style.tooltipDistance - size.x;
        const Rect box{
            std::max(left, bounds.x + 4.f),
            std::clamp(mPointer->y - size.y / 2.f, bounds.y + 4.f, std::max(bounds.y + 4.f, bounds.y + bounds.height - size.y - 4.f)),
            size.x, size.y
        };
        painter.FillRect(box.Inset(Edges::all(-1.f)), style.tooltipBorder.value_or(theme.popupBorder), theme.fieldRadius + 1.f);
        painter.FillRect(box, style.tooltipBackground.value_or(theme.popup), theme.fieldRadius);

        Vec2 position{box.x + style.tooltipPadding.left, box.y + style.tooltipPadding.top};
        painter.DrawString(position, title, frame.fontSize, theme.placeholder);
        for (const auto& row : rows)
        {
            position.y += rowHeight;
            painter.FillRect({position.x, position.y + (frame.lineHeight - kSwatch) / 2.f, kSwatch, kSwatch}, row.color, 2.f);
            painter.DrawString({position.x + kSwatch + style.swatchGap, position.y}, row.name, frame.fontSize, theme.text);
            painter.DrawString({box.x + box.width - style.tooltipPadding.right - row.valueWidth, position.y}, row.value,
                               frame.fontSize, theme.text);
        }
    }
}
