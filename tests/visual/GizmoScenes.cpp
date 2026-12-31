#include <kxui/gizmo/GizmoBuilder.h>

#include "VisualTest.h"

namespace visual
{
    TEST_F(VisualTest, Gizmos)
    {
        SetDisplay({360.f, 360.f});
        const auto show{[this](kxui::GizmoMode mode)
        {
            Show(kxui::gizmo()
                .Camera({kxui::make_look_at({3.f, 4.f, 8.f}, {}, {0.f, 1.f, 0.f}), kxui::make_perspective(0.8f, 1.f, 0.1f, 100.f)})
                .Target(kxui::Transform{})
                .Mode(mode));
        }};
        show(kxui::GizmoMode::Move);
        Check("gizmo_move");
        show(kxui::GizmoMode::Rotate);
        Check("gizmo_rotate");
        show(kxui::GizmoMode::Scale);
        Check("gizmo_scale");
    }
}
