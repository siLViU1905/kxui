#pragma once

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "kxui/Animation.h"
#include "kxui/Core.h"
#include "kxui/DragDrop.h"
#include "kxui/Geometry.h"
#include "kxui/Input.h"
#include "kxui/LayoutContext.h"
#include "kxui/Painter.h"

namespace kxui
{
    class Context;
    class Widget;
    template<std::derived_from<Widget> T>
    class WidgetRef;

    class Widget
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Widget)
        virtual ~Widget();

        // Returns the size the widget wants when at most maxWidth is available. Only content that can wrap adapts.
        Vec2 Measure(const LayoutContext& layout, float maxWidth);
        void Arrange(const Rect& bounds);
        void Paint(Painter& painter) const;

        virtual void                                     Activate();
        virtual bool                                     IsInteractive() const;
        // Interactive widgets can opt out of keyboard focus.
        virtual bool                                     IsFocusable() const;
        // The widget that Context::Focus chooses, which is this one or the first inside of it that can have the focus. Null
        // when there is none.
        virtual Widget*                                  FindFocusTarget();
        // True for widgets that use typed text while they have the focus.
        virtual bool                                     AcceptsText() const;
        // Blocks the mouse from reaching whatever the host draws underneath.
        virtual bool                                     IsOpaque() const;
        virtual std::span<const std::unique_ptr<Widget>> GetChildren() const;

        virtual CursorShape GetCursorShape() const;

        virtual Widget* HitTest(Vec2 position);
        // Like HitTest, for a viewport that this widget opened with Context::OpenViewport.
        virtual Widget* HitTestViewport(ViewportId id, Vec2 position);
        // Which viewport shows a direct child, if it is not the one of this widget.
        virtual std::optional<ViewportId> GetChildViewport(const Widget& child) const;

        // Where the coordinates of the children are, for widgets that move or zoom their content while painting. Such a
        // widget has to paint its children in a layer with the same offset and scale.
        virtual ContentTransform GetContentTransform() const;

        const Rect& GetBounds() const;
        // Converts between the coordinates of the bounds and the ones of the window, which only differ inside of a widget
        // with a content transform.
        Rect        ToWindow(const Rect& area) const;
        Vec2        FromWindow(Vec2 position) const;
        Vec2        GetDesiredSize() const;
        Widget*     GetParent() const;
        // Null while the widget is not in a tree.
        Context*    GetContext() const;
        // False until the first layout after the widget was created.
        bool        IsArranged() const;

        // A hidden widget takes no space and receives no input.
        bool IsVisible() const;
        void SetVisible(bool visible);
        // False while hidden or being removed.
        bool IsReachable() const;

        // Asks every scrolling ancestor to bring area into view.
        void RevealInAncestors(const Rect& area, const Transition& transition = {});

        // A disabled widget and everything inside of it is faded and ignores input, apart from tooltips. False when an
        // ancestor is disabled as well.
        bool IsEnabled() const;
        void SetEnabled(bool enabled);

        // Changes the theme for this widget and everything inside of it. The function edits a copy of the surrounding
        // theme, so whatever it leaves alone keeps following Context::SetTheme.
        void  SetStyle(std::function<void(Theme&)> style);
        // The theme of the context with the styles of all ancestors and of this widget.
        Theme GetTheme() const;

        // Shown when the pointer rests on the widget.
        const std::string& GetTooltip() const;
        void               SetTooltip(std::string tooltip);
        // Called with the pointer position in the window on a right click, unless a child handles it.
        void               SetOnContextMenu(std::function<void(Vec2)> onContextMenu);

        // Makes the widget draggable. The function is called when a drag starts and can refuse it with an empty result.
        void SetDragSource(std::function<std::optional<DragPayload>()> dragSource);
        // Can be called several times to accept different types.
        void AddDropTarget(DropTarget target);

        // Share of the leftover main axis space taken inside a Row or Column, or given up when there is too little.
        // Zero keeps the desired size.
        float GetGrow() const;
        void  SetGrow(float grow);

        // Opacity and offset only change how the widget and its children are drawn. Layout and hit testing
        // keep using the bounds.
        float GetOpacity() const;
        void  SetOpacity(float opacity, const Transition& transition = kInstant);
        Vec2  GetOffset() const;
        void  SetOffset(Vec2 offset, const Transition& transition = kInstant);
        void  FadeIn(const Transition& transition = {});
        // Starts displaced by offset and moves to the arranged position.
        void  SlideIn(Vec2 offset, const Transition& transition = {});

    protected:
        Widget();

        virtual Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) = 0;
        virtual void ArrangeContent(const Rect& bounds);
        // Requested with Context::NotifyAfterLayout. Unlike during layout, scrolling ancestors is safe here.
        virtual void HandleLayoutFinished();
        virtual void PaintContent(Painter& painter) const = 0;
        // Advances animations owned by the subclass and returns true while any is running.
        virtual bool AnimateContent(float deltaTime);
        // Called when hover, press or focus changed for this widget.
        virtual void HandleInteractionChanged();

        // The left button went down on this widget, then the pointer moved while it stayed down. Dragging
        // continues outside of the bounds. The count is 2 for a double click, 3 for a triple click and so on.
        virtual void HandlePress(Vec2 position, int clickCount);
        virtual void HandleDrag(Vec2 position);
        // Follows every press, unless the window lost the focus meanwhile. Activate comes after it when the
        // pointer is still on the widget.
        virtual void HandleRelease(Vec2 position);
        // Dragging with the middle button moves the content of the closest widget that returns true here, wherever on it
        // or its children the drag starts.
        virtual bool HandlesPanning() const;
        virtual void HandlePan(Vec2 delta);
        // True for widgets where dragging already has a meaning, like a slider. No payload is dragged from them.
        virtual bool HandlesDragging() const;

        // Called on the pressed widget, then on its ancestors, until one returns a payload.
        virtual std::optional<DragPayload> StartDrag(Vec2 position);
        // Called on the widget under the pointer, then on its ancestors, until one returns the area to highlight.
        virtual std::optional<Rect>        GetDropArea(const DragPayload& payload, Vec2 position) const;
        // Called like GetDropArea on every move of a dragged payload, and on every frame while something animates. Return
        // true to keep it from the ancestors.
        virtual bool                       HandleDragOver(Vec2 position);
        // Only called where GetDropArea returned an area.
        virtual void                       HandleDrop(const DragPayload& payload, Vec2 position);
        // A mouse button is about to press target, which is a child of this widget or of one of its children.
        virtual void HandleDescendantPress(const Widget& target);
        // The user moved or closed the operating system window of a viewport opened by this widget.
        virtual void HandleViewportMoved(ViewportId id, Vec2 position);
        virtual void HandleViewportClosed(ViewportId id);
        // The pointer moved inside the widget.
        virtual void HandleHover(Vec2 position);
        // Called on the focused widget. Return true to skip the default, which is moving focus with Tab and
        // activating with Enter and Space.
        virtual bool HandleKey(const KeyPressed& event);
        virtual void HandleText(char32_t codepoint);
        // Called on every reachable widget, without needing the focus, until one returns true. The focused widget has
        // already refused the key in HandleKey.
        virtual bool HandleShortcut(const KeyPressed& event);
        // Called on the widget under the pointer, then on its ancestors until one returns true.
        virtual bool HandleScroll(Vec2 lines);
        // Scrolls so that area becomes visible.
        virtual void Reveal(const Rect& area, const Transition& transition);

        bool IsHovered() const;
        bool IsPressed() const;
        bool IsFocused() const;
        // Focused through the keyboard.
        bool HasVisibleFocus() const;

        // For measuring outside of MeasureContent. Only valid while the widget is in a tree.
        LayoutContext GetLayoutContext() const;

        void InvalidateLayout() const;
        void InvalidatePaint() const;
        // Keeps the widget animating until AnimateContent returns false.
        void StartAnimating();

        void Adopt(Widget& child);
        // Like Adopt, for children that are created during layout and laid out immediately.
        void Attach(Widget& child);
        void Retire(std::unique_ptr<Widget> child);

    private:
        friend class Context;
        friend class Container;
        template<std::derived_from<Widget> T>
        friend class WidgetRef;

        // Shared with every WidgetRef. Points to this widget until it is gone.
        const std::shared_ptr<Widget*>& GetTracker();
        void                            ReleaseTracker();

        void SetContext(Context* context);
        bool Animate(float deltaTime);
        const DropTarget* FindDropTarget(const DragPayload& payload) const;

        Context*        mContext;
        Widget*         mParent;
        Rect            mBounds;
        Vec2            mDesiredSize;
        float           mGrow;
        Animated<float> mOpacity;
        Animated<Vec2>  mOffset;
        bool            mArranged;
        bool            mVisible;
        bool            mEnabled;
        bool            mLeaving;

        std::shared_ptr<Widget*>  mTracker;
        std::string               mTooltip;
        std::function<void(Vec2)> mOnContextMenu;

        std::function<void(Theme&)> mStyle;

        std::function<std::optional<DragPayload>()> mDragSource;
        std::vector<DropTarget>                     mDropTargets;
    };
}
