#pragma once

#include <optional>
#include <vector>

#include "kxui/Geometry.h"

namespace kxui
{
    // The look of a Chart, stored in Theme::modules. An empty color follows the color of the theme named next to it.
    struct ChartStyle
    {
        // Around everything, and below the legend.
        float padding{12.f};
        // Relative to Theme::fontSize.
        float fontScale{0.8125f};
        // Between the plot and the labels of the axes.
        float labelGap{8.f};
        float gridLineWidth{1.f};
        float axisLineWidth{1.f};

        float swatchWidth{14.f};
        float swatchGap{6.f};
        // Between the items of the legend.
        float legendGap{18.f};

        // Of the filled space below the line of an area.
        float areaOpacity{0.25f};

        // Of the points of a scatter series.
        float scatterRadius{3.5f};

        // The share of the space between two values that bars take, from 0 to 1.
        float barShare{0.7f};
        // Between the bars of several series. Thin bars have none.
        float barGap{2.f};
        // Of the marked points under the pointer, on lines and areas.
        float pointRadius{4.f};

        // Of histograms that cover each other.
        float histogramOpacity{0.6f};

        Edges tooltipPadding{Edges::symmetric(10.f, 7.f)};
        // From the marked value.
        float tooltipDistance{12.f};

        // For series without a color of their own, in this order. Empty uses eight colors that suit the background.
        std::vector<Color> seriesColors;

        std::optional<Color> background;        // Theme::field
        std::optional<Color> grid;              // The background with a little of Theme::text
        std::optional<Color> axis;              // The background with some of Theme::text
        std::optional<Color> label;             // Theme::placeholder
        std::optional<Color> title;             // Theme::text, for the titles of the axes and the legend
        std::optional<Color> marker;            // Theme::text, almost transparent. The line under the pointer.
        std::optional<Color> selectionArea;     // Theme::accent. The inside is almost transparent.
        std::optional<Color> tooltipBackground; // Theme::popup
        std::optional<Color> tooltipBorder;     // Theme::popupBorder
    };
}
