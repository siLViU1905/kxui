#pragma once

#include <filesystem>
#include <memory>
#include <optional>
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

    class Context
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(Context)
        ~Context();

        static Result<std::unique_ptr<Context>> create(ContextOptions options);

        void    SetRoot(std::unique_ptr<Widget> root);
        Widget* GetRoot() const;

        const Theme& GetTheme() const;
        void         SetTheme(const Theme& theme);

        // Called by platform backends.
        void        PushEvent(const InputEvent& event);
        void        SetDisplay(Vec2 logicalSize, float scale);
        CursorShape GetCursorShape() const;

        // Handles queued input, then runs layout and paint if something changed.
        // Returns true when GetDrawData() differs from the previous frame.
        bool            Update();
        const DrawData& GetDrawData() const;

        // True while the pointer is over the UI, so the host should ignore mouse input.
        bool WantsMouse() const;
        // True while a widget holds keyboard focus.
        bool WantsKeyboard() const;

    private:
        friend class Widget;

        Context(std::unique_ptr<FontAtlas> font, const Theme& theme);

        void Dispatch(const InputEvent& event);
        void HandleMousePressed(MouseButton button);
        void HandleMouseReleased(MouseButton button);
        void HandleKeyPressed(const KeyPressed& event);
        void RefreshHover();
        void SetFocus(Widget* widget, bool visible);
        void MoveFocus(bool backwards);
        void Retire(std::unique_ptr<Widget> widget);
        void Forget(const Widget& widget);
        void Layout();
        void Paint();

        std::unique_ptr<FontAtlas>           mFont;
        Theme                                mTheme;
        DrawData                             mDrawData;
        std::vector<InputEvent>              mEvents;
        std::vector<std::unique_ptr<Widget>> mRetired;
        std::unique_ptr<Widget>              mRoot;
        std::optional<Vec2>                  mMousePosition;
        Widget*                              mHovered;
        Widget*                              mPressed;
        Widget*                              mFocused;
        bool                                 mFocusVisible;
        bool                                 mLayoutDirty;
        bool                                 mPaintDirty;
    };
}
