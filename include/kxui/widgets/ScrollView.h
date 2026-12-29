#pragma once

#include <vector>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    namespace details
    {
        class ScrollBar;
    }

    // Scrolls its content vertically. The content is as wide as the view and at least as tall.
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

        float GetScroll() const;
        float GetMaxScroll() const;
        // Clamped to the content.
        void  ScrollTo(float offset, const Transition& transition = kInstant);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;
        bool HandleScroll(Vec2 lines) override;
        void Reveal(const Rect& area, const Transition& transition) override;

    private:
        // The content, then the scroll bar above it.
        std::vector<std::unique_ptr<Widget>> mChildren;
        details::ScrollBar*                  mBar;
        Animated<float>                      mScroll;
        float                                mHeight;
        bool                                 mFitContent;
    };
}
