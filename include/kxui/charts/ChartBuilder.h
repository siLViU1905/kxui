#pragma once

#include <string>
#include <utility>
#include <vector>

#include "kxui/Builders.h"
#include "kxui/charts/Chart.h"

namespace kxui
{
    class ChartBuilder : public WidgetBuilder<Chart>
    {
    public:
        using WidgetBuilder::WidgetBuilder;

        template<typename Self>
        Self&& Series(this Self&& self, ChartSeries series)
        {
            self.mWidget->AddSeries(std::move(series));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Line(this Self&& self, std::string name, std::vector<ChartPoint> points)
        {
            self.mWidget->AddSeries({.name = std::move(name), .kind = ChartKind::Line, .points = std::move(points)});
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Area(this Self&& self, std::string name, std::vector<ChartPoint> points)
        {
            self.mWidget->AddSeries({.name = std::move(name), .kind = ChartKind::Area, .points = std::move(points)});
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Scatter(this Self&& self, std::string name, std::vector<ChartPoint> points)
        {
            self.mWidget->AddSeries({.name = std::move(name), .kind = ChartKind::Scatter, .points = std::move(points)});
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Bars(this Self&& self, std::string name, std::vector<ChartPoint> points)
        {
            self.mWidget->AddSeries({.name = std::move(name), .kind = ChartKind::Bars, .points = std::move(points)});
            return std::forward<Self>(self);
        }

        // See make_chart_bins.
        template<typename Self>
        Self&& Histogram(this Self&& self, std::string name, std::vector<ChartPoint> bins)
        {
            self.mWidget->AddSeries({.name = std::move(name), .kind = ChartKind::Histogram, .points = std::move(bins)});
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& XAxis(this Self&& self, ChartAxis axis)
        {
            self.mWidget->SetXAxis(std::move(axis));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& YAxis(this Self&& self, ChartAxis axis)
        {
            self.mWidget->SetYAxis(std::move(axis));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Zoom(this Self&& self, ChartZoom zoom)
        {
            self.mWidget->SetZoom(zoom);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Legend(this Self&& self, bool visible)
        {
            self.mWidget->SetLegend(visible);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Height(this Self&& self, float height)
        {
            self.mWidget->SetHeight(height);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnViewChange(this Self&& self, Chart::OnViewChange onViewChange)
        {
            self.mWidget->SetOnViewChange(std::move(onViewChange));
            return std::forward<Self>(self);
        }
    };

    inline ChartBuilder chart()
    {
        return ChartBuilder{std::in_place};
    }
}
