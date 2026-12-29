#pragma once

#include <functional>
#include <limits>

#include "kxui/widgets/TextInput.h"

namespace kxui
{
    // Changes by dragging sideways. A click or Enter turns it into a text field, where Enter confirms and Escape
    // restores the old value.
    class NumberInput : public TextInput
    {
    public:
        using OnChange = std::function<void(float)>;

        explicit NumberInput(float value);

        CursorShape GetCursorShape() const override;
        void        Activate() override;

        float GetValue() const;
        // Clamps to the range. Does not call OnChange.
        void  SetValue(float value);
        void  SetRange(float min, float max);
        // Change per dragged unit or arrow key.
        void  SetStep(float step);
        void  SetDecimals(int decimals);
        // Called when the user changes the value.
        void  SetOnChange(OnChange onChange);

    protected:
        void PaintContent(Painter& painter) const override;
        void HandlePress(Vec2 position, int clickCount) override;
        void HandleDrag(Vec2 position) override;
        bool HandleKey(const KeyPressed& event) override;
        void HandleText(char32_t codepoint) override;
        void HandleInteractionChanged() override;

    private:
        std::string Format() const;
        void        ChangeValue(float value);
        void        BeginEditing();
        void        FinishEditing(bool confirm);

        float    mValue;
        float    mMin{std::numeric_limits<float>::lowest()};
        float    mMax{std::numeric_limits<float>::max()};
        float    mStep{0.1f};
        int      mDecimals{2};
        float    mPressX{};
        float    mPressValue{};
        bool     mDragged{};
        bool     mEditing{};
        OnChange mOnChange;
    };
}
