#pragma once

#include <functional>

#include "kxui/widgets/Control.h"

namespace kxui::details
{
    class ScrollBar : public Control
    {
    public:
        static constexpr float kWidth{12.f};

        using OnScroll = std::function<void(float)>;

        explicit ScrollBar(OnScroll onScroll);

        CursorShape GetCursorShape() const override;
        bool        IsFocusable() const override;

        void SetMetrics(float viewport, float content, float offset);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;

    private:
        Rect  GetThumbBounds() const;
        float GetMaxOffset() const;

        OnScroll mOnScroll;
        float    mViewport;
        float    mContent;
        float    mOffset;
        // Distance from the top of the thumb to the pointer.
        float    mGrab;
    };
}
