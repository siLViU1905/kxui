#pragma once

#include <memory>
#include <span>

#include "kxui/Core.h"
#include "kxui/Geometry.h"
#include "kxui/LayoutContext.h"
#include "kxui/Painter.h"

namespace kxui
{
    class Context;

    class Widget
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Widget)
        virtual ~Widget();

        Vec2 Measure(const LayoutContext& layout);
        void Arrange(const Rect& bounds);

        virtual void                                     Paint(Painter& painter) const = 0;
        virtual void                                     Activate();
        virtual bool                                     IsInteractive() const;
        // Blocks the mouse from reaching whatever the host draws underneath.
        virtual bool                                     IsOpaque() const;
        virtual std::span<const std::unique_ptr<Widget>> GetChildren() const;

        Widget* HitTest(Vec2 position);

        const Rect& GetBounds() const;
        Vec2        GetDesiredSize() const;
        Widget*     GetParent() const;

        // Share of the leftover main axis space taken inside a Row or Column. Zero keeps the desired size.
        float GetGrow() const;
        void  SetGrow(float grow);

    protected:
        Widget();

        virtual Vec2 MeasureContent(const LayoutContext& layout) = 0;
        virtual void ArrangeContent(const Rect& bounds);

        bool IsHovered() const;
        bool IsPressed() const;
        bool HasVisibleFocus() const;

        void InvalidateLayout() const;
        void InvalidatePaint() const;

        void Adopt(Widget& child);
        void Retire(std::unique_ptr<Widget> child);

    private:
        friend class Context;

        void SetContext(Context* context);

        Context* mContext;
        Widget*  mParent;
        Rect     mBounds;
        Vec2     mDesiredSize;
        float    mGrow;
    };
}
