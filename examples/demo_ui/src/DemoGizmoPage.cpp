#include "DemoUi.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <kxui/gizmo/GizmoBuilder.h>

namespace demo
{
    namespace details
    {
        constexpr kxui::Color     kSceneBackground{22, 24, 32};
        constexpr kxui::Color     kGridLine{52, 57, 74};
        constexpr kxui::Color     kCube{150, 160, 190};
        constexpr kxui::Transform kCubeStart{.position = {0.f, 0.5f, 0.f}};

        // A cube on a grid. A real application draws its scene with the graphics library instead, and only needs a Gizmo
        // on top of it. This one is derived from it so that the demo works with every renderer.
        class SceneView : public kxui::Gizmo
        {
        public:
            SceneView()
            {
                SetTransform(kCubeStart);
            }

            void Record(const kxui::Transform& transform)
            {
                mHistory.push_back(transform);
            }

            void Undo()
            {
                if (mHistory.empty())
                    return;
                SetTransform(mHistory.back());
                mHistory.pop_back();
            }

            // Everything apart from the handles turns the camera.
            Widget* HitTest(kxui::Vec2 position) override
            {
                return IsReachable() && GetBounds().Contains(position) ? this : nullptr;
            }

        protected:
            void ArrangeContent(const kxui::Rect& bounds) override
            {
                UpdateCamera();
            }

            void HandlePress(kxui::Vec2 position, int clickCount) override
            {
                Gizmo::HandlePress(position, clickCount);
                mPointer = position;
            }

            void HandleDrag(kxui::Vec2 position) override
            {
                constexpr float kTurnSpeed{0.01f};

                if (IsDragging())
                {
                    Gizmo::HandleDrag(position);
                    return;
                }
                const kxui::Vec2 moved{position - std::exchange(mPointer, position)};
                mYaw -= moved.x * kTurnSpeed;
                mPitch = std::clamp(mPitch + moved.y * kTurnSpeed, -1.5f, 1.5f);
                UpdateCamera();
            }

            bool HandleScroll(kxui::Vec2 lines) override
            {
                mDistance = std::clamp(mDistance * std::pow(0.9f, lines.y), 2.f, 30.f);
                UpdateCamera();
                return true;
            }

            void PaintContent(kxui::Painter& painter) const override
            {
                painter.FillRect(GetBounds(), kSceneBackground, 6.f);
                painter.PushClip(GetBounds());
                PaintGrid(painter);
                PaintCube(painter);
                painter.PopClip();
                Gizmo::PaintContent(painter);
            }

        private:
            void UpdateCamera()
            {
                const auto& bounds{GetBounds()};
                if (bounds.width <= 0.f || bounds.height <= 0.f)
                    return;

                const kxui::Vec3 direction{
                    std::cos(mPitch) * std::sin(mYaw), std::sin(mPitch), std::cos(mPitch) * std::cos(mYaw)
                };
                mEye = direction * mDistance;
                SetCamera({
                    .view = kxui::make_look_at(mEye, {}, {0.f, 1.f, 0.f}),
                    .projection = kxui::make_perspective(0.8f, bounds.width / bounds.height, 0.1f, 100.f)
                });
            }

            void PaintGrid(kxui::Painter& painter) const
            {
                constexpr int   kLines{5};
                constexpr float kExtent{static_cast<float>(kLines)};

                const auto paintLine{[this, &painter](kxui::Vec3 from, kxui::Vec3 to)
                {
                    // In short pieces, because the part behind the camera is left out.
                    constexpr int kPieces{10};
                    const auto    step{(to - from) * (1.f / kPieces)};
                    for (int i{}; i < kPieces; ++i)
                    {
                        const auto start{Project(from + step * static_cast<float>(i))};
                        const auto end{Project(from + step * static_cast<float>(i + 1))};
                        if (start && end)
                            painter.DrawLine(*start, *end, 1.f, kGridLine);
                    }
                }};
                for (int i{-kLines}; i <= kLines; ++i)
                {
                    const auto offset{static_cast<float>(i)};
                    paintLine({offset, 0.f, -kExtent}, {offset, 0.f, kExtent});
                    paintLine({-kExtent, 0.f, offset}, {kExtent, 0.f, offset});
                }
            }

            void PaintCube(kxui::Painter& painter) const
            {
                constexpr kxui::Vec3 kAxes[]{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}};
                constexpr kxui::Vec3 kLight{0.35f, 0.85f, 0.4f};

                const auto& transform{*GetTransform()};
                const auto  place{[&transform](kxui::Vec3 point) -> kxui::Vec3
                {
                    const auto& scale{transform.scale};
                    return transform.position +
                           kxui::rotate(transform.rotation, {point.x * scale.x, point.y * scale.y, point.z * scale.z});
                }};
                for (size_t axis{}; axis < std::size(kAxes); ++axis)
                    for (const float side : {-0.5f, 0.5f})
                    {
                        const auto normal{kxui::rotate(transform.rotation, kAxes[axis] * (side * 2.f))};
                        const auto center{kAxes[axis] * side};
                        // Only the faces towards the camera. A cube needs no other sorting.
                        if (kxui::dot(normal, mEye - place(center)) <= 0.f)
                            continue;

                        const auto              u{kAxes[(axis + 1) % 3] * 0.5f};
                        const auto              v{kAxes[(axis + 2) % 3] * 0.5f};
                        std::vector<kxui::Vec2> corners;
                        for (const auto corner : {center - u - v, center + u - v, center + u + v, center - u + v})
                            if (const auto point{Project(place(corner))})
                                corners.push_back(*point);
                        const float light{0.55f + 0.4f * std::max(0.f, kxui::dot(normal, kLight))};
                        if (corners.size() == 4)
                            painter.FillPolygon(corners, kxui::mix({}, kCube, light));
                    }
            }

            std::vector<kxui::Transform> mHistory;
            kxui::Vec3                   mEye;
            kxui::Vec2                   mPointer;
            float                        mYaw{0.6f};
            float                        mPitch{0.45f};
            float                        mDistance{6.f};
        };

        std::string describe(const kxui::Transform& transform)
        {
            const auto& [position, rotation, scale]{transform};
            const float angle{2.f * std::acos(std::min(1.f, std::abs(rotation.w))) * 180.f / std::numbers::pi_v<float>};
            return std::format("Position {:.2f}, {:.2f}, {:.2f}   Turned by {:.0f}°   Scale {:.2f}, {:.2f}, {:.2f}", position.x,
                               position.y, position.z, angle, scale.x, scale.y, scale.z);
        }
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildGizmoPage()
    {
        constexpr kxui::GizmoSnap kSnap{.move = 0.5f, .rotate = std::numbers::pi_v<float> / 12.f, .scale = 0.25f};

        details::SceneView* scene{};
        kxui::Label*        status{};
        auto                statusLabel{kxui::label(details::describe(details::kCubeStart)).Bind(status)};
        auto                view{kxui::BasicGizmoBuilder<details::SceneView>{std::in_place}.Bind(scene).Size({480.f, 380.f})};
        view
            .OnChange([status](const kxui::Transform& transform) { status->SetText(details::describe(transform)); })
            .OnFinish([scene](const kxui::Transform& before, const kxui::Transform&) { scene->Record(before); });

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::row()
                .Spacing(12.f)
                .AlignItems(kxui::Align::Center)
                .Child(kxui::dropdown({"Move", "Rotate", "Scale"}).Selected(0).OnChange([scene](size_t index)
                {
                    scene->SetMode(static_cast<kxui::GizmoMode>(index));
                }))
                .Child(kxui::dropdown({"World axes", "Local axes"}).Selected(0).OnChange([scene](size_t index)
                {
                    scene->SetSpace(static_cast<kxui::GizmoSpace>(index));
                }))
                .Child(kxui::checkbox("Snap").OnChange([scene, kSnap](bool checked)
                {
                    scene->SetSnap(checked ? kSnap : kxui::GizmoSnap{});
                }))
                .Child(kxui::button("Undo").OnClick([scene, status]
                {
                    scene->Undo();
                    status->SetText(details::describe(*scene->GetTransform()));
                })))
            .Child(std::move(view).Grow())
            .Child(std::move(statusLabel))
            .Child(kxui::label("Drag a handle, and press Escape to cancel. Drag anywhere else to turn the camera, and use the "
                               "wheel to zoom.").FontSize(14.f).TextColor({128, 136, 156}))
            .Build();
    }
}
