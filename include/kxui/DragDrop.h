#pragma once

#include <any>
#include <functional>
#include <string>

namespace kxui
{
    struct DragPayload
    {
        // Chosen by the application. Only targets for the same type accept the payload.
        std::string type;
        std::any    data;
        // Shown next to the pointer.
        std::string label;

        // Null when the data has a different type.
        template<typename T>
        const T* Get() const
        {
            return std::any_cast<T>(&data);
        }
    };

    struct DropTarget
    {
        std::string                             type;
        std::function<void(const DragPayload&)> onDrop;
        // Optional, for refusing single payloads of the right type.
        std::function<bool(const DragPayload&)> accepts;
    };
}
