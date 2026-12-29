#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "kxui/Core.h"
#include "kxui/DrawData.h"
#include "kxui/FontAtlas.h"
#include "kxui/Input.h"
#include "kxui/Theme.h"
#include "kxui/widgets/Widget.h"

namespace kxui
{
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

        const Theme& GetTheme() const;
        void         SetTheme(const Theme& theme);

        // Called by platform backends.
        void        PushEvent(const InputEvent& event);
        void        SetDisplay(Vec2 logicalSize, float scale);
        // Adds to the time that the next Update advances animations by.
        void        AdvanceTime(float seconds);
        CursorShape GetCursorShape() const;
        void        SetClipboard(Clipboard clipboard);

        // Without a platform clipboard, text is only shared within this Context.
        std::string   ReadClipboard() const;
        void          WriteClipboard(const std::string& text);
        LayoutContext GetLayoutContext() const;

        // Handles queued input, then runs layout and paint if something changed.
        // Returns true when GetDrawData() differs from the previous frame.
        bool            Update();
        const DrawData& GetDrawData() const;

        // While true, call Update every frame instead of waiting for events.
        bool IsAnimating() const;
        // How long the host may wait for events before the next Update, in seconds. Empty means no limit.
        std::optional<float> GetWaitTimeout() const;

        // True while the pointer is over the UI, so the host should ignore mouse input.
        bool WantsMouse() const;
        // True while a widget holds keyboard focus.
        bool WantsKeyboard() const;

        // Drops hover, press and focus from the widget and its children.
        void ReleaseInteraction(const Widget& widget);

    private:
        friend class Widget;

        struct Popup
        {
            std::unique_ptr<Widget> widget;
            Widget*                 anchor{};
            Widget*                 previousFocus{};
            PopupOptions            options;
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
        void RefreshHover();
        void SetFocus(Widget* widget, bool visible);
        void MoveFocus(bool backwards);
        void RevealFocus(const Transition& transition);
        void Retire(std::unique_ptr<Widget> widget);
        void Forget(const Widget& widget);
        void Layout();
        void PushPopup(Popup popup);
        void ClosePopupsFrom(size_t index);
        // Index of the popup containing widget, or nothing when it belongs to the root.
        std::optional<size_t> FindPopup(const Widget* widget) const;
        void LayoutPopup(Popup& popup);
        Rect PlacePopup(const Popup& popup, Vec2 desired) const;
        Widget* FindHovered() const;
        void TrackClicks();
        void TrackTooltip();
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
        std::unique_ptr<Widget>              mTooltip;
        std::vector<Widget*>                 mAnimated;
        std::optional<Vec2>                  mMousePosition;
        Widget*                              mHovered;
        Widget*                              mPressed;
        Widget*                              mFocused;
        const Widget*                        mTooltipOwner;
        const Widget*                        mClickedWidget;
        Vec2                                 mTooltipPosition;
        Vec2                                 mClickPosition;
        double                               mTime;
        double                               mTooltipTime;
        double                               mClickTime;
        int                                  mClickCount;
        float                                mDeltaTime;
        bool                                 mFocusVisible;
        bool                                 mWasAnimating;
        bool                                 mTooltipPending;
        bool                                 mLayoutDirty;
        bool                                 mPaintDirty;
    };
}
