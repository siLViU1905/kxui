#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "kxui/Geometry.h"

namespace kxui
{
    // Links end at pins. The ids are chosen by the application and have to be different for every pin of an editor.
    struct GraphPin
    {
        uint64_t             id{};
        std::string          text;
        // Only pins of the same type can be linked. An empty type fits every other one.
        std::string          type;
        // The accent of the theme when empty. Links have the color of the output they start at.
        std::optional<Color> color;
        // Zero allows one link for an input and any number for an output. A new link replaces the oldest one.
        size_t               maxLinks{};
    };

    struct GraphNode
    {
        uint64_t              id{};
        std::string           title;
        // The top left corner on the canvas.
        Vec2                  position;
        std::vector<GraphPin> inputs;
        std::vector<GraphPin> outputs;
        // Background of the title.
        std::optional<Color>  color;
    };

    struct GraphLink
    {
        uint64_t          id{};
        // An output pin and an input pin.
        uint64_t          from{};
        uint64_t          to{};
        // Where the link passes on its way, in order and on the canvas.
        std::vector<Vec2> points;

        bool operator==(const GraphLink&) const = default;
    };

    // A titled area behind the nodes. Dragging the title also moves everything inside of the area.
    struct GraphGroup
    {
        // Independent of the ids of nodes and links.
        uint64_t             id{};
        std::string          title;
        // On the canvas, including the title.
        Rect                 area;
        // Shown below the title, for comments. Wraps at the width of the area.
        std::string          text;
        std::optional<Color> color;
    };

    struct GraphSelection
    {
        std::set<uint64_t> nodes;
        std::set<uint64_t> links;
        std::set<uint64_t> groups;

        bool operator==(const GraphSelection&) const = default;
    };
}
