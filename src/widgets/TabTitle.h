#pragma once

#include <functional>
#include <string>

#include "kxui/widgets/Control.h"
#include "kxui/widgets/Tabs.h"

namespace kxui::details
{
    struct TabTitleCallbacks
    {
        std::function<void()>     onSelect;
        // Adds a close button when set.
        std::function<void()>     onClose;
        // Dragging starts after a short distance. It ends with either onDrop or onDragCancel.
        std::function<void(Vec2)> onDrag;
        std::function<void(Vec2)> onDrop;
        std::function<void()>     onDragCancel;
    };

    // The clickable title of a tab, used by Tabs and DockArea.
    class TabTitle : public Control
    {
    public:
        // The index and the function that draws the title come from Tabs, which owns the function and can change it.
        TabTitle(std::string text, TabTitleCallbacks callbacks, size_t index = 0, const Tabs::PaintFunction* paint = nullptr);

        CursorShape GetCursorShape() const override;
        void        Activate() override;

        void SetSelected(bool selected);
        // Shortens the text beyond this width. Does not request a layout, so that it can be called while measuring.
        void SetWidthLimit(float limit);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void ArrangeContent(const Rect& bounds) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;
        void HandleRelease(Vec2 position) override;
        void HandleInteractionChanged() override;

    private:
        TabState GetState(const Theme& theme) const;
        void     PaintDefault(Painter& painter, const TabState& state) const;
        Rect     GetCloseBounds() const;
        // The space for the close button.
        float    GetCloseWidth(const TabStyle& style) const;

        std::string                mText;
        TabTitleCallbacks          mCallbacks;
        size_t                     mIndex;
        const Tabs::PaintFunction* mPaint;
        Vec2                       mPressPosition;
        float                      mWidthLimit;
        // Of the whole text.
        float                      mFullWidth;
        bool                       mSelected;
        bool                       mDragging;
    };
}
