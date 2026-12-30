#pragma once

#include <array>
#include <optional>

#include "kxui/Geometry.h"
#include "kxui/gizmo/Gizmo.h"

namespace kxui::details
{
    struct Line3
    {
        Vec3 origin;
        Vec3 direction;
    };

    // Converts between the world and logical units on the screen. None of it depends on the depth range of the
    // projection, so reversed and infinite depth work as well.
    class GizmoView
    {
    public:
        // Returns nothing when the matrices cannot be inverted or the area is empty.
        static std::optional<GizmoView> create(const GizmoCamera& camera, const Rect& area);

        // Returns nothing for points behind the camera.
        std::optional<Vec2> Project(Vec3 point) const;
        // The points in the world that are shown at position. The direction can lead towards the camera.
        Line3               GetLine(Vec2 position) const;
        // Where the line at position goes through a plane, if that is in front of the camera.
        std::optional<Vec3> HitPlane(Vec2 position, Vec3 point, Vec3 normal) const;
        // How far along an axis the point is that is shown closest to position, if that is in front of the camera.
        std::optional<float> HitAxis(Vec2 position, Vec3 point, Vec3 axis) const;

        Vec3 GetDirectionToCamera(Vec3 point) const;
        // The length in the world that is one unit long on the screen when it is seen from the side at point.
        float GetUnitLength(Vec3 point) const;

    private:
        using Matrix = std::array<double, 16>;

        GizmoView() = default;

        static std::optional<Matrix> invert(const Matrix& matrix);

        double GetDepth(Vec3 point) const;

        // Doubles, because the inverse of a projection loses too much precision otherwise.
        Matrix mMatrix{};
        Matrix mInverse{};
        Rect   mArea;
        Vec3   mEye;
        Vec3   mBackward;
        Vec3   mRight;
        bool   mPerspective{};
        bool   mClipYDown{};
    };
}
