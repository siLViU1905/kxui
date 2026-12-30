#pragma once

#include <utility>

#include "kxui/Builders.h"
#include "kxui/gizmo/Gizmo.h"

namespace kxui
{
    // T is Gizmo or a class derived from it.
    template<std::derived_from<Gizmo> T>
    class BasicGizmoBuilder : public WidgetBuilder<T>
    {
    public:
        using WidgetBuilder<T>::WidgetBuilder;

        template<typename Self>
        Self&& Camera(this Self&& self, const GizmoCamera& camera)
        {
            self.mWidget->SetCamera(camera);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Target(this Self&& self, const std::optional<Transform>& transform)
        {
            self.mWidget->SetTransform(transform);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Mode(this Self&& self, GizmoMode mode)
        {
            self.mWidget->SetMode(mode);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Space(this Self&& self, GizmoSpace space)
        {
            self.mWidget->SetSpace(space);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Snap(this Self&& self, const GizmoSnap& snap)
        {
            self.mWidget->SetSnap(snap);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Texture(this Self&& self, TextureId texture)
        {
            self.mWidget->SetTexture(texture);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Size(this Self&& self, Vec2 size)
        {
            self.mWidget->SetSize(size);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& HandleSize(this Self&& self, float size)
        {
            self.mWidget->SetHandleSize(size);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& Colors(this Self&& self, const GizmoColors& colors)
        {
            self.mWidget->SetColors(colors);
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnChange(this Self&& self, Gizmo::OnChange onChange)
        {
            self.mWidget->SetOnChange(std::move(onChange));
            return std::forward<Self>(self);
        }

        template<typename Self>
        Self&& OnFinish(this Self&& self, Gizmo::OnFinish onFinish)
        {
            self.mWidget->SetOnFinish(std::move(onFinish));
            return std::forward<Self>(self);
        }
    };

    using GizmoBuilder = BasicGizmoBuilder<Gizmo>;

    inline GizmoBuilder gizmo()
    {
        return GizmoBuilder{std::in_place};
    }
}
