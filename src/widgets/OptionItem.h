#pragma once

#include <functional>
#include <string>

#include "kxui/widgets/Dropdown.h"

namespace kxui::details
{
    // A row in the popup of a Dropdown, or of a command palette.
    class OptionItem : public Control
    {
    public:
        using OnSelect = std::function<void()>;

        // The popup can outlive the Dropdown while it fades out, so the item keeps the function that draws it.
        OptionItem(size_t index, std::string text, bool selected, Dropdown::OptionPaintFunction paint, OnSelect onSelect);

        void Activate() override;
        bool IsFocusable() const override;

        const std::string& GetText() const;
        // Shown at the right edge, such as a shortcut.
        void               SetDetail(std::string detail);
        void               SetFocusable(bool focusable);
        // Highlights the option as if it had the focus.
        void               SetMarked(bool marked);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;

    private:
        OptionState GetState(const Theme& theme) const;
        void        PaintDefault(Painter& painter, const OptionState& state) const;

        size_t                        mIndex;
        std::string                   mText;
        std::string                   mDetail;
        float                         mDetailWidth;
        bool                          mSelected;
        bool                          mFocusable;
        bool                          mMarked;
        Dropdown::OptionPaintFunction mPaint;
        OnSelect                      mOnSelect;
    };
}
