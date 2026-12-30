#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>

#include "kxui/gizmo/Math.h"
#include "kxui/widgets/Widget.h"

namespace kxui
{
    namespace details
    {
        struct GizmoFrame;
    }

    enum class GizmoMode : uint8_t
    {
        Move,
        Rotate,
        Scale
    };

    enum class GizmoSpace : uint8_t
    {
        World,
        Local
    };

    // The matrices that the host draws its scene with. Any depth range works, but with an orthographic projection the depth
    // has to grow with the distance.
    struct GizmoCamera
    {
        Mat4 view;
        Mat4 projection;
        // Set it when Y points down in clip space, like in Vulkan without a flipped viewport.
        bool clipYDown{};

        constexpr bool operator==(const GizmoCamera&) const = default;
    };

    // Zero turns the steps off.
    struct GizmoSnap
    {
        float move{};
        // In radians.
        float rotate{};
        float scale{};

        constexpr bool operator==(const GizmoSnap&) const = default;
    };

    struct GizmoColors
    {
        // For the X, Y and Z axis.
        std::array<Color, 3> axes{{{236, 82, 92}, {122, 196, 80}, {78, 142, 250}}};
        Color                center{226, 229, 236};
        // The handle under the pointer or being dragged.
        Color                highlight{255, 200, 64};
    };

    // Handles for moving, rotating and scaling an object in a 3D view. The widget covers the view that the host draws its
    // scene in, and the camera fills its bounds. The pointer only belongs to the widget while it is over a handle, so the
    // host can use everything else. Escape cancels a drag.
    class Gizmo : public Widget
    {
    public:
        using OnChange = std::function<void(const Transform&)>;
        using OnFinish = std::function<void(const Transform& before, const Transform& after)>;

        Gizmo();

        void SetCamera(const GizmoCamera& camera);

        const std::optional<Transform>& GetTransform() const;
        // The object in world space, or nothing to hide the handles. Does not call OnChange.
        void SetTransform(const std::optional<Transform>& transform);

        GizmoMode  GetMode() const;
        void       SetMode(GizmoMode mode);
        GizmoSpace GetSpace() const;
        // The axes for moving and rotating. Scaling always uses the ones of the object.
        void       SetSpace(GizmoSpace space);
        // Steps are counted from where a drag starts. They can change during a drag, for example while a key is held.
        void       SetSnap(const GizmoSnap& snap);

        // Drawn below the handles, stretched to the bounds. For hosts that render the scene into a texture.
        void SetTexture(std::optional<TextureId> texture);
        // The size that the widget asks for. It can still grow.
        void SetSize(Vec2 size);
        // The length of an axis on the screen.
        void SetHandleSize(float size);
        void SetColors(const GizmoColors& colors);

        // Called on every change while the user drags, and with the original transform when the drag is cancelled.
        void SetOnChange(OnChange onChange);
        // Called once after a drag that changed something, for example to record a step for undo.
        void SetOnFinish(OnFinish onFinish);

        bool IsDragging() const;
        // Goes back to where the drag started.
        void CancelDrag();

        // Where a point of the world is shown, for example to place a label. Empty when it is behind the camera.
        std::optional<Vec2> Project(Vec3 point) const;

        bool        IsInteractive() const override;
        bool        IsFocusable() const override;
        bool        IsOpaque() const override;
        CursorShape GetCursorShape() const override;
        Widget*     HitTest(Vec2 position) override;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandleInteractionChanged() override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        void HandleRelease(Vec2 position) override;
        void HandleHover(Vec2 position) override;
        bool HandlesDragging() const override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        enum class Handle : uint8_t
        {
            None,
            // Along or around one axis.
            X,
            Y,
            Z,
            // In the plane that is perpendicular to the axis.
            PlaneX,
            PlaneY,
            PlaneZ,
            // Parallel to the screen, or all axes at once when scaling.
            Center
        };

        struct Drag
        {
            Handle              handle{Handle::None};
            Transform           start;
            Vec2                pointerStart;
            Vec2                pointer;
            // The axes at the start, because local ones turn together with the object.
            std::array<Vec3, 3> axes;
            // Perpendicular to the plane that is moved in or rotated in.
            Vec3                normal;
            // Where the plane was grabbed when moving, or the direction from the center to it when rotating.
            Vec3                grab;
            // Position along the axis, or angle inside of the plane, when the drag started.
            float               reference{};
            // World length of an axis.
            float               size{};
            // Set when a ring is seen from its edge. Dragging along this direction on the screen turns the object then.
            std::optional<Vec2> tangent;
            // Without snapping.
            float               angle{};
            float               snappedAngle{};
            float               factor{1.f};
        };

        static bool   is_axis(Handle handle);
        static bool   is_plane(Handle handle);
        // The axis that the handle belongs to, as an index.
        static size_t get_axis(Handle handle);

        std::optional<details::GizmoFrame> CreateFrame() const;
        Handle FindHandle(Vec2 position) const;
        Color  GetHandleColor(Handle handle) const;

        bool BeginDrag(const details::GizmoFrame& frame, Handle handle, Vec2 position);
        // Each returns nothing while the pointer is where no sensible result exists, like above the horizon.
        std::optional<Transform> Move(const details::GizmoFrame& frame, Vec2 position) const;
        std::optional<Transform> Rotate(const details::GizmoFrame& frame, Vec2 position);
        std::optional<Transform> Scale(const details::GizmoFrame& frame, Vec2 position);
        void                     FinishDrag();
        void                     ChangeTransform(const Transform& transform);

        void PaintAxes(Painter& painter, const details::GizmoFrame& frame) const;
        void PaintPlanes(Painter& painter, const details::GizmoFrame& frame) const;
        void PaintCenter(Painter& painter, const details::GizmoFrame& frame) const;
        void PaintRings(Painter& painter, const details::GizmoFrame& frame) const;
        void PaintReadout(Painter& painter) const;

        GizmoCamera              mCamera;
        std::optional<Transform> mTransform;
        std::optional<TextureId> mTexture;
        GizmoColors              mColors;
        GizmoSnap                mSnap;
        Drag                     mDrag;
        Vec2                     mSize;
        float                    mHandleSize;
        GizmoMode                mMode;
        GizmoSpace               mSpace;
        Handle                   mHoveredHandle;
        OnChange                 mOnChange;
        OnFinish                 mOnFinish;
    };
}
