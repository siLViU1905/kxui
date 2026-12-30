#pragma once

#include <array>
#include <optional>

#include "kxui/Geometry.h"

namespace kxui
{
    struct GizmoColors
    {
        // For the X, Y and Z axis.
        std::array<Color, 3> axes{{{236, 82, 92}, {122, 196, 80}, {78, 142, 250}}};
        Color                center{226, 229, 236};
        // The handle under the pointer or being dragged.
        Color                highlight{255, 200, 64};
    };

    // The look of a Gizmo, stored in Theme::modules. An empty color follows the color of the theme named next to it.
    struct GizmoStyle
    {
        // The length of an axis on the screen, unless Gizmo::SetHandleSize sets one.
        float handleSize{96.f};
        float lineWidth{3.f};
        // The arrows for moving.
        float arrowLength{16.f};
        float arrowWidth{12.f};
        // The boxes for scaling.
        float boxSize{11.f};
        float centerRadius{7.f};

        // These are relative to the length of an axis. The free space around the center:
        float axisStart{0.16f};
        // The squares for moving in a plane.
        float planeStart{0.28f};
        float planeEnd{0.52f};
        // The outer ring for rotating.
        float viewRingScale{1.2f};

        float viewRingWidth{2.f};
        // Around the squares, and at both ends of the slice that shows a rotation.
        float outlineWidth{1.5f};
        float planeOpacity{0.4f};
        float sliceOpacity{0.3f};

        // The text next to the pointer during a drag.
        Edges readoutPadding{Edges::symmetric(8.f, 4.f)};
        Vec2  readoutOffset{18.f, 18.f};
        // Relative to Theme::fontSize.
        float readoutFontScale{0.875f};

        // Unless Gizmo::SetColors sets others.
        GizmoColors          colors;
        std::optional<Color> readoutBackground; // Theme::popup
        std::optional<Color> readoutText;       // Theme::text
    };
}
