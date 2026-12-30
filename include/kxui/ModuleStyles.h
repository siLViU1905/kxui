#pragma once

#include <any>
#include <forward_list>

namespace kxui
{
    // The styles of widgets that are not part of kxui::core, found by their type. The core does not know these types, so an
    // application can store styles for its own widgets here as well.
    class ModuleStyles
    {
    public:
        // The style to change. Starts with its default values. The reference stays valid when other styles are added.
        template<typename T>
        T& Get()
        {
            for (auto& style : mStyles)
                if (auto* found{std::any_cast<T>(&style)})
                    return *found;
            return *std::any_cast<T>(&mStyles.emplace_front(T{}));
        }

        // The default values when nothing was changed.
        template<typename T>
        const T& Get() const
        {
            for (const auto& style : mStyles)
                if (const auto* found{std::any_cast<T>(&style)})
                    return *found;
            static const T kDefault{};
            return kDefault;
        }

    private:
        std::forward_list<std::any> mStyles;
    };
}
