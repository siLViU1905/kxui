#include "kxui/widgets/NumberInput.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>

#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float kDragThreshold{3.f};
        constexpr float kNumberInputWidth{100.f};
    }

    NumberInput::NumberInput(float value) : TextInput(""), mValue(value)
    {
        SetWidth(details::kNumberInputWidth);
    }

    CursorShape NumberInput::GetCursorShape() const
    {
        return mEditing ? CursorShape::Text : CursorShape::ResizeHorizontal;
    }

    void NumberInput::Activate()
    {
        if (!mEditing && !mDragged)
            BeginEditing();
        mDragged = false;
    }

    float NumberInput::GetValue() const
    {
        return mValue;
    }

    void NumberInput::SetValue(float value)
    {
        mValue = std::clamp(value, mMin, mMax);
        InvalidatePaint();
    }

    void NumberInput::SetRange(float min, float max)
    {
        mMin = min;
        mMax = std::max(min, max);
        SetValue(mValue);
    }

    void NumberInput::SetStep(float step)
    {
        mStep = step;
    }

    void NumberInput::SetDecimals(int decimals)
    {
        mDecimals = std::max(0, decimals);
        InvalidatePaint();
    }

    void NumberInput::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void NumberInput::PaintContent(Painter& painter) const
    {
        if (mEditing)
        {
            TextInput::PaintContent(painter);
            return;
        }

        const auto&    theme{painter.GetTheme()};
        const Rect     content{GetFieldBounds().Inset(theme.fieldPadding)};
        const auto     text{Format()};
        const float    width{GetLayoutContext().MeasureText(text, theme.fontSize).x};
        TextInputState state;
        FillState(state);
        state.text = text;
        state.textPosition = {content.x + std::max(0.f, (content.width - width) / 2.f), content.y};
        state.textClip = content;
        PaintState(painter, std::move(state));
    }

    void NumberInput::HandlePress(Vec2 position, int clickCount)
    {
        if (mEditing)
        {
            TextInput::HandlePress(position, clickCount);
            return;
        }
        mPressX = position.x;
        mPressValue = mValue;
        mDragged = false;
    }

    void NumberInput::HandleDrag(Vec2 position)
    {
        if (mEditing)
        {
            TextInput::HandleDrag(position);
            return;
        }

        const float distance{position.x - mPressX};
        mDragged = mDragged || std::abs(distance) >= details::kDragThreshold;
        if (mDragged)
            ChangeValue(mPressValue + std::round(distance) * mStep);
    }

    bool NumberInput::HandleKey(const KeyPressed& event)
    {
        if (mEditing)
        {
            if (event.key != Key::Enter && event.key != Key::Escape)
                return TextInput::HandleKey(event);
            FinishEditing(event.key == Key::Enter);
            return true;
        }

        switch (event.key)
        {
            case Key::Left:
            case Key::Down: ChangeValue(mValue - mStep); return true;
            case Key::Right:
            case Key::Up: ChangeValue(mValue + mStep); return true;
            default: return false;
        }
    }

    void NumberInput::HandleText(char32_t codepoint)
    {
        if (!mEditing)
        {
            // Space already activates the widget.
            if (codepoint == U' ')
                return;
            BeginEditing();
        }
        TextInput::HandleText(codepoint);
    }

    void NumberInput::HandleInteractionChanged()
    {
        TextInput::HandleInteractionChanged();
        if (mEditing && !IsFocused())
            FinishEditing(true);
    }

    std::string NumberInput::Format() const
    {
        return std::format("{:.{}f}", mValue, mDecimals);
    }

    void NumberInput::ChangeValue(float value)
    {
        if (IsReadOnly())
            return;

        const float previous{mValue};
        SetValue(value);
        if (mValue == previous)
            return;

        // Copied because the handler may replace itself.
        if (const auto onChange{mOnChange})
            onChange(mValue);
    }

    void NumberInput::BeginEditing()
    {
        mEditing = true;
        SetText(Format());
        SelectAll();
    }

    void NumberInput::FinishEditing(bool confirm)
    {
        mEditing = false;
        InvalidatePaint();

        const auto  text{GetText()};
        char*       end{};
        const float value{std::strtof(text.c_str(), &end)};
        // Unchanged text must not round the value to the displayed decimals.
        if (confirm && end != text.c_str() && std::isfinite(value) && text != Format())
            ChangeValue(value);
    }
}
