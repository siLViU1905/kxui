#pragma once

#include <memory>

namespace kxui
{
    class Context;
    class Widget;
}

namespace kxui::details
{
    // The window behind Context::SetInspectorVisible. It relies on the descriptions of Log.h, so like them it may only be
    // called when logging is enabled.
    std::unique_ptr<Widget> make_inspector(Context& context);
    // Shows what changed in the widgets of the context. Takes the result of make_inspector.
    void refresh_inspector(Widget& inspector);
}
