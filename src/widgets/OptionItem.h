#pragma once

#include <functional>
#include <string>

#include "kxui/widgets/Control.h"

namespace kxui::details
{
    // A row in the popup of a Dropdown.
    class OptionItem : public Control
    {
    public:
        using OnSelect = std::function<void()>;

        OptionItem(std::string text, bool selected, OnSelect onSelect);

        void Activate() override;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        std::string mText;
        bool        mSelected;
        OnSelect    mOnSelect;
    };
}
