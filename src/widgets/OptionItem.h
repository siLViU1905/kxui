#pragma once

#include <functional>
#include <string>

#include "kxui/widgets/Dropdown.h"

namespace kxui::details
{
    // A row in the popup of a Dropdown.
    class OptionItem : public Control
    {
    public:
        using OnSelect = std::function<void()>;

        // The popup can outlive the Dropdown while it fades out, so the item keeps the function that draws it.
        OptionItem(size_t index, std::string text, bool selected, Dropdown::OptionPaintFunction paint, OnSelect onSelect);

        void Activate() override;

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        OptionState GetState(const Theme& theme) const;
        void        PaintDefault(Painter& painter, const OptionState& state) const;

        size_t                        mIndex;
        std::string                   mText;
        bool                          mSelected;
        Dropdown::OptionPaintFunction mPaint;
        OnSelect                      mOnSelect;
    };
}
