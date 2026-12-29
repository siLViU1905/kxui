#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "kxui/widgets/LinearLayout.h"

namespace kxui
{
    // A column of options where one can be selected.
    class RadioGroup : public Column
    {
    public:
        using OnChange = std::function<void(size_t)>;

        explicit RadioGroup(const std::vector<std::string>& options);

        std::optional<size_t> GetSelected() const;
        // Does not call OnChange.
        void                  SetSelected(std::optional<size_t> index);
        // Called when the user selects a different option.
        void                  SetOnChange(OnChange onChange);

    private:
        void Select(size_t index);

        std::optional<size_t> mSelected;
        OnChange              mOnChange;
    };
}
