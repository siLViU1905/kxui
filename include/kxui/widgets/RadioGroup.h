#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "kxui/PaintState.h"
#include "kxui/widgets/LinearLayout.h"

namespace kxui
{
    // A column of options where one can be selected.
    class RadioGroup : public Column
    {
    public:
        using OnChange = std::function<void(size_t)>;
        using PaintFunction = std::function<void(Painter&, const RadioState&)>;

        explicit RadioGroup(const std::vector<std::string>& options);

        std::optional<size_t> GetSelected() const;
        // Does not call OnChange.
        void                  SetSelected(std::optional<size_t> index);
        // Called when the user selects a different option.
        void                  SetOnChange(OnChange onChange);
        // Draws every option instead of its usual look. An empty function brings that back.
        void                  SetPaintFunction(PaintFunction paint);

    private:
        void Select(size_t index);

        std::optional<size_t> mSelected;
        OnChange              mOnChange;
        PaintFunction         mPaint;
    };
}
