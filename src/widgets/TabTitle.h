#pragma once

#include <functional>
#include <string>

#include "kxui/widgets/Control.h"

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
        TabTitle(std::string text, TabTitleCallbacks callbacks);

        CursorShape GetCursorShape() const override;
        void        Activate() override;

        void SetSelected(bool selected);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandlesDragging() const override;
        void HandleRelease(Vec2 position) override;
        void HandleInteractionChanged() override;

    private:
        Rect GetCloseBounds() const;

        std::string       mText;
        TabTitleCallbacks mCallbacks;
        Vec2              mPressPosition;
        bool              mSelected;
        bool              mDragging;
    };
}
