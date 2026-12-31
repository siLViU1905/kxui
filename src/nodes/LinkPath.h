#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "kxui/Geometry.h"

namespace kxui::details
{
    // The arguments of Painter::DrawBezier.
    using Curve = std::array<Vec2, 4>;

    // One curve more than there are points, which the link passes through on its way from an output to an input.
    std::vector<Curve> make_link_path(Vec2 from, std::span<const Vec2> points, Vec2 to);

    // The first curve within a distance.
    std::optional<size_t> find_curve_at(std::span<const Curve> path, Vec2 position, float distance);
}
