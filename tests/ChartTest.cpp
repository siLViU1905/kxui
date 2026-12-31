#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <kxui/charts/ChartBuilder.h>
#include <kxui/kxui.h>

#include "charts/ChartScale.h"

namespace details = kxui::details;

TEST(ChartScaleTest, PicksRoundSteps)
{
    EXPECT_DOUBLE_EQ(details::get_nice_step(0.13), 0.2);
    EXPECT_DOUBLE_EQ(details::get_nice_step(0.2), 0.2);
    EXPECT_DOUBLE_EQ(details::get_nice_step(3.), 5.);
    EXPECT_DOUBLE_EQ(details::get_nice_step(7.), 10.);

    const auto ticks{details::get_ticks({-0.5, 1.}, 0.5)};
    ASSERT_EQ(ticks.size(), 4u);
    EXPECT_DOUBLE_EQ(ticks.front(), -0.5);
    EXPECT_DOUBLE_EQ(ticks.back(), 1.);
}

TEST(ChartScaleTest, WritesOnlyTheDigitsThatMatter)
{
    EXPECT_EQ(details::format_tick(0.30000000000000004, 0.1), "0.3");
    EXPECT_EQ(details::format_tick(1500., 500.), "1500");
    EXPECT_EQ(details::format_tick(0., 0.01), "0");
    EXPECT_EQ(details::format_tick(3e12, 1e12), "3e+12");
    EXPECT_NE(details::format_tick(1., 1e-8), details::format_tick(1. + 1e-8, 1e-8));

    EXPECT_EQ(details::format_value(12., 0.3), "12");
    EXPECT_EQ(details::format_value(0.8414709848, 0.01), "0.841");
    EXPECT_EQ(details::format_value(-0.00001, 0.01), "0");
    EXPECT_EQ(details::format_value(100., 5.), "100");
}

TEST(ChartScaleTest, KeepsRangesInsideOfTheLimits)
{
    constexpr kxui::ChartRange kLimits{0., 10.};
    EXPECT_EQ(details::clamp_range({-2., 3.}, kLimits), (kxui::ChartRange{0., 5.}));
    EXPECT_EQ(details::clamp_range({8., 12.}, kLimits), (kxui::ChartRange{6., 10.}));
    EXPECT_EQ(details::clamp_range({-5., 50.}, kLimits), kLimits);
    EXPECT_GT(details::clamp_range({5., 5.}, kLimits).Length(), 0.);
}

TEST(ChartScaleTest, CutsLinesAtTheEdge)
{
    constexpr kxui::Rect kArea{0.f, 0.f, 10.f, 10.f};
    const auto line{details::clip_line({-1e12, 5.}, {5., 5.}, kArea)};
    ASSERT_TRUE(line);
    EXPECT_NEAR(line->first.x, 0., 1e-3);
    EXPECT_EQ(line->second, (details::ScreenPoint{5., 5.}));
    EXPECT_FALSE(details::clip_line({-5., 0.}, {0., 20.}, kArea));
    EXPECT_FALSE(details::clip_line({1., 11.}, {9., 11.}, kArea));
}

TEST(ChartScaleTest, KeepsTheExtremesOfManyPoints)
{
    std::vector<details::ScreenPoint> points;
    for (int i{}; i < 10000; ++i)
        points.push_back({i / 1000., i == 5432 ? -100. : i % 7 * 1.});
    const auto reduced{details::reduce_points(points)};
    EXPECT_LE(reduced.size(), 40u);
    EXPECT_EQ(std::ranges::count(reduced, -100., &details::ScreenPoint::y), 1);
    EXPECT_EQ(reduced.front(), points.front());
    EXPECT_EQ(reduced.back(), points.back());
}

TEST(ChartScaleTest, FitsLinesForAreas)
{
    constexpr kxui::Rect kArea{0.f, 0.f, 10.f, 10.f};
    // Without the last digits, which depend on the compiler.
    const auto fit{[&](std::vector<details::ScreenPoint> points)
    {
        auto line{details::fit_line(points, kArea, 5.)};
        for (auto& [x, y] : line)
        {
            x = std::round(x * 1e6) / 1e6;
            y = std::round(y * 1e6) / 1e6;
        }
        return line;
    }};
    using Points = std::vector<details::ScreenPoint>;
    EXPECT_EQ(fit({{0., 0.}, {10., 10.}}), (Points{{0., 0.}, {5., 5.}, {10., 10.}}));
    // Flat along the edge while it is outside.
    EXPECT_EQ(fit({{0., 6.}, {4., 14.}, {8., 6.}}), (Points{{0., 6.}, {2., 10.}, {4., 10.}, {6., 10.}, {8., 6.}}));
    EXPECT_EQ(fit({{-10., 6.}, {20., 6.}}), (Points{{0., 6.}, {10., 6.}}));
    EXPECT_TRUE(fit({{-5., 6.}, {-1., 6.}}).empty());
}

TEST(ChartScaleTest, CountsValuesInBins)
{
    constexpr double kNan{std::numeric_limits<double>::quiet_NaN()};
    using Points = std::vector<kxui::ChartPoint>;
    EXPECT_EQ(kxui::make_chart_bins(std::vector{0., 1., 2., 3., 4., kNan}, 2), (Points{{0., 2.}, {2., 3.}, {4., 0.}}));
    EXPECT_TRUE(kxui::make_chart_bins({}).empty());

    // Round bins, where each value falls into the one that it starts.
    const auto bins{kxui::make_chart_bins(std::vector{0.1, 0.2, 0.3, 0.3, 0.4})};
    ASSERT_EQ(bins.size(), 5u);
    EXPECT_DOUBLE_EQ(bins[2].x, 0.3);
    EXPECT_EQ(bins[2].y, 2.);
    for (const auto& values : std::vector<std::vector<double>>{{7.}, {-1e300, 1e300}, {1e18, 1e18}, {-5., -4.5, 3.}})
    {
        const auto counted{kxui::make_chart_bins(values)};
        EXPECT_LT(counted.size(), 20u);
        EXPECT_EQ(std::accumulate(counted.begin(), counted.end(), 0., [](double sum, const auto& bin) { return sum + bin.y; }),
                  static_cast<double>(values.size()));
    }
}

TEST(ChartScaleTest, LogarithmicAxesSpreadPowersOfTen)
{
    const details::AxisScale scale{{1., 1000.}, 100., 300., true};
    EXPECT_NEAR(scale.ToScreen(10.), 200., 1e-9);
    EXPECT_NEAR(scale.ToValue(300.), 100., 1e-9);
    EXPECT_FALSE(scale.CanShow(0.));
    EXPECT_LT(scale.ToScreen(-5.), 0.);
    EXPECT_NEAR(scale.GetPixelSizeAt(100.), scale.ToValue(301.) - 100., 0.05);

    const auto getValues{[](const kxui::ChartRange& range, double minimum)
    {
        std::vector<double> values;
        for (const auto& tick : details::get_log_ticks({range, 0., 300., true}, minimum))
            values.push_back(tick.value);
        return values;
    }};
    const auto expectNear{[](const std::vector<double>& values, const std::vector<double>& expected)
    {
        ASSERT_EQ(values.size(), expected.size());
        for (size_t i{}; i < values.size(); ++i)
            EXPECT_NEAR(values[i], expected[i], expected[i] * 1e-9);
    }};
    expectNear(getValues({1., 1000.}, 60.), {1., 10., 100., 1000.});
    expectNear(getValues({1., 100.}, 40.), {1., 2., 5., 10., 20., 50., 100.});
    expectNear(getValues({0.01, 1e6}, 60.), {0.01, 1., 100., 1e4, 1e6});
    // Too little for powers of ten.
    expectNear(getValues({100., 104.}, 60.), {100., 101., 102., 103., 104.});

    constexpr kxui::ChartRange kLimits{1., 1e4};
    EXPECT_EQ(details::clamp_range({0.01, 1e9}, kLimits, true), kLimits);
    EXPECT_EQ(details::clamp_range({-5., 0.}, kLimits, true), kLimits);
    const auto moved{details::clamp_range({0.1, 10.}, kLimits, true)};
    EXPECT_NEAR(moved.min, 1., 1e-9);
    EXPECT_NEAR(moved.max, 100., 1e-6);
}

constexpr std::array kKinds{
    kxui::ChartKind::Line, kxui::ChartKind::Area, kxui::ChartKind::Scatter, kxui::ChartKind::Bars, kxui::ChartKind::Histogram
};

class ChartTest : public testing::Test
{
protected:
    void SetUp() override
    {
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({800.f, 600.f}, 1.f);
        mContext->SetRoot(kxui::column()
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::chart()
                .Bind(mChart)
                .Height(400.f)
                .Line("Line", {{0., 0.}, {50., 10.}, {100., 0.}})
                .Line("Other", {{0., 5.}, {100., 5.}})
                .OnViewChange([this](const kxui::ChartView& view) { mViews.push_back(view); }))
            .Build());
        mContext->Update();
    }

    kxui::Vec2 GetCenter() const
    {
        const auto plot{mChart->GetPlotArea()};
        return plot.Position() + plot.Size() * 0.5f;
    }

    void Scroll(kxui::Vec2 position, float lines)
    {
        mContext->PushEvent(kxui::MouseMoved{position});
        mContext->PushEvent(kxui::MouseScrolled{{0.f, lines}});
        mContext->Update();
    }

    void Drag(kxui::Vec2 from, kxui::Vec2 to, kxui::Modifiers modifiers = {})
    {
        mContext->PushEvent(kxui::MouseMoved{from});
        mContext->PushEvent(kxui::MousePressed{kxui::MouseButton::Left, modifiers});
        mContext->PushEvent(kxui::MouseMoved{to});
        mContext->PushEvent(kxui::MouseReleased{});
        mContext->Update();
    }

    std::unique_ptr<kxui::Context> mContext;
    kxui::Chart*                   mChart{};
    std::vector<kxui::ChartView>   mViews;
};

TEST_F(ChartTest, FollowsTheData)
{
    EXPECT_EQ(mChart->GetVisibleX(), (kxui::ChartRange{0., 100.}));
    EXPECT_LT(mChart->GetVisibleY().min, 0.);
    EXPECT_GT(mChart->GetVisibleY().max, 10.);

    EXPECT_TRUE(mChart->AddPoint(1, {200., 5.}));
    EXPECT_EQ(mChart->GetVisibleX(), (kxui::ChartRange{0., 200.}));
    EXPECT_TRUE(mChart->SetSeriesVisible(1, false));
    EXPECT_EQ(mChart->GetVisibleX(), (kxui::ChartRange{0., 100.}));

    mChart->SetXAxis({.range = kxui::ChartRange{20., 40.}});
    EXPECT_EQ(mChart->GetVisibleX(), (kxui::ChartRange{20., 40.}));
}

TEST_F(ChartTest, SortsAndLimitsPoints)
{
    constexpr double kNan{std::numeric_limits<double>::quiet_NaN()};
    ASSERT_TRUE(mChart->SetPoints(0, {{3., 1.}, {1., 2.}, {kNan, 5.}, {2., kNan}}));
    const auto& points{mChart->GetSeries()[0].points};
    ASSERT_EQ(points.size(), 3u);
    EXPECT_EQ(points.front(), (kxui::ChartPoint{1., 2.}));

    EXPECT_TRUE(mChart->AddPoint(0, {4., 7.}, 2));
    ASSERT_EQ(points.size(), 2u);
    EXPECT_EQ(points.front().x, 3.);
    EXPECT_EQ(points.back().x, 4.);

    EXPECT_FALSE(mChart->SetPoints(2, {}));
    EXPECT_FALSE(mChart->AddPoint(2, {}));
    EXPECT_FALSE(mChart->SetSeriesVisible(2, false));
}

TEST_F(ChartTest, WheelZoomsAtThePointer)
{
    const auto  plot{mChart->GetPlotArea()};
    const float quarter{plot.x + plot.width / 4.f};
    Scroll({quarter, plot.y + 20.f}, 3.f);

    const auto x{mChart->GetVisibleX()};
    EXPECT_LT(x.Length(), 90.);
    EXPECT_NEAR(x.min + x.Length() / 4., 25., 0.5);
    ASSERT_EQ(mViews.size(), 1u);
    EXPECT_EQ(mViews.back(), mChart->GetView());

    Scroll({quarter, plot.y + 20.f}, -20.f);
    EXPECT_EQ(mChart->GetView(), kxui::ChartView{});
}

TEST_F(ChartTest, WheelOverLabelsZoomsOneAxis)
{
    const auto plot{mChart->GetPlotArea()};
    Scroll({plot.x + 50.f, plot.y + plot.height + 10.f}, 2.f);
    EXPECT_TRUE(mChart->GetView().x);
    EXPECT_FALSE(mChart->GetView().y);

    mChart->SetView({});
    Scroll({plot.x - 10.f, plot.y + 50.f}, 2.f);
    EXPECT_FALSE(mChart->GetView().x);
    EXPECT_TRUE(mChart->GetView().y);
}

TEST_F(ChartTest, DraggingMovesWithinTheData)
{
    mChart->SetView({.x = kxui::ChartRange{40., 60.}});
    const auto  center{GetCenter()};
    const float width{mChart->GetPlotArea().width};
    Drag(center, center + kxui::Vec2{width / 4.f, 0.f});
    EXPECT_NEAR(mChart->GetVisibleX().min, 35., 0.1);
    EXPECT_FALSE(mChart->GetView().y);

    // Added data does not move a zoomed view.
    mChart->AddPoint(0, {500., 0.});
    EXPECT_NEAR(mChart->GetVisibleX().min, 35., 0.1);

    for (int i{}; i < 10; ++i)
        Drag(center, center + kxui::Vec2{width / 4.f, 0.f});
    EXPECT_EQ(mChart->GetVisibleX().min, 0.);
    EXPECT_NEAR(mChart->GetVisibleX().max, 20., 0.1);
}

TEST_F(ChartTest, ShiftDragZoomsToTheArea)
{
    const auto plot{mChart->GetPlotArea()};
    Drag({plot.x + plot.width / 4.f, plot.y + 100.f}, {plot.x + plot.width * 0.75f, plot.y + 101.f}, {.shift = true});
    EXPECT_NEAR(mChart->GetVisibleX().min, 25., 0.5);
    EXPECT_NEAR(mChart->GetVisibleX().max, 75., 0.5);
    // Too flat to mean the vertical axis.
    EXPECT_FALSE(mChart->GetView().y);

    // The focus came with the click.
    mContext->PushEvent(kxui::KeyPressed{.key = kxui::Key::Home});
    mContext->Update();
    EXPECT_EQ(mChart->GetView(), kxui::ChartView{});
}

TEST_F(ChartTest, DoubleClickShowsEverything)
{
    mChart->SetView({.x = kxui::ChartRange{40., 60.}});
    Drag(GetCenter(), GetCenter());
    EXPECT_TRUE(mChart->GetView().x);
    Drag(GetCenter(), GetCenter());
    EXPECT_EQ(mChart->GetView(), kxui::ChartView{});
    EXPECT_EQ(mViews.size(), 1u);
}

TEST_F(ChartTest, LegendHidesSeries)
{
    const kxui::Vec2 item{mChart->GetBounds().Position() + kxui::Vec2{20.f, 20.f}};
    Drag(item, item);
    EXPECT_FALSE(mChart->GetSeries()[0].visible);
    Drag(item, item);
    EXPECT_TRUE(mChart->GetSeries()[0].visible);
    // Released somewhere else.
    Drag(item, GetCenter());
    EXPECT_TRUE(mChart->GetSeries()[0].visible);
}

TEST_F(ChartTest, ZoomCanBeTurnedOff)
{
    mChart->SetZoom(kxui::ChartZoom::X);
    Scroll(GetCenter(), 2.f);
    EXPECT_TRUE(mChart->GetView().x);
    EXPECT_FALSE(mChart->GetView().y);

    mChart->SetView({});
    mChart->SetZoom(kxui::ChartZoom::None);
    Scroll(GetCenter(), 2.f);
    Drag(GetCenter(), GetCenter() + kxui::Vec2{50.f, 50.f}, {.shift = true});
    EXPECT_EQ(mChart->GetView(), kxui::ChartView{});
}

TEST_F(ChartTest, BarsStartAtZeroAndFitCompletely)
{
    mChart->SetSeries({{.name = "Bars", .kind = kxui::ChartKind::Bars, .points = {{0., 5.}, {1., 8.}}}});
    EXPECT_EQ(mChart->GetVisibleY().min, 0.);
    EXPECT_EQ(mChart->GetVisibleX(), (kxui::ChartRange{-0.5, 1.5}));
}

TEST_F(ChartTest, AreasReachDownToZero)
{
    mChart->SetSeries({{.name = "Area", .kind = kxui::ChartKind::Area, .points = {{0., 5.}, {1., 8.}}}});
    EXPECT_EQ(mChart->GetVisibleY().min, 0.);
    EXPECT_EQ(mChart->GetVisibleX(), (kxui::ChartRange{0., 1.}));
    mContext->Update();

    const auto plot{mChart->GetPlotArea()};
    const auto corner{plot.Position() + kxui::Vec2{0.f, plot.height}};
    EXPECT_TRUE(std::ranges::any_of(mContext->GetDrawData().vertices, [&](const kxui::DrawVertex& vertex)
    {
        return vertex.color.a == 64 && vertex.position == corner;
    }));
}

TEST_F(ChartTest, ScatterShowsThePointBelowThePointer)
{
    constexpr kxui::Color kGreen{46, 160, 90};
    const auto            count{[this, kGreen]
    {
        return std::ranges::count(mContext->GetDrawData().vertices, kGreen, &kxui::DrawVertex::color);
    }};
    // Two points with the same x, which only differ in height.
    mChart->SetSeries({
        {.kind = kxui::ChartKind::Scatter, .points = {{5., 9.}, {0., 0.}, {5., 1.}, {10., 10.}}, .color = kGreen}
    });
    mContext->Update();
    const auto x{mChart->GetVisibleX()};
    const auto y{mChart->GetVisibleY()};
    EXPECT_LT(x.min, 0.);
    EXPECT_GT(x.max, 10.);

    const auto plot{mChart->GetPlotArea()};
    const auto toScreen{[&](kxui::ChartPoint point)
    {
        return kxui::Vec2{
            plot.x + static_cast<float>((point.x - x.min) / x.Length()) * plot.width,
            plot.y + static_cast<float>((y.max - point.y) / y.Length()) * plot.height
        };
    }};
    const auto before{count()};
    EXPECT_GT(before, 0);
    mContext->PushEvent(kxui::MouseMoved{toScreen({5., 5.})});
    mContext->Update();
    EXPECT_EQ(count(), before);
    mContext->PushEvent(kxui::MouseMoved{toScreen({5., 9.})});
    mContext->Update();
    // The marked point and the square in the tooltip.
    EXPECT_GT(count(), before);
}

TEST_F(ChartTest, HistogramsCoverTheirBins)
{
    constexpr kxui::Color kGreen{46, 160, 90};
    mChart->SetSeries({
        {.kind = kxui::ChartKind::Histogram, .points = {{0., 5.}, {1., 8.}, {3., 100.}}, .color = kGreen}
    });
    mContext->Update();
    EXPECT_EQ(mChart->GetVisibleX(), (kxui::ChartRange{0., 3.}));
    EXPECT_EQ(mChart->GetVisibleY().min, 0.);
    // The height of the last point does not count.
    EXPECT_LT(mChart->GetVisibleY().max, 10.);

    const auto count{[this, kGreen]
    {
        return std::ranges::count(mContext->GetDrawData().vertices, kGreen, &kxui::DrawVertex::color);
    }};
    EXPECT_EQ(count(), 8);
    // The bin under the pointer changes its color, and the square in the tooltip has rounded corners.
    mContext->PushEvent(kxui::MouseMoved{GetCenter()});
    mContext->Update();
    EXPECT_GT(count(), 8);
}

TEST_F(ChartTest, LogarithmicAxesZoomAndMoveEvenly)
{
    mChart->SetSeries({{.points = {{-3., 5.}, {0., 5.}, {1., 0.}, {1., 1.}, {100., 1000.}, {10000., 100.}}}});
    mChart->SetXAxis({.logarithmic = true});
    mChart->SetYAxis({.logarithmic = true});
    mContext->Update();
    // Without the values that have no place on the axes.
    EXPECT_NEAR(mChart->GetVisibleX().min, 1., 1e-9);
    EXPECT_NEAR(mChart->GetVisibleX().max, 10000., 1e-6);
    EXPECT_GT(mChart->GetVisibleY().min, 0.5);
    EXPECT_LT(mChart->GetVisibleY().max, 2000.);

    // The value below the pointer stays, which is in the middle of the powers of ten.
    Scroll(GetCenter(), 3.f);
    const auto zoomed{mChart->GetVisibleX()};
    EXPECT_GT(zoomed.min, 1.5);
    EXPECT_NEAR(zoomed.min * zoomed.max, 10000., 10.);

    Drag(GetCenter(), GetCenter() + kxui::Vec2{40.f, 0.f});
    const auto moved{mChart->GetVisibleX()};
    EXPECT_LT(moved.min, zoomed.min);
    EXPECT_NEAR(moved.max / moved.min, zoomed.max / zoomed.min, 0.1);
    Scroll(GetCenter(), -50.f);
    EXPECT_EQ(mChart->GetView(), kxui::ChartView{});

    // Back on an even axis, all values count again.
    mChart->SetXAxis({});
    EXPECT_EQ(mChart->GetVisibleX().min, -3.);
}

TEST_F(ChartTest, SurvivesUnusualData)
{
    constexpr double kInfinity{std::numeric_limits<double>::infinity()};
    for (const auto kind : kKinds)
        for (const auto& points : std::vector<std::vector<kxui::ChartPoint>>{
                 {}, {{1., kInfinity}}, {{1., 1.}}, {{1e18, 1e18}}, {{-1e300, -1e300}, {1e300, 1e300}}, {{0., 1e-300}, {1e-300, 0.}},
                 {{1e-300, 1e-300}, {1e300, 1e300}},
                 {{1., 1.}, {1., 2.}, {2., kInfinity}, {3., 4.}}
             })
        {
            mChart->SetSeries({{.kind = kind, .points = points}});
            for (const bool logarithmic : {true, false})
            {
                mChart->SetXAxis({.logarithmic = logarithmic});
                mChart->SetYAxis({.logarithmic = logarithmic});
                Scroll(GetCenter(), 200.f);
                Scroll(GetCenter(), -200.f);
                for (const auto& vertex : mContext->GetDrawData().vertices)
                    ASSERT_TRUE(std::isfinite(vertex.position.x) && std::isfinite(vertex.position.y));
            }
        }

    // Too small for a plot.
    mChart->SetHeight(20.f);
    mContext->Update();
    Scroll({100.f, 10.f}, 1.f);
}

TEST_F(ChartTest, DrawsManyPointsWithFewVertices)
{
    std::vector<double> values(200000);
    std::iota(values.begin(), values.end(), 0.);
    for (auto& value : values)
        value = std::sin(value);
    for (const auto kind : kKinds)
    {
        mChart->SetSeries({{.kind = kind, .points = kxui::make_chart_points(values)}});
        mContext->Update();
        EXPECT_LT(mContext->GetDrawData().vertices.size(), 30000u);
        EXPECT_GT(mContext->GetDrawData().vertices.size(), 1000u);
    }
}

TEST_F(ChartTest, StylesChangeTheSpaceAndTheColors)
{
    constexpr kxui::Color kGreen{46, 160, 90};
    constexpr kxui::Color kViolet{150, 60, 200};
    const auto            count{[this](kxui::Color color)
    {
        return std::ranges::count(mContext->GetDrawData().vertices, color, &kxui::DrawVertex::color);
    }};
    const auto before{mChart->GetPlotArea()};
    mChart->SetStyle([=](kxui::Theme& theme)
    {
        auto& style{theme.modules.Get<kxui::ChartStyle>()};
        style.padding = 32.f;
        style.seriesColors = {kGreen};
        style.background = kViolet;
    });
    mContext->Update();
    const auto after{mChart->GetPlotArea()};
    EXPECT_FLOAT_EQ(after.x, before.x + 20.f);
    EXPECT_FLOAT_EQ(after.width, before.width - 40.f);
    EXPECT_GT(count(kGreen), 0);
    EXPECT_GT(count(kViolet), 0);

    mChart->SetStyle({});
    mContext->Update();
    EXPECT_EQ(mChart->GetPlotArea(), before);
    EXPECT_EQ(count(kGreen), 0);
}
