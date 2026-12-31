#pragma once

#include <optional>

#include "kxui/Geometry.h"

namespace kxui
{
    // The look of a NodeEditor, stored in Theme::modules. Sizes are the ones without zoom. An empty color follows the color of
    // the theme named next to it.
    struct NodeStyle
    {
        float minWidth{120.f};
        // Limits the widgets inside of a node.
        float maxContentWidth{320.f};
        // Left and right of everything inside of a node.
        float padding{12.f};
        // Above and below the title.
        float titlePadding{6.f};
        // Between the title, the pins, the content and the lower edge.
        float sectionGap{8.f};
        float radius{8.f};
        float borderWidth{1.f};
        float selectedBorderWidth{2.f};

        float pinRadius{5.f};
        // Added to the radius of a pin or a point of a link under the pointer.
        float pinHoverGrowth{2.f};
        // Of the ring that a pin without links shows.
        float pinStroke{2.f};
        // Between the rows of pins.
        float pinSpacing{4.f};
        // Between the texts of an input and an output in the same row.
        float pinColumnGap{24.f};
        // Of the pins that cannot take the dragged link.
        float dimmedOpacity{0.3f};

        float linkWidth{2.5f};
        // Around a link that is selected or under the pointer.
        float linkOutlineWidth{2.f};
        // Of the points that a link passes through.
        float linkPointRadius{5.f};

        float gridSpacing{24.f};
        float gridLineWidth{1.f};

        // Of the map in the lower right corner. It is hidden while it would cover more than half of the width or height.
        Vec2  minimapSize{180.f, 120.f};
        // To the edges of the editor.
        float minimapMargin{12.f};
        // Between the edges of the map and what it shows.
        float minimapPadding{6.f};

        std::optional<Color> canvas;         // Theme::field
        std::optional<Color> grid;           // Theme::fieldBorder, almost transparent
        std::optional<Color> gridMajor;      // Theme::fieldBorder, half transparent. Every fourth line.
        std::optional<Color> background;     // Theme::popup
        std::optional<Color> border;         // Theme::popupBorder
        std::optional<Color> selectedBorder; // Theme::accent
        std::optional<Color> title;          // Theme::button, for nodes without GraphNode::color
        std::optional<Color> pin;            // Theme::accent, for pins without GraphPin::color and their links
        std::optional<Color> group;          // Theme::button, for groups without GraphGroup::color. The inside is translucent.
        std::optional<Color> selectedLink;   // Theme::text, around the link
        std::optional<Color> selectionArea;  // Theme::accent. The inside is almost transparent.
        std::optional<Color> minimap;        // Theme::field, slightly transparent
        std::optional<Color> minimapView;    // Theme::text, around the visible part. The inside is almost transparent.
    };
}
