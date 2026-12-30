#pragma once

#include <functional>
#include <string>

#include "kxui/widgets/Control.h"

namespace kxui
{
    class Checkbox : public Control
    {
    public:
        using OnChange = std::function<void(bool)>;
        using PaintFunction = std::function<void(Painter&, const CheckboxState&)>;

        explicit Checkbox(std::string text);

        void Activate() override;

        bool IsChecked() const;
        // Does not call OnChange.
        void SetChecked(bool checked);
        void SetText(std::string text);
        // Called when the user toggles the box.
        void SetOnChange(OnChange onChange);
        // Draws the checkbox instead of its usual look. An empty function brings that back.
        void SetPaintFunction(PaintFunction paint);

    protected:
        Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override;
        void PaintContent(Painter& painter) const override;
        bool AnimateContent(float deltaTime) override;

    private:
        CheckboxState GetState(const Theme& theme) const;
        void          PaintDefault(Painter& painter, const CheckboxState& state) const;

        std::string     mText;
        Vec2            mTextSize;
        bool            mChecked;
        Animated<float> mCheck;
        OnChange        mOnChange;
        PaintFunction   mPaint;
    };
}
