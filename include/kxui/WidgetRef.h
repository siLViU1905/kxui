#pragma once

#include <concepts>
#include <memory>

#include "kxui/widgets/Widget.h"

namespace kxui
{
    // Points to a widget without owning it, and becomes empty when the widget is removed from the tree or destroyed.
    // Prefer it to a plain pointer in callbacks that can run after the widget is gone.
    template<std::derived_from<Widget> T>
    class WidgetRef
    {
    public:
        WidgetRef() = default;
        explicit WidgetRef(T& widget) : mTracker(widget.GetTracker())
        {
        }

        // Null when the widget is gone.
        T* Get() const
        {
            return mTracker ? static_cast<T*>(*mTracker) : nullptr;
        }

        explicit operator bool() const
        {
            return Get() != nullptr;
        }

    private:
        std::shared_ptr<Widget*> mTracker;
    };
}
