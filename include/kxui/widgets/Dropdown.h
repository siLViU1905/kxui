#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "kxui/widgets/Control.h"

namespace kxui
{
    // Picks one of several options from a popup. The arrow keys change the selection without opening it.
    class Dropdown : public Control
    {
    public:
        using OnChange = std::function<void(size_t)>;

        explicit Dropdown(std::vector<std::string> options);

        void Activate() override;

        // Clears the selection.
        void                  SetOptions(std::vector<std::string> options);
        std::optional<size_t> GetSelected() const;
        // Ignores an index that does not exist. Does not call OnChange.
        void                  SetSelected(std::optional<size_t> index);
        // Shown while nothing is selected.
        void                  SetPlaceholder(std::string placeholder);
        // Without a width, the widest option fits.
        void                  SetWidth(std::optional<float> width);
        // Called when the user selects a different option.
        void                  SetOnChange(OnChange onChange);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        void Select(size_t index);

        std::vector<std::string> mOptions;
        std::optional<size_t>    mSelected;
        std::string              mPlaceholder;
        std::optional<float>     mWidth;
        OnChange                 mOnChange;
    };
}
