#include "kxui/widgets/ColorEdit.h"

#include "kxui/Hsv.h"

namespace kxui
{
    ColorEdit::ColorEdit(Color color) : mAlphaEnabled(false)
    {
        auto picker{std::make_unique<ColorPicker>(color)};
        auto code{std::make_unique<TextInput>("")};
        mPicker = picker.get();
        mCode = code.get();

        SetSpacing(8.f);
        SetAlign(Align::Stretch);
        AddChild(std::move(picker));
        AddChild(std::move(code));
        ShowCode();

        mPicker->SetOnChange([this](Color picked)
        {
            ShowCode();
            if (const auto onChange{mOnChange})
                onChange(picked);
        });
        mCode->SetOnChange([this](const std::string& text)
        {
            const auto typed{parse_hex(text)};
            if (!typed)
                return;
            mPicker->SetColor(*typed);
            if (const auto onChange{mOnChange})
                onChange(*typed);
        });
        mCode->SetOnSubmit([this](const std::string&) { ShowCode(); });
    }

    Color ColorEdit::GetColor() const
    {
        return mPicker->GetColor();
    }

    void ColorEdit::SetColor(Color color)
    {
        mPicker->SetColor(color);
        ShowCode();
    }

    void ColorEdit::SetAlphaEnabled(bool enabled)
    {
        mAlphaEnabled = enabled;
        mPicker->SetAlphaEnabled(enabled);
        ShowCode();
    }

    void ColorEdit::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void ColorEdit::ShowCode()
    {
        mCode->SetText(to_hex(GetColor(), mAlphaEnabled));
    }
}
