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
        using PaintFunction = std::function<void(Painter&, const DropdownState&)>;
        using OptionPaintFunction = std::function<void(Painter&, const OptionState&)>;

        explicit Dropdown(std::vector<std::string> options);

        void Activate() override;

        // Clears the selection.
        void                  SetOptions(std::vector<std::string> options);
        std::optional<size_t> GetSelected() const;
        // Ignores an index that does not exist. Does not call OnChange.
        void                  SetSelected(std::optional<size_t> index);
        // Shown while nothing is selected.
        void                  SetPlaceholder(std::string placeholder);
        // Adds a text field to the popup that filters the options, with a placeholder of its own. Every word has to be in the
        // option, whether in upper or lower case. Nothing removes the field.
        void                  SetSearch(std::optional<std::string> placeholder);
        // Without a width, the widest option fits.
        void                  SetWidth(std::optional<float> width);
        // Called when the user selects a different option.
        void                  SetOnChange(OnChange onChange);
        // Draws the closed field instead of its usual look. An empty function brings that back.
        void                  SetPaintFunction(PaintFunction paint);
        // The same for every option in the popup. A popup that is already open keeps its look.
        void                  SetOptionPaintFunction(OptionPaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        bool HandleKey(const KeyPressed& event) override;

    private:
        void          Select(size_t index);
        DropdownState GetState(const Theme& theme) const;
        void          PaintDefault(Painter& painter, const DropdownState& state) const;

        std::vector<std::string> mOptions;
        std::optional<size_t>    mSelected;
        std::string                mPlaceholder;
        std::optional<std::string> mSearch;
        std::optional<float>     mWidth;
        OnChange                 mOnChange;
        PaintFunction            mPaint;
        OptionPaintFunction      mPaintOption;
    };
}
