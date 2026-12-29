#pragma once

#include <vector>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    namespace details
    {
        class ScrollBar;
    }

    // Scrolls its content vertically. The content is as wide as the view and at least as tall, unless horizontal
    // scrolling is enabled. Scrolls by itself while a payload is dragged close to an edge.
    class ScrollView : public Widget
    {
    public:
        explicit ScrollView(std::unique_ptr<Widget> content);

        bool                                     IsOpaque() const override;
        std::span<const std::unique_ptr<Widget>> GetChildren() const override;

        // Replaces the content and returns to the top.
        void SetContent(std::unique_ptr<Widget> content);
        // Height the view asks its parent for. Use Grow to fill the available space instead.
        void SetHeight(float height);
        // Asks for the height of the content, up to a limit.
        void SetMaxHeight(float height);

        // Lets the content be wider than the view. Text in it does not wrap by itself anymore, because there is no width
        // to wrap at.
        void SetHorizontalScrolling(bool enabled);

        float GetScroll() const;
        float GetMaxScroll() const;
        // Clamped to the content.
        void  ScrollTo(float offset, const Transition& transition = kInstant);

        float GetHorizontalScroll() const;
        float GetMaxHorizontalScroll() const;
        void  ScrollHorizontallyTo(float offset, const Transition& transition = kInstant);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;
        bool HandleScroll(Vec2 lines) override;
        void Reveal(const Rect& area, const Transition& transition) override;
        bool HandleDragOver(Vec2 position) override;

    private:
        // The size of the view without the scroll bars.
        Vec2 GetViewSize() const;
        void Scroll(Animated<float>& scroll, float target, const Transition& transition);

        // The content, then the scroll bars above it.
        std::vector<std::unique_ptr<Widget>> mChildren;
        details::ScrollBar*                  mBar;
        details::ScrollBar*                  mHorizontalBar;
        Animated<float>                      mScroll;
        Animated<float>                      mHorizontalScroll;
        // Units per second, while a payload is dragged close to an edge.
        Vec2                                 mEdgeSpeed;
        float                                mHeight;
        bool                                 mFitContent;
        bool                                 mHorizontal;
    };
}
