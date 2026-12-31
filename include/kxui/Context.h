#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "kxui/Core.h"
#include "kxui/DrawData.h"
#include "kxui/FontAtlas.h"
#include "kxui/Input.h"
#include "kxui/Theme.h"
#include "kxui/Toast.h"
#include "kxui/widgets/Widget.h"

namespace kxui
{
    namespace details
    {
        class Inspector;
        class ToastStack;
    }

    struct ContextOptions
    {
        std::filesystem::path fontPath;
        Theme                 theme;
    };

    struct Clipboard
    {
        std::function<std::string()>            read;
        std::function<void(const std::string&)> write;
    };

    enum class PopupPlacement : uint8_t
    {
        // Under the anchor and at least as wide, or above it when there is more space.
        Below,
        // Beside the anchor, for submenus.
        Beside,
        // At PopupOptions::position.
        Position
    };

    struct PopupOptions
    {
        PopupPlacement placement{PopupPlacement::Below};
        Vec2           position;
        Widget*        initialFocus{};
        // Keeps receiving the mouse while the popup is open, such as the menu bar of an open menu.
        Widget*        companion{};
    };

    class Context
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Context)
        ~Context();

        static Result<std::unique_ptr<Context>> create(ContextOptions options);

        Result<FontId> LoadFont(const std::filesystem::path& path);
        // Supplies characters that other fonts lack, such as emoji or an icon font.
        Result<void>   AddFallbackFont(const std::filesystem::path& path);

        void    SetRoot(std::unique_ptr<Widget> root);
        Widget* GetRoot() const;

        // Shows a widget above everything else. Only popups receive input until they close, which happens on
        // Escape, on a click outside, or when the anchor leaves the tree. A popup opened from inside another one
        // stacks on top of it, otherwise it replaces the open ones.
        void OpenPopup(std::unique_ptr<Widget> popup, Widget& anchor, const PopupOptions& options = {});
        // Shows a modal popup in the center. Clicks outside do not close it.
        void OpenDialog(std::unique_ptr<Widget> dialog, Widget* initialFocus = nullptr);
        // Closes the topmost popup or dialog.
        void ClosePopup();
        // Closes every popup above the topmost dialog.
        void ClosePopups();
        // Closes the popups that were opened from the one containing widget.
        void CloseNestedPopups(const Widget& widget);
        bool HasPopup() const;
        bool HasPopupFrom(const Widget& anchor) const;

        // Shows a message in the lower right corner, above everything else and without taking the focus. Several of them stack.
        void ShowToast(const Toast& toast);
        void CloseToasts();

        // Calls onPress for keys such as "Ctrl+Shift+S" or "F5", as read by parse_shortcut. It replaces an earlier
        // function for the same keys, and an empty one removes it. The focused widget and the menu bars come first, and
        // nothing is called while a popup is open.
        Result<void> SetShortcut(std::string_view keys, std::function<void()> onPress);

        // Gives the keyboard focus to widget, or to the first widget inside of it that can have it, and scrolls it into view.
        // Changes nothing and returns false when there is none, such as in a hidden or disabled widget, outside of the open
        // popup, or before the widget is part of the tree.
        bool Focus(Widget& widget);
        // Afterwards no widget has the keyboard focus.
        void ClearFocus();

        const Theme& GetTheme() const;
        void         SetTheme(const Theme& theme);

        // Called by platform backends.
        void        PushEvent(const InputEvent& event);
        void        SetDisplay(Vec2 logicalSize, float scale);
        // Adds to the time that the next Update advances animations by.
        void        AdvanceTime(float seconds);
        CursorShape GetCursorShape() const;
        // Allows content to leave the main window. The position and the usable areas of the monitors are in logical
        // units on the desktop. Without monitors everything stays inside the main window.
        void        SetDesktop(Vec2 mainWindowPosition, std::vector<Rect> monitors);
        void        NotifyViewportMoved(ViewportId id, Vec2 position);
        void        NotifyViewportClosed(ViewportId id);
        void        SetClipboard(Clipboard clipboard);

        // Without a platform clipboard, text is only shared within this Context.
        std::string   ReadClipboard() const;
        void          WriteClipboard(const std::string& text);
        LayoutContext GetLayoutContext() const;

        // Splits UTF-8 text into TextEntered events, for platforms that deliver whole strings.
        void PushText(std::string_view text);

        // Handles queued input, then runs layout and paint if something changed.
        // Returns true when GetDrawData() differs from the previous frame.
        bool            Update();
        const DrawData& GetDrawData() const;
        // Everything shown outside of the main window, from back to front.
        std::span<const Viewport> GetViewports() const;

        // While true, call Update every frame instead of waiting for events.
        bool IsAnimating() const;
        // How long the host may wait for events before the next Update, in seconds. Empty means no limit.
        std::optional<float> GetWaitTimeout() const;

        // The payload that is being dragged at the moment, or null.
        const DragPayload* GetDragPayload() const;

        // The modifiers held when a mouse button last went down, or when Enter or Space activated a widget. They stay the
        // same until the next press, so they also apply to HandleDrag, HandleRelease and Activate.
        const Modifiers& GetPressModifiers() const;

        // Relative to the main window, or empty while the pointer is outside.
        std::optional<Vec2> GetMousePosition() const;

        // True while the pointer is over the UI, so the host should ignore mouse input.
        bool WantsMouse() const;
        // True while a widget holds keyboard focus.
        bool WantsKeyboard() const;
        // True while the focused widget accepts typed text, for platforms that have to turn text input on.
        bool WantsText() const;

        // For widgets that paint into their own viewports.
        bool       SupportsViewports() const;
        ViewportId OpenViewport(Widget& owner);
        void       CloseViewport(ViewportId id);
        Vec2       GetMainWindowPosition() const;
        // Usable area of the monitor closest to position, relative to the main window.
        Rect       GetMonitorArea(Vec2 position) const;

        // Calls Widget::HandleLayoutFinished once after the next layout.
        void NotifyAfterLayout(Widget& widget);

        // Drops hover, press and focus from the widget and its children.
        void ReleaseInteraction(const Widget& widget);

        // Logs every widget of the root and of the open popups with its bounds and state. See Log.h.
        void LogWidgets() const;

        // Shows a window with the tree of all widgets, and the bounds and states of the selected one. The user can also pick
        // a widget by clicking it. Like the logging, it only exists in a Debug build of kxui, and this does nothing in
        // the other builds.
        void SetInspectorVisible(bool visible);
        // Also false after the user closed the window.
        bool IsInspectorVisible() const;

    private:
        friend class Widget;
        friend class details::Inspector;

        struct Popup
        {
            std::unique_ptr<Widget> widget;
            Widget*                 anchor{};
            Widget*                 previousFocus{};
            PopupOptions            options;
            ViewportId              viewport{ViewportId::Main};
            // Set when the popup has a viewport of its own.
            bool                    detached{};
            bool                    modal{};
            bool                    fresh{true};
        };

        Context(std::unique_ptr<FontAtlas> font, const Theme& theme);

        void StartAnimating(Widget& widget);
        void Animate();
        void SetInteraction(Widget*& current, Widget* next);
        void Dispatch(const InputEvent& event);
        void HandleMousePressed(MouseButton button);
        void HandleMouseReleased(MouseButton button);
        void HandleMouseScrolled(Vec2 lines);
        void HandleKeyPressed(const KeyPressed& event);
        bool RunShortcut(const KeyPressed& event);
        // Offers the keys to widget and everything inside of it.
        static bool run_widget_shortcut(Widget& widget, const KeyPressed& event);
        void HandleFilesDropped(const FilesDropped& dropped);
        void StartPanning();
        void RefreshHover();
        void SetFocus(Widget* widget, bool visible);
        void MoveFocus(bool backwards);
        void RevealFocus(const Transition& transition);
        void Retire(std::unique_ptr<Widget> widget);
        void Forget(Widget& widget);
        void Layout();
        void PushPopup(Popup popup);
        void ClosePopupsFrom(size_t index);
        // Remembers where a payload could be dragged from after a press.
        void PrepareDrag();
        void UpdateDrag();
        void UpdateDropArea();
        void FinishDrag(bool drop);
        void LayoutDragLabel();
        void PaintDrag(Painter& painter) const;
        // Marks an area of the widget, given in the coordinates of the window.
        void PaintHighlight(Painter& painter, const Widget& widget, const Rect& area) const;
        void PaintInspector(Painter& painter) const;
        bool IsInInspector(const Widget* widget) const;
        // The innermost widget under the pointer, even if it ignores the mouse.
        const Widget* FindInspected() const;
        // The topmost viewport at a position. While a button is held, the window system only reports the first one.
        ViewportId FindViewportAt(Vec2 position) const;
        // Index of the popup containing widget, or nothing when it belongs to the root.
        std::optional<size_t> FindPopup(const Widget* widget) const;
        void LayoutPopup(Popup& popup);
        Rect PlacePopup(const Popup& popup, Vec2 desired, const Rect& area) const;
        // Shows the popup inside parent if it fits there and in its own viewport otherwise.
        void AssignViewport(Popup& popup, ViewportId parent, const Rect& rect);
        void PaintPopup(Painter& painter, const Popup& popup, const Widget& widget, ViewportKind kind) const;
        ViewportId FindViewport(const Widget* widget) const;
        Rect GetViewportRect(ViewportId id) const;
        // The area in which popups of a viewport are placed.
        Rect GetPopupArea(ViewportId id, Vec2 position) const;
        ViewportId CreateViewportId();
        Widget* FindHovered() const;
        void TrackClicks();
        void TrackTooltip();
        void TrackToasts();
        void ShowTooltip();
        void HideTooltip();
        void Paint();

        std::unique_ptr<FontAtlas>           mFont;
        Theme                                mTheme;
        DrawData                             mDrawData;
        std::vector<InputEvent>              mEvents;
        Clipboard                            mClipboard;
        std::string                          mLocalClipboard;
        std::vector<std::unique_ptr<Widget>> mRetired;
        std::unique_ptr<Widget>              mRoot;
        std::vector<Popup>                   mPopups;
        std::vector<std::pair<KeyPressed, std::function<void()>>> mShortcuts;
        // Above everything else, and not part of the widgets of the host. Null while it is hidden.
        std::unique_ptr<Widget>              mInspector;
        // Between the popups and the inspector. Null until there is a message.
        std::unique_ptr<details::ToastStack> mToasts;
        // Highlighted and described by the inspector.
        const Widget*                        mInspected;
        // The next click selects a widget for the inspector.
        bool                                 mPicking;
        Popup                                mTooltip;
        Popup                                mDragLabel;
        std::optional<DragPayload>           mDragPayload;
        // Set between the press and the start of the drag.
        Widget*                              mDragCandidate;
        Vec2                                 mDragStart;
        // Moves its content while the middle button is held.
        Widget*                              mPanned;
        Widget*                              mDropTarget;
        Rect                                 mDropArea;
        std::vector<Viewport>                mViewports;
        std::vector<std::pair<ViewportId, Widget*>> mViewportOwners;
        std::vector<Rect>                    mMonitors;
        Vec2                                 mMainWindowPosition;
        ViewportId                           mMouseViewport{ViewportId::Main};
        uint64_t                             mNextViewport{1};
        std::vector<Widget*>                 mAnimated;
        std::vector<Widget*>                 mAwaitingLayout;
        std::optional<Vec2>                  mMousePosition;
        Widget*                              mHovered;
        Widget*                              mPressed;
        Widget*                              mFocused;
        const Widget*                        mTooltipOwner;
        const Widget*                        mClickedWidget;
        Vec2                                 mClickPosition;
        Modifiers                            mPressModifiers;
        double                               mTime;
        double                               mTooltipTime;
        double                               mClickTime;
        int                                  mClickCount;
        float                                mDeltaTime;
        bool                                 mFocusVisible;
        // The focus moved to a widget whose position is only known after the next layout.
        bool                                 mRevealPending;
        // The last key moved the focus, so the character that it types belongs to neither widget.
        bool                                 mSkipText;
        bool                                 mWasAnimating;
        bool                                 mTooltipPending;
        bool                                 mLayoutDirty;
        bool                                 mPaintDirty;
    };
}
