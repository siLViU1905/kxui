#include "kxui/gizmo/Gizmo.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include "GizmoView.h"
#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float kPi{std::numbers::pi_v<float>};
        constexpr float kPickDistance{8.f};
        constexpr int   kRingSegments{64};
        // Below this slope a ring is dragged along its edge instead of around its center.
        constexpr float kMinRingSlope{0.25f};
        constexpr float kMinScaleFactor{0.001f};

        struct GizmoFrame
        {
            GizmoView           view;
            Vec3                center;
            Vec2                screenCenter;
            std::array<Vec3, 3> axes;
            Vec3                toCamera;
            // World length of an axis.
            float               size{};
            GizmoStyle          style;

            // Axes that point at the camera cannot be used, so they fade out.
            float GetAxisOpacity(size_t axis) const
            {
                const float slope{dot(axes[axis], toCamera)};
                return std::clamp((std::sqrt(std::max(0.f, 1.f - slope * slope)) - 0.12f) / 0.1f, 0.f, 1.f);
            }

            // The same for planes that are seen from their edge.
            float GetPlaneOpacity(size_t axis) const
            {
                return std::clamp((std::abs(dot(axes[axis], toCamera)) - 0.12f) / 0.1f, 0.f, 1.f);
            }

            // Lies on the side of the camera. Empty when a corner is behind it.
            std::vector<Vec2> GetPlaneCorners(size_t axis) const
            {
                const auto towardsCamera{[this](Vec3 direction) { return dot(direction, toCamera) < 0.f ? direction * -1.f : direction; }};
                const Vec3 u{towardsCamera(axes[(axis + 1) % 3]) * size};
                const Vec3 v{towardsCamera(axes[(axis + 2) % 3]) * size};

                std::vector<Vec2> corners;
                const float start{style.planeStart};
                const float end{style.planeEnd};
                for (const auto& [x, y] : {Vec2{start, start}, Vec2{end, start}, Vec2{end, end}, Vec2{start, end}})
                    if (const auto corner{view.Project(center + u * x + v * y)})
                        corners.push_back(*corner);
                return corners.size() == 4 ? corners : std::vector<Vec2>{};
            }

            // Points in the world. Only the half that faces the camera, unless the whole ring does.
            std::vector<Vec3> GetRing(Vec3 normal, float radius, bool whole) const
            {
                constexpr float kFacing{0.995f};

                const float slope{dot(normal, toCamera)};
                whole |= std::abs(slope) > kFacing;
                const Vec3  other{std::abs(normal.x) < 0.7f ? Vec3{1.f, 0.f, 0.f} : Vec3{0.f, 1.f, 0.f}};
                const Vec3  u{normalize(whole ? cross(normal, other) : toCamera - normal * slope)};
                const Vec3  v{cross(normal, u)};
                const int   segments{whole ? kRingSegments : kRingSegments / 2};
                const float start{whole ? 0.f : -kPi / 2.f};

                std::vector<Vec3> points;
                for (int i{}; i <= segments; ++i)
                {
                    const float angle{start + static_cast<float>(i) * 2.f * kPi / static_cast<float>(kRingSegments)};
                    points.push_back(center + (u * std::cos(angle) + v * std::sin(angle)) * radius);
                }
                return points;
            }
        };

        constexpr Vec3 kUnitAxes[]{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}};
        constexpr std::string_view kAxisNames[]{"X", "Y", "Z"};

        float distance_between(Vec2 a, Vec2 b)
        {
            return std::hypot(a.x - b.x, a.y - b.y);
        }

        // Relative position of the closest point on a line segment.
        float get_closest(Vec2 point, Vec2 from, Vec2 to)
        {
            const Vec2  line{to - from};
            const Vec2  offset{point - from};
            const float squared{line.x * line.x + line.y * line.y};
            return squared > 0.f ? std::clamp((offset.x * line.x + offset.y * line.y) / squared, 0.f, 1.f) : 0.f;
        }

        float distance_to_segment(Vec2 point, Vec2 from, Vec2 to)
        {
            return distance_between(point, from + (to - from) * get_closest(point, from, to));
        }

        // For convex polygons.
        bool contains(std::span<const Vec2> polygon, Vec2 point)
        {
            bool left{};
            bool right{};
            for (size_t i{}; i < polygon.size(); ++i)
            {
                const Vec2  edge{polygon[(i + 1) % polygon.size()] - polygon[i]};
                const Vec2  offset{point - polygon[i]};
                const float side{edge.x * offset.y - edge.y * offset.x};
                left |= side < 0.f;
                right |= side > 0.f;
            }
            return !polygon.empty() && left != right;
        }

        float snap(float value, float step)
        {
            return step > 0.f ? std::round(value / step) * step : value;
        }

        // Steps through the scale itself, so that it ends up on multiples of the step.
        float snap_scale(float scale, float factor, float step)
        {
            const float result{scale * std::max(factor, kMinScaleFactor)};
            if (step <= 0.f)
                return result;
            return std::copysign(std::max(step, std::abs(snap(result, step))), scale);
        }

        Color fade(Color color, float opacity)
        {
            color.a = static_cast<uint8_t>(std::lround(static_cast<float>(color.a) * opacity));
            return color;
        }

        void draw_path(Painter& painter, std::span<const std::optional<Vec2>> points, float width, Color color)
        {
            for (size_t i{1}; i < points.size(); ++i)
                if (points[i - 1] && points[i])
                    painter.DrawLine(*points[i - 1], *points[i], width, color);
        }

        std::vector<std::optional<Vec2>> project_all(const GizmoView& view, std::span<const Vec3> points)
        {
            std::vector<std::optional<Vec2>> result;
            for (const auto point : points)
                result.push_back(view.Project(point));
            return result;
        }

        void fill_circle(Painter& painter, Vec2 center, float radius, Color color)
        {
            std::array<Vec2, 24> points;
            for (size_t i{}; i < points.size(); ++i)
            {
                const float angle{static_cast<float>(i) * 2.f * kPi / static_cast<float>(points.size())};
                points[i] = center + Vec2{std::cos(angle), std::sin(angle)} * radius;
            }
            painter.FillPolygon(points, color);
        }
    }

    Gizmo::Gizmo() : mSize{320.f, 240.f},
                     mMode(GizmoMode::Move),
                     mSpace(GizmoSpace::World),
                     mHoveredHandle(Handle::None)
    {
    }

    void Gizmo::SetCamera(const GizmoCamera& camera)
    {
        // Hosts call this on every frame, and an unchanged one should not be painted again.
        if (mCamera == camera)
            return;

        mCamera = camera;
        InvalidatePaint();
    }

    const std::optional<Transform>& Gizmo::GetTransform() const
    {
        return mTransform;
    }

    void Gizmo::SetTransform(const std::optional<Transform>& transform)
    {
        if (mTransform == transform)
            return;

        mTransform = transform;
        if (!mTransform)
        {
            mDrag = {};
            mHoveredHandle = Handle::None;
        }
        InvalidatePaint();
    }

    GizmoMode Gizmo::GetMode() const
    {
        return mMode;
    }

    void Gizmo::SetMode(GizmoMode mode)
    {
        if (mMode == mode)
            return;

        FinishDrag();
        mMode = mode;
        mHoveredHandle = Handle::None;
        InvalidatePaint();
    }

    GizmoSpace Gizmo::GetSpace() const
    {
        return mSpace;
    }

    void Gizmo::SetSpace(GizmoSpace space)
    {
        if (mSpace == space)
            return;

        mSpace = space;
        InvalidatePaint();
    }

    void Gizmo::SetSnap(const GizmoSnap& snap)
    {
        if (mSnap == snap)
            return;

        mSnap = snap;
        HandleDrag(mDrag.pointer);
    }

    void Gizmo::SetTexture(std::optional<TextureId> texture)
    {
        mTexture = texture;
        InvalidatePaint();
    }

    void Gizmo::SetSize(Vec2 size)
    {
        mSize = size;
        InvalidateLayout();
    }

    void Gizmo::SetHandleSize(float size)
    {
        mHandleSize = size;
        InvalidatePaint();
    }

    void Gizmo::SetColors(const GizmoColors& colors)
    {
        mColors = colors;
        InvalidatePaint();
    }

    void Gizmo::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void Gizmo::SetOnFinish(OnFinish onFinish)
    {
        mOnFinish = std::move(onFinish);
    }

    bool Gizmo::IsDragging() const
    {
        return mDrag.handle != Handle::None;
    }

    void Gizmo::CancelDrag()
    {
        if (!IsDragging())
            return;

        const auto start{mDrag.start};
        mDrag = {};
        InvalidatePaint();
        ChangeTransform(start);
    }

    std::optional<Vec2> Gizmo::Project(Vec3 point) const
    {
        const auto view{details::GizmoView::create(mCamera, GetBounds())};
        return view ? view->Project(point) : std::nullopt;
    }

    bool Gizmo::IsInteractive() const
    {
        return true;
    }

    bool Gizmo::IsFocusable() const
    {
        // Only takes the keyboard during a drag, for Escape. The host keeps its shortcuts the rest of the time.
        return IsPressed();
    }

    bool Gizmo::IsOpaque() const
    {
        return false;
    }

    CursorShape Gizmo::GetCursorShape() const
    {
        return IsDragging() || mHoveredHandle != Handle::None ? CursorShape::Hand : CursorShape::Arrow;
    }

    Widget* Gizmo::HitTest(Vec2 position)
    {
        // Tooltips and drop targets work in the whole area.
        if (auto* hit{Widget::HitTest(position)})
            return hit;
        const bool reachable{IsReachable() && GetBounds().Contains(position)};
        return reachable && (IsDragging() || FindHandle(position) != Handle::None) ? this : nullptr;
    }

    Vec2 Gizmo::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return mSize;
    }

    bool Gizmo::is_axis(Handle handle)
    {
        return handle == Handle::X || handle == Handle::Y || handle == Handle::Z;
    }

    bool Gizmo::is_plane(Handle handle)
    {
        return handle == Handle::PlaneX || handle == Handle::PlaneY || handle == Handle::PlaneZ;
    }

    size_t Gizmo::get_axis(Handle handle)
    {
        const auto first{is_plane(handle) ? Handle::PlaneX : Handle::X};
        return static_cast<size_t>(handle) - static_cast<size_t>(first);
    }

    std::optional<details::GizmoFrame> Gizmo::CreateFrame() const
    {
        if (!mTransform)
            return std::nullopt;
        const auto view{details::GizmoView::create(mCamera, GetBounds())};
        if (!view)
            return std::nullopt;
        const auto screenCenter{view->Project(mTransform->position)};
        if (!screenCenter)
            return std::nullopt;

        const auto          style{GetGizmoStyle()};
        details::GizmoFrame frame{
            .view = *view,
            .center = mTransform->position,
            .screenCenter = *screenCenter,
            .axes = {details::kUnitAxes[0], details::kUnitAxes[1], details::kUnitAxes[2]},
            .toCamera = view->GetDirectionToCamera(mTransform->position),
            .size = view->GetUnitLength(mTransform->position) * style.handleSize,
            .style = style
        };
        if (mSpace == GizmoSpace::Local || mMode == GizmoMode::Scale)
            for (auto& axis : frame.axes)
                axis = rotate(mTransform->rotation, axis);
        return frame;
    }

    Gizmo::Handle Gizmo::FindHandle(Vec2 position) const
    {
        const auto frame{CreateFrame()};
        if (!frame)
            return Handle::None;

        const auto& style{frame->style};
        const float headSize{mMode == GizmoMode::Move ? style.arrowWidth : mMode == GizmoMode::Scale ? style.boxSize : 0.f};
        Handle      best{Handle::None};
        // Large handles can be hit everywhere.
        float       bestDistance{std::max({details::kPickDistance, style.lineWidth / 2.f, headSize / 2.f})};
        const auto  offer{[&best, &bestDistance](Handle handle, float distance)
        {
            if (distance > bestDistance)
                return;
            best = handle;
            bestDistance = distance;
        }};

        if (mMode == GizmoMode::Rotate)
        {
            const auto offerRing{[&offer, &frame, position](Handle handle, std::span<const Vec3> ring)
            {
                const auto points{details::project_all(frame->view, ring)};
                for (size_t i{1}; i < points.size(); ++i)
                    if (points[i - 1] && points[i])
                        offer(handle, details::distance_to_segment(position, *points[i - 1], *points[i]));
            }};
            offerRing(Handle::Center, frame->GetRing(frame->toCamera, frame->size * style.viewRingScale, true));
            for (const auto handle : {Handle::X, Handle::Y, Handle::Z})
                offerRing(handle, frame->GetRing(frame->axes[get_axis(handle)], frame->size, false));
            return best;
        }

        if (details::distance_between(position, frame->screenCenter) <= style.centerRadius + 2.f)
            return Handle::Center;
        for (const auto handle : {Handle::X, Handle::Y, Handle::Z})
        {
            const Vec3 axis{frame->axes[get_axis(handle)] * frame->size};
            const auto from{frame->view.Project(frame->center + axis * style.axisStart)};
            const auto to{frame->view.Project(frame->center + axis)};
            if (from && to && frame->GetAxisOpacity(get_axis(handle)) > 0.f)
                offer(handle, details::distance_to_segment(position, *from, *to));
        }
        if (best != Handle::None || mMode == GizmoMode::Scale)
            return best;

        // The plane that faces the camera the most wins where they overlap.
        float bestSlope{};
        for (const auto handle : {Handle::PlaneX, Handle::PlaneY, Handle::PlaneZ})
        {
            const size_t axis{get_axis(handle)};
            const float  slope{std::abs(dot(frame->axes[axis], frame->toCamera))};
            if (slope > bestSlope && frame->GetPlaneOpacity(axis) > 0.f && details::contains(frame->GetPlaneCorners(axis), position))
            {
                best = handle;
                bestSlope = slope;
            }
        }
        return best;
    }

    void Gizmo::HandleHover(Vec2 position)
    {
        const auto handle{FindHandle(position)};
        if (mHoveredHandle == handle)
            return;

        mHoveredHandle = handle;
        InvalidatePaint();
    }

    void Gizmo::HandleInteractionChanged()
    {
        if (!IsHovered())
            mHoveredHandle = Handle::None;
        // The press can end without a release, for example when the window loses the focus.
        if (!IsPressed() && IsDragging())
        {
            FinishDrag();
            if (auto* context{GetContext()})
                context->ReleaseInteraction(*this);
        }
    }

    bool Gizmo::HandlesDragging() const
    {
        return true;
    }

    void Gizmo::HandlePress(Vec2 position, int clickCount)
    {
        const auto frame{CreateFrame()};
        const auto handle{FindHandle(position)};
        if (frame && handle != Handle::None && !BeginDrag(*frame, handle, position))
            mDrag = {};
        InvalidatePaint();
    }

    bool Gizmo::BeginDrag(const details::GizmoFrame& frame, Handle handle, Vec2 position)
    {
        mDrag = {.handle = handle, .start = *mTransform, .pointerStart = position, .pointer = position, .axes = frame.axes,
                 .size = frame.size};
        mDrag.normal = handle == Handle::Center ? frame.toCamera : frame.axes[get_axis(handle)];

        if (mMode == GizmoMode::Rotate)
        {
            const bool  center{handle == Handle::Center};
            const float radius{frame.size * (center ? frame.style.viewRingScale : 1.f)};
            const auto  ring{frame.GetRing(mDrag.normal, radius, center)};
            const auto  points{details::project_all(frame.view, ring)};
            float       closest{std::numeric_limits<float>::max()};
            for (size_t i{1}; i < points.size(); ++i)
            {
                if (!points[i - 1] || !points[i])
                    continue;
                const float distance{details::distance_to_segment(position, *points[i - 1], *points[i])};
                if (distance >= closest)
                    continue;
                closest = distance;
                const float amount{details::get_closest(position, *points[i - 1], *points[i])};
                mDrag.grab = normalize(ring[i - 1] + (ring[i] - ring[i - 1]) * amount - frame.center);
            }

            const Vec3 sideways{cross(mDrag.normal, mDrag.grab)};
            if (std::abs(dot(mDrag.normal, frame.toCamera)) < details::kMinRingSlope)
            {
                const auto from{frame.view.Project(frame.center + mDrag.grab * radius)};
                const auto to{frame.view.Project(frame.center + mDrag.grab * radius + sideways * (radius * 0.1f))};
                if (!from || !to)
                    return false;
                const float distance{details::distance_between(*from, *to)};
                if (distance <= 0.f)
                    return false;
                mDrag.tangent = (*to - *from) * (1.f / distance);
                return true;
            }
            const auto hit{frame.view.HitPlane(position, frame.center, mDrag.normal)};
            if (!hit)
                return false;
            const Vec3 offset{*hit - frame.center};
            mDrag.reference = std::atan2(dot(offset, sideways), dot(offset, mDrag.grab));
            return true;
        }

        if (is_axis(handle))
        {
            const auto distance{frame.view.HitAxis(position, frame.center, mDrag.normal)};
            mDrag.reference = distance.value_or(0.f);
            return distance.has_value();
        }
        if (mMode == GizmoMode::Scale)
            return true;

        const auto hit{frame.view.HitPlane(position, frame.center, mDrag.normal)};
        mDrag.grab = hit.value_or(Vec3{});
        return hit.has_value();
    }

    void Gizmo::HandleDrag(Vec2 position)
    {
        const auto frame{IsDragging() ? CreateFrame() : std::nullopt};
        if (!frame)
            return;

        mDrag.pointer = position;
        InvalidatePaint();
        std::optional<Transform> result;
        switch (mMode)
        {
            case GizmoMode::Move: result = Move(*frame, position); break;
            case GizmoMode::Rotate: result = Rotate(*frame, position); break;
            case GizmoMode::Scale: result = Scale(*frame, position); break;
        }
        if (result)
            ChangeTransform(*result);
    }

    std::optional<Transform> Gizmo::Move(const details::GizmoFrame& frame, Vec2 position) const
    {
        auto result{mDrag.start};
        if (is_axis(mDrag.handle))
        {
            const auto distance{frame.view.HitAxis(position, result.position, mDrag.normal)};
            if (!distance)
                return std::nullopt;
            result.position = result.position + mDrag.normal * details::snap(*distance - mDrag.reference, mSnap.move);
            return result;
        }

        const auto hit{frame.view.HitPlane(position, result.position, mDrag.normal)};
        if (!hit)
            return std::nullopt;
        const Vec3 moved{*hit - mDrag.grab};
        if (mSnap.move <= 0.f)
        {
            result.position = result.position + moved;
            return result;
        }
        // Snapped along the axes. The one across a plane contributes nothing, apart from rounding errors.
        for (size_t i{}; i < mDrag.axes.size(); ++i)
            if (!is_plane(mDrag.handle) || i != get_axis(mDrag.handle))
                result.position = result.position + mDrag.axes[i] * details::snap(dot(moved, mDrag.axes[i]), mSnap.move);
        return result;
    }

    std::optional<Transform> Gizmo::Rotate(const details::GizmoFrame& frame, Vec2 position)
    {
        if (mDrag.tangent)
        {
            const Vec2 moved{position - mDrag.pointerStart};
            mDrag.angle = (moved.x * mDrag.tangent->x + moved.y * mDrag.tangent->y) / frame.style.handleSize;
        }
        else
        {
            const auto hit{frame.view.HitPlane(position, frame.center, mDrag.normal)};
            if (!hit)
                return std::nullopt;
            // Adds up the way since the last position, so that more than one turn is possible.
            const Vec3  offset{*hit - frame.center};
            const float angle{std::atan2(dot(offset, cross(mDrag.normal, mDrag.grab)), dot(offset, mDrag.grab)) - mDrag.reference};
            mDrag.angle += std::remainder(angle - mDrag.angle, 2.f * details::kPi);
        }
        mDrag.snappedAngle = details::snap(mDrag.angle, mSnap.rotate);

        auto result{mDrag.start};
        result.rotation = normalize(make_rotation(mDrag.normal, mDrag.snappedAngle) * result.rotation);
        return result;
    }

    std::optional<Transform> Gizmo::Scale(const details::GizmoFrame& frame, Vec2 position)
    {
        auto  result{mDrag.start};
        auto& scale{result.scale};
        if (mDrag.handle == Handle::Center)
        {
            // Right and up make it larger.
            const Vec2 moved{position - mDrag.pointerStart};
            mDrag.factor = std::max(details::kMinScaleFactor, 1.f + (moved.x - moved.y) / frame.style.handleSize);
            if (mSnap.scale > 0.f)
                mDrag.factor = std::max(mSnap.scale, details::snap(mDrag.factor, mSnap.scale));
            scale = scale * mDrag.factor;
            return result;
        }

        const auto distance{frame.view.HitAxis(position, frame.center, mDrag.normal)};
        if (!distance)
            return std::nullopt;
        const float factor{1.f + (*distance - mDrag.reference) / mDrag.size};
        float&      value{mDrag.handle == Handle::X ? scale.x : mDrag.handle == Handle::Y ? scale.y : scale.z};
        const float before{value};
        value = details::snap_scale(before, factor, mSnap.scale);
        mDrag.factor = before != 0.f ? value / before : 1.f;
        return result;
    }

    void Gizmo::HandleRelease(Vec2 position)
    {
        FinishDrag();
        // Gives the keyboard back to the host. The next move finds out what is hovered.
        if (auto* context{GetContext()})
            context->ReleaseInteraction(*this);
    }

    bool Gizmo::HandleKey(const KeyPressed& event)
    {
        if (!IsDragging())
            return false;

        if (event.key == Key::Escape)
            CancelDrag();
        // Everything else waits as well, so that no shortcut changes the object in the middle of a drag.
        return true;
    }

    void Gizmo::FinishDrag()
    {
        if (!IsDragging())
            return;

        const auto before{mDrag.start};
        mDrag = {};
        InvalidatePaint();
        if (!mTransform || *mTransform == before)
            return;

        // Copied because the handlers may replace themselves or the transform.
        const auto after{*mTransform};
        if (const auto onFinish{mOnFinish})
            onFinish(before, after);
    }

    void Gizmo::ChangeTransform(const Transform& transform)
    {
        if (mTransform == transform)
            return;

        SetTransform(transform);
        if (const auto onChange{mOnChange})
            onChange(transform);
    }

    GizmoStyle Gizmo::GetGizmoStyle() const
    {
        const auto theme{GetTheme()};
        auto       style{theme.modules.Get<GizmoStyle>()};
        style.handleSize = mHandleSize.value_or(style.handleSize);
        style.colors = mColors.value_or(style.colors);
        return style;
    }

    Color Gizmo::GetHandleColor(Handle handle, const GizmoColors& colors) const
    {
        if (handle == (IsDragging() ? mDrag.handle : mHoveredHandle))
            return colors.highlight;
        return handle == Handle::Center ? colors.center : colors.axes[get_axis(handle)];
    }

    void Gizmo::PaintContent(Painter& painter) const
    {
        if (mTexture)
            painter.DrawImage(GetBounds(), *mTexture);

        const auto frame{CreateFrame()};
        if (!frame)
            return;

        painter.PushClip(GetBounds());
        if (mMode == GizmoMode::Rotate)
            PaintRings(painter, *frame);
        else
        {
            if (mMode == GizmoMode::Move)
                PaintPlanes(painter, *frame);
            PaintAxes(painter, *frame);
            PaintCenter(painter, *frame);
        }
        if (IsDragging())
            PaintReadout(painter, frame->style);
        painter.PopClip();
    }

    void Gizmo::PaintAxes(Painter& painter, const details::GizmoFrame& frame) const
    {
        const auto& style{frame.style};
        // Shows how far the object has been moved.
        if (const auto start{frame.view.Project(mDrag.start.position)}; mMode == GizmoMode::Move && IsDragging() && start)
        {
            painter.DrawLine(*start, frame.screenCenter, 1.f, details::fade(style.colors.center, 0.6f));
            details::fill_circle(painter, *start, 3.f, style.colors.center);
        }

        // From back to front.
        std::array handles{Handle::X, Handle::Y, Handle::Z};
        std::ranges::sort(handles, {}, [&frame](Handle handle) { return dot(frame.axes[get_axis(handle)], frame.toCamera); });
        for (const auto handle : handles)
        {
            const size_t index{get_axis(handle)};
            const bool   scaled{mDrag.handle == handle || mDrag.handle == Handle::Center};
            const Vec3   axis{frame.axes[index] * (frame.size * (mMode == GizmoMode::Scale && scaled ? mDrag.factor : 1.f))};
            const Color  color{details::fade(GetHandleColor(handle, style.colors), frame.GetAxisOpacity(index))};
            const auto   from{frame.view.Project(frame.center + axis * style.axisStart)};
            const auto   to{frame.view.Project(frame.center + axis)};
            if (!from || !to || color.a == 0)
                continue;

            const float distance{details::distance_between(*from, *to)};
            if (distance <= 0.f)
                continue;
            const Vec2 direction{(*to - *from) * (1.f / distance)};
            const Vec2 side{-direction.y, direction.x};
            if (mMode == GizmoMode::Scale)
            {
                const Vec2 along{direction * (style.boxSize / 2.f)};
                const Vec2 across{side * (style.boxSize / 2.f)};
                const Vec2 box[]{*to - along - across, *to + along - across, *to + along + across, *to - along + across};
                painter.DrawLine(*from, *to - along, style.lineWidth, color);
                painter.FillPolygon(box, color);
                continue;
            }
            const float arrow{std::min(style.arrowLength, distance)};
            const Vec2  base{*to - direction * arrow};
            const Vec2  half{side * (style.arrowWidth / 2.f)};
            const Vec2  head[]{*to, base + half, base - half};
            if (arrow < distance)
                painter.DrawLine(*from, base, style.lineWidth, color);
            painter.FillPolygon(head, color);
        }
    }

    void Gizmo::PaintPlanes(Painter& painter, const details::GizmoFrame& frame) const
    {
        const auto& style{frame.style};
        for (const auto handle : {Handle::PlaneX, Handle::PlaneY, Handle::PlaneZ})
        {
            const size_t axis{get_axis(handle)};
            const float  opacity{frame.GetPlaneOpacity(axis)};
            const auto   corners{frame.GetPlaneCorners(axis)};
            if (corners.empty() || opacity <= 0.f)
                continue;

            const Color color{details::fade(GetHandleColor(handle, style.colors), opacity)};
            painter.FillPolygon(corners, details::fade(color, style.planeOpacity));
            for (size_t i{}; i < corners.size(); ++i)
                painter.DrawLine(corners[i], corners[(i + 1) % corners.size()], style.outlineWidth, color);
        }
    }

    void Gizmo::PaintCenter(Painter& painter, const details::GizmoFrame& frame) const
    {
        const Color color{GetHandleColor(Handle::Center, frame.style.colors)};
        if (mMode == GizmoMode::Move)
        {
            details::fill_circle(painter, frame.screenCenter, frame.style.centerRadius, color);
            return;
        }
        const float half{frame.style.centerRadius - 1.f};
        const auto [x, y]{frame.screenCenter};
        const Vec2 box[]{{x - half, y - half}, {x + half, y - half}, {x + half, y + half}, {x - half, y + half}};
        painter.FillPolygon(box, color);
    }

    void Gizmo::PaintRings(Painter& painter, const details::GizmoFrame& frame) const
    {
        const auto& style{frame.style};
        const float viewRadius{frame.size * style.viewRingScale};
        if (IsDragging())
        {
            // The slice between where the ring was grabbed and where it is now.
            const float radius{mDrag.handle == Handle::Center ? viewRadius : frame.size};
            const float angle{std::clamp(mDrag.snappedAngle, -2.f * details::kPi, 2.f * details::kPi)};
            const int   segments{std::max(1, static_cast<int>(std::ceil(std::abs(angle) / (2.f * details::kPi) * details::kRingSegments)))};
            const Vec3  sideways{cross(mDrag.normal, mDrag.grab)};
            std::vector<Vec2> slice{frame.screenCenter};
            for (int i{}; i <= segments; ++i)
            {
                const float turn{angle * static_cast<float>(i) / static_cast<float>(segments)};
                if (const auto point{
                    frame.view.Project(frame.center + (mDrag.grab * std::cos(turn) + sideways * std::sin(turn)) * radius)
                })
                    slice.push_back(*point);
            }

            const Color color{GetHandleColor(mDrag.handle, style.colors)};
            painter.FillPolygon(slice, details::fade(color, style.sliceOpacity));
            details::draw_path(painter, details::project_all(frame.view, frame.GetRing(mDrag.normal, radius, true)),
                               style.lineWidth, color);
            if (slice.size() > 2)
            {
                painter.DrawLine(slice[0], slice[1], style.outlineWidth, color);
                painter.DrawLine(slice[0], slice.back(), style.outlineWidth, color);
            }
            return;
        }

        details::draw_path(painter, details::project_all(frame.view, frame.GetRing(frame.toCamera, viewRadius, true)),
                           style.viewRingWidth, GetHandleColor(Handle::Center, style.colors));
        for (const auto handle : {Handle::X, Handle::Y, Handle::Z})
            details::draw_path(painter, details::project_all(frame.view, frame.GetRing(frame.axes[get_axis(handle)], frame.size, false)),
                               style.lineWidth, GetHandleColor(handle, style.colors));
    }

    void Gizmo::PaintReadout(Painter& painter, const GizmoStyle& style) const
    {
        std::string text;
        switch (mMode)
        {
            case GizmoMode::Move:
            {
                const Vec3 moved{mTransform->position - mDrag.start.position};
                for (size_t i{}; i < mDrag.axes.size(); ++i)
                {
                    const bool changes{
                        mDrag.handle == Handle::Center || is_axis(mDrag.handle) == (i == get_axis(mDrag.handle))
                    };
                    if (!changes)
                        continue;
                    if (!text.empty())
                        text += "  ";
                    text += std::format("{} {:.2f}", details::kAxisNames[i], dot(moved, mDrag.axes[i]));
                }
                break;
            }
            case GizmoMode::Rotate: text = std::format("{:.1f}°", mDrag.snappedAngle * 180.f / details::kPi); break;
            case GizmoMode::Scale: text = std::format("× {:.2f}", mDrag.factor); break;
        }

        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const float fontSize{theme.fontSize * style.readoutFontScale};
        const Vec2  size{GetLayoutContext().MeasureText(text, fontSize) + style.readoutPadding.Size()};
        const Vec2  wanted{mDrag.pointer + style.readoutOffset};
        const Vec2  position{
            std::max(bounds.x, std::min(wanted.x, bounds.x + bounds.width - size.x)),
            std::max(bounds.y, std::min(wanted.y, bounds.y + bounds.height - size.y))
        };
        painter.FillRect({position.x, position.y, size.x, size.y}, style.readoutBackground.value_or(theme.popup),
                         theme.fieldRadius);
        painter.DrawString(position + Vec2{style.readoutPadding.left, style.readoutPadding.top}, text, fontSize,
                           style.readoutText.value_or(theme.text));
    }
}
