#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "kxui/charts/ChartData.h"
#include "kxui/charts/ChartStyle.h"
#include "kxui/widgets/Control.h"

namespace kxui
{
    namespace details
    {
        struct ChartFrame;
        struct ChartHover;
    }

    // Shows series of points as lines, areas, scattered points, bars and histograms, with axes, a legend and the values under the
    // pointer.
    //
    // The wheel zooms at the pointer, or only one axis while the pointer is over its labels. Dragging moves the view, also with
    // the middle button, and dragging with Shift zooms to an area. A double click shows everything again. With the focus,
    // plus and minus zoom, the arrow keys move and Home shows everything. A click in the legend hides a series.
    class Chart : public Control
    {
    public:
        using OnViewChange = std::function<void(const ChartView&)>;

        Chart();

        std::span<const ChartSeries> GetSeries() const;
        void                         SetSeries(std::vector<ChartSeries> series);
        // Returns the index of the series. Points are sorted by x.
        size_t                       AddSeries(ChartSeries series);
        // These do nothing and return false when there is no such series.
        bool SetPoints(size_t series, std::vector<ChartPoint> points);
        // Removes the points with the lowest x beyond maxPoints, for data that keeps coming. Zero keeps all of them.
        bool AddPoint(size_t series, ChartPoint point, size_t maxPoints = 0);
        bool SetSeriesVisible(size_t series, bool visible);

        void SetXAxis(ChartAxis axis);
        void SetYAxis(ChartAxis axis);

        const ChartView& GetView() const;
        // Does not call OnViewChange. The view never leaves the range of the axes.
        void             SetView(const ChartView& view);
        // The ranges that are shown, whether zoomed or not.
        ChartRange       GetVisibleX() const;
        ChartRange       GetVisibleY() const;

        void SetZoom(ChartZoom zoom);
        // By default, there is a legend for more than one series.
        void SetLegend(std::optional<bool> visible);
        void SetHeight(float height);

        // Called when the user zooms or moves, for example to show the same part in another chart.
        void SetOnViewChange(OnViewChange onViewChange);

        // Where the data is drawn, without the axes and the legend. Empty while the widget is not in a tree.
        Rect GetPlotArea() const;

        CursorShape GetCursorShape() const override;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandleInteractionChanged() override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        void HandleRelease(Vec2 position) override;
        void HandleHover(Vec2 position) override;
        bool HandlesDragging() const override;
        bool HandlesPanning() const override;
        void HandlePan(Vec2 delta) override;
        bool HandleScroll(Vec2 lines) override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        enum class Gesture : uint8_t
        {
            None,
            Move,
            SelectArea,
            // Pressed on an item of the legend.
            Toggle
        };

        // What the data covers, as far as the axes can show it.
        struct Extent
        {
            ChartRange x;
            ChartRange y;
            // Between the closest bars, in the units of the axis. Bars of all series at the same value share it.
            double     barDistance{};
        };

        const Extent& GetExtent() const;
        void          InvalidateData();
        bool          CanZoom(ChartZoom axis) const;
        bool          IsLogX() const;
        bool          IsLogY() const;
        // What the axis can show at most.
        ChartRange    GetLimitsX() const;
        ChartRange    GetLimitsY() const;
        // Only while the widget is in a tree.
        details::ChartFrame   CreateFrame() const;
        void                  AddLogTicks(details::ChartFrame& frame) const;
        std::optional<size_t> FindLegendItem(const details::ChartFrame& frame, Vec2 position) const;
        // A scattered point below the pointer, or else what the other series have at the closest value of x.
        std::optional<details::ChartHover> FindHover(const details::ChartFrame& frame) const;
        std::optional<details::ChartHover> FindScatterHover(const details::ChartFrame& frame) const;

        // Keeps the position in place. The factors are above 1 to zoom in.
        void ZoomAt(const details::ChartFrame& frame, Vec2 position, double factorX, double factorY);
        void ZoomToArea();
        // Keeps the view inside of the axes and reports it when it changed.
        void ChangeView(ChartView view);

        Color GetSeriesColor(size_t series, const Theme& theme) const;
        void  PaintLegend(Painter& painter, const details::ChartFrame& frame) const;
        void  PaintAxes(Painter& painter, const details::ChartFrame& frame) const;
        void  PaintBars(Painter& painter, const details::ChartFrame& frame, const details::ChartHover* hover) const;
        void  PaintHistograms(Painter& painter, const details::ChartFrame& frame, const details::ChartHover* hover) const;
        void  PaintAreas(Painter& painter, const details::ChartFrame& frame) const;
        void  PaintLines(Painter& painter, const details::ChartFrame& frame) const;
        void  PaintScatter(Painter& painter, const details::ChartFrame& frame) const;
        void  PaintTooltip(Painter& painter, const details::ChartFrame& frame, const details::ChartHover& hover) const;

        std::vector<ChartSeries>      mSeries;
        ChartAxis                     mXAxis;
        ChartAxis                     mYAxis;
        ChartView                     mView;
        ChartZoom                     mZoom;
        std::optional<bool>           mLegend;
        float                         mHeight;
        OnViewChange                  mOnViewChange;
        // Calculated when it is needed, so that adding many points stays fast.
        mutable std::optional<Extent> mExtent;

        std::optional<Vec2>           mPointer;
        Gesture                       mGesture;
        Vec2                          mGestureStart;
        bool                          mDoubleClicked;
        // Of the legend.
        std::optional<size_t>         mHoveredItem;
        std::optional<size_t>         mPressedItem;
    };
}
