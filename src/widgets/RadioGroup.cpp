#include "kxui/widgets/RadioGroup.h"

#include <algorithm>

#include "kxui/Context.h"
#include "kxui/widgets/Control.h"

namespace kxui
{
    namespace details
    {
        class RadioItem : public Control
        {
        public:
            // The function that draws the options belongs to the group and can change.
            RadioItem(size_t index, std::string text, const RadioGroup::PaintFunction& paint, std::function<void()> onSelect)
                : mIndex(index), mText(std::move(text)), mPaint(paint), mSelected(0.f), mOnSelect(std::move(onSelect))
            {
            }

            void SetSelected(bool selected)
            {
                const float duration{GetContext() ? GetTheme().interactionDuration : 0.f};
                mSelected.AnimateTo(selected ? 1.f : 0.f, {.duration = duration});
                StartAnimating();
            }

            void Activate() override
            {
                mOnSelect();
            }

        protected:
            Vec2 MeasureContent(const LayoutContext& layout, float maxWidth) override
            {
                const auto& theme{layout.GetTheme()};
                const auto& style{theme.radio};
                mTextSize = layout.MeasureText(mText, theme.fontSize);
                return {style.size + style.textGap + mTextSize.x, std::max(style.size, mTextSize.y)};
            }

            void PaintContent(Painter& painter) const override
            {
                auto state{GetState(painter.GetTheme())};
                if (!mPaint)
                {
                    PaintDefault(painter, state);
                    return;
                }
                state.paintDefault = [this, &painter, &state] { PaintDefault(painter, state); };
                mPaint(painter, state);
            }

            bool AnimateContent(float deltaTime) override
            {
                const bool interactionRunning{Control::AnimateContent(deltaTime)};
                mSelected.Advance(deltaTime);
                return interactionRunning || mSelected.IsRunning();
            }

        private:
            RadioState GetState(const Theme& theme) const
            {
                const auto& style{theme.radio};
                const auto& bounds{GetBounds()};
                RadioState  state;
                FillState(state);
                state.index = mIndex;
                state.text = mText;
                state.circle = {bounds.x, bounds.y + (bounds.height - style.size) / 2.f, style.size, style.size};
                state.textPosition = {state.circle.x + style.size + style.textGap, bounds.y + (bounds.height - mTextSize.y) / 2.f};
                state.selected = mSelected.Get();
                return state;
            }

            void PaintDefault(Painter& painter, const RadioState& state) const
            {
                const auto& theme{painter.GetTheme()};
                const auto& style{theme.radio};
                const auto& circle{state.circle};
                const float radius{style.size / 2.f};
                const float dotRadius{style.dotRadius * state.selected};
                const Color fill{style.fill.value_or(theme.accent)};
                const Color border{mix(style.border.value_or(theme.fieldBorder), fill, std::max(state.selected, state.hover))};

                PaintFocusRing(painter, circle, radius);
                painter.FillRect(circle, border, radius);
                painter.FillRect(circle.Inset(Edges::all(style.borderWidth)),
                                 mix(style.background.value_or(theme.field), fill, state.selected),
                                 std::max(0.f, radius - style.borderWidth));
                painter.FillRect(circle.Inset(Edges::all(radius - dotRadius)), style.dot.value_or(theme.thumb), dotRadius);
                painter.DrawString(state.textPosition, state.text, theme.fontSize, theme.text);
            }

            size_t                           mIndex;
            std::string                      mText;
            Vec2                             mTextSize;
            const RadioGroup::PaintFunction& mPaint;
            Animated<float>                  mSelected;
            std::function<void()>            mOnSelect;
        };
    }

    RadioGroup::RadioGroup(const std::vector<std::string>& options)
    {
        constexpr float kSpacing{8.f};
        SetSpacing(kSpacing);
        for (size_t i{}; i < options.size(); ++i)
            AddChild(std::make_unique<details::RadioItem>(i, options[i], mPaint, [this, i] { Select(i); }));
    }

    std::optional<size_t> RadioGroup::GetSelected() const
    {
        return mSelected;
    }

    void RadioGroup::SetSelected(std::optional<size_t> index)
    {
        const auto items{GetChildren()};
        if (index == mSelected || (index && *index >= items.size()))
            return;

        // Every child was created as a RadioItem by the constructor.
        const auto itemAt{[items](size_t i) -> details::RadioItem& { return static_cast<details::RadioItem&>(*items[i]); }};
        if (mSelected)
            itemAt(*mSelected).SetSelected(false);
        if (index)
            itemAt(*index).SetSelected(true);
        mSelected = index;
    }

    void RadioGroup::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    void RadioGroup::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    void RadioGroup::Select(size_t index)
    {
        if (mSelected == index)
            return;

        SetSelected(index);
        // Copied because the handler may replace itself.
        if (const auto onChange{mOnChange})
            onChange(index);
    }
}
