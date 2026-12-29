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

    class Context
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Context)
        ~Context();

        static Result<std::unique_ptr<Context>> create(ContextOptions options);

        void    SetRoot(std::unique_ptr<Widget> root);
        Widget* GetRoot() const;

        // Shows a widget above everything else, next to anchor. Only the popup receives input until it closes,
        // which happens on Escape, on a click outside, or when the anchor leaves the tree. Opening another popup
        // replaces it. The focus starts on initialFocus and returns to the anchor.
        void OpenPopup(std::unique_ptr<Widget> popup, Widget& anchor, Widget* initialFocus = nullptr);
        void ClosePopup();
        bool HasPopup() const;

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

        // True while the pointer is over the UI, so the host should ignore mouse input.
        bool WantsMouse() const;
        // True while a widget holds keyboard focus.
        bool WantsKeyboard() const;

    private:
        friend class Widget;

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
        void LayoutPopup();
        void Paint();

        std::unique_ptr<FontAtlas>           mFont;
        Theme                                mTheme;
        DrawData                             mDrawData;
        std::vector<InputEvent>              mEvents;
        Clipboard                            mClipboard;
        std::string                          mLocalClipboard;
        std::vector<std::unique_ptr<Widget>> mRetired;
        std::unique_ptr<Widget>              mRoot;
        std::unique_ptr<Widget>              mPopup;
        std::vector<Widget*>                 mAnimated;
        std::optional<Vec2>                  mMousePosition;
        Widget*                              mHovered;
        Widget*                              mPressed;
        Widget*                              mFocused;
        Widget*                              mPopupAnchor;
        float                                mDeltaTime;
        bool                                 mFocusVisible;
        bool                                 mWasAnimating;
        bool                                 mPopupOpened;
        bool                                 mLayoutDirty;
        bool                                 mPaintDirty;
    };
}
