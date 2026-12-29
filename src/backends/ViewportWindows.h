#pragma once

#include <vector>

#include "kxui/Context.h"

namespace kxui::details
{
    // In the coordinates of the window system, which can differ from both logical units and pixels.
    struct ScreenRect
    {
        int x{};
        int y{};
        int width{};
        int height{};

        bool operator==(const ScreenRect&) const = default;
    };

    // What a platform backend has to provide for windows of its own. Handles are native window pointers.
    class WindowSystem
    {
    public:
        virtual ~WindowSystem() = default;

        // Returns null when the window cannot be opened.
        virtual void*      Open(ViewportKind kind, const ScreenRect& rect) = 0;
        virtual void       Close(void* window) = 0;
        virtual void       Hide(void* window) = 0;
        virtual void       Move(void* window, int x, int y) = 0;
        virtual void       Resize(void* window, int width, int height) = 0;
        // Only the position is used.
        virtual ScreenRect GetPosition(void* window) const = 0;
        // True once after the user asked to close the window.
        virtual bool       TakeCloseRequest(void* window) = 0;
        virtual bool       IsMousePressed() const = 0;
        // In seconds.
        virtual double     GetTime() const = 0;
        // Screen coordinates per logical unit.
        virtual float      GetScreenScale() const = 0;
    };

    // Keeps one window open for every viewport of a Context.
    class ViewportWindows
    {
    public:
        ViewportWindows(Context& context, WindowSystem& system);
        ~ViewportWindows();

        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(ViewportWindows)

        // Windows that lost their viewport are hidden first and closed by the next call, because the renderer may
        // still hold on to them.
        void Update();

        // Null when the viewport has no window.
        void*              FindWindow(ViewportId id) const;
        // The main viewport when the window does not belong to another one.
        ViewportId         FindViewport(const void* window) const;
        std::vector<void*> GetWindows() const;

    private:
        struct Entry
        {
            ViewportId id{};
            void*      window{};
            ScreenRect rect;
            double     changeTime{};
            bool       stale{};
        };

        ScreenRect ToScreen(const Rect& rect) const;
        void       Place(Entry& entry, const ScreenRect& rect);
        void       AcceptUserChanges(Entry& entry);

        Context&           mContext;
        WindowSystem&      mSystem;
        std::vector<Entry> mEntries;
    };
}
