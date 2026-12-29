#pragma once

#include "kxui/widgets/ColorPicker.h"
#include "kxui/widgets/LinearLayout.h"
#include "kxui/widgets/TextInput.h"

namespace kxui
{
    // A ColorPicker with a field for typing the color as hexadecimal digits.
    class ColorEdit : public Column
    {
    public:
        using OnChange = ColorPicker::OnChange;

        explicit ColorEdit(Color color);

        Color GetColor() const;
        // Does not call OnChange.
        void  SetColor(Color color);
        void  SetAlphaEnabled(bool enabled);
        // Called when the user picks or types a color.
        void  SetOnChange(OnChange onChange);

    private:
        void ShowCode();

        ColorPicker* mPicker;
        TextInput*   mCode;
        bool         mAlphaEnabled;
        OnChange     mOnChange;
    };
}
