#include "ViewportWindows.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "../Log.h"

namespace kxui::details
{
    ViewportWindows::ViewportWindows(Context& context, WindowSystem& system) : mContext(context), mSystem(system)
    {
    }

    ViewportWindows::~ViewportWindows()
    {
        for (const auto& entry : mEntries)
            mSystem.Close(entry.window);
    }

    void ViewportWindows::Update()
    {
        std::erase_if(mEntries, [this](const Entry& entry)
        {
            if (entry.stale)
            {
                KXUI_LOG(Info, "platform", "Closed the window of viewport {}", static_cast<uint64_t>(entry.id));
                mSystem.Close(entry.window);
            }
            return entry.stale;
        });

        const auto viewports{mContext.GetViewports()};
        for (auto& entry : mEntries)
            if (!std::ranges::contains(viewports, entry.id, &Viewport::id))
            {
                entry.stale = true;
                mSystem.Hide(entry.window);
            }

        for (const auto& viewport : viewports)
        {
            const auto rect{ToScreen(viewport.rect)};
            if (const auto found{std::ranges::find(mEntries, viewport.id, &Entry::id)}; found != mEntries.end())
                Place(*found, rect);
            else if (auto* window{mSystem.Open(viewport.kind, rect)})
            {
                KXUI_LOG(Info, "platform", "Opened a window for viewport {}", static_cast<uint64_t>(viewport.id));
                mEntries.push_back({viewport.id, window, rect, mSystem.GetTime()});
            }
        }

        for (auto& entry : mEntries)
            if (!entry.stale)
                AcceptUserChanges(entry);
    }

    void* ViewportWindows::FindWindow(ViewportId id) const
    {
        const auto found{std::ranges::find(mEntries, id, &Entry::id)};
        return found != mEntries.end() ? found->window : nullptr;
    }

    ViewportId ViewportWindows::FindViewport(const void* window) const
    {
        const auto found{std::ranges::find(mEntries, window, &Entry::window)};
        return found != mEntries.end() ? found->id : ViewportId::Main;
    }

    std::vector<void*> ViewportWindows::GetWindows() const
    {
        std::vector<void*> windows;
        for (const auto& entry : mEntries)
            windows.push_back(entry.window);
        return windows;
    }

    ScreenRect ViewportWindows::ToScreen(const Rect& rect) const
    {
        const float scale{mSystem.GetScreenScale()};
        const Vec2  position{(rect.Position() + mContext.GetMainWindowPosition()) * scale};
        return {
            static_cast<int>(std::lround(position.x)), static_cast<int>(std::lround(position.y)),
            std::max(1, static_cast<int>(std::lround(rect.width * scale))),
            std::max(1, static_cast<int>(std::lround(rect.height * scale)))
        };
    }

    void ViewportWindows::Place(Entry& entry, const ScreenRect& rect)
    {
        if (entry.rect == rect)
            return;

        if (rect.width != entry.rect.width || rect.height != entry.rect.height)
            mSystem.Resize(entry.window, rect.width, rect.height);
        if (rect.x != entry.rect.x || rect.y != entry.rect.y)
            mSystem.Move(entry.window, rect.x, rect.y);
        entry.rect = rect;
        entry.changeTime = mSystem.GetTime();
    }

    void ViewportWindows::AcceptUserChanges(Entry& entry)
    {
        // Window managers apply positions with a delay, which must not be mistaken for a move by the user.
        constexpr double kSettleTime{0.25};
        constexpr int    kTolerance{1};

        if (mSystem.TakeCloseRequest(entry.window))
        {
            mContext.NotifyViewportClosed(entry.id);
            return;
        }

        const auto actual{mSystem.GetPosition(entry.window)};
        const bool moved{std::abs(actual.x - entry.rect.x) > kTolerance || std::abs(actual.y - entry.rect.y) > kTolerance};
        if (!moved || mSystem.IsMousePressed() || mSystem.GetTime() - entry.changeTime < kSettleTime)
            return;

        entry.rect.x = actual.x;
        entry.rect.y = actual.y;
        const Vec2 desktop{Vec2{static_cast<float>(actual.x), static_cast<float>(actual.y)} * (1.f / mSystem.GetScreenScale())};
        mContext.NotifyViewportMoved(entry.id, desktop - mContext.GetMainWindowPosition());
    }
}
