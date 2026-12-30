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
            RadioItem(std::string text, std::function<void()> onSelect) : mText(std::move(text)),
                                                                          mSelected(0.f),
                                                                          mOnSelect(std::move(onSelect))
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
                const auto& theme{painter.GetTheme()};
                const auto& style{theme.radio};
                const auto& bounds{GetBounds()};
                const float radius{style.size / 2.f};
                const float amount{mSelected.Get()};
                const float dotRadius{style.dotRadius * amount};
                const Color fill{style.fill.value_or(theme.accent)};
                const Color border{mix(style.border.value_or(theme.fieldBorder), fill, std::max(amount, GetHoverAmount()))};
                const Rect  circle{bounds.x, bounds.y + (bounds.height - style.size) / 2.f, style.size, style.size};

                PaintFocusRing(painter, circle, radius);
                painter.FillRect(circle, border, radius);
                painter.FillRect(circle.Inset(Edges::all(style.borderWidth)),
                                 mix(style.background.value_or(theme.field), fill, amount),
                                 std::max(0.f, radius - style.borderWidth));
                painter.FillRect(circle.Inset(Edges::all(radius - dotRadius)), style.dot.value_or(theme.thumb), dotRadius);
                painter.DrawString({circle.x + style.size + style.textGap, bounds.y + (bounds.height - mTextSize.y) / 2.f},
                                   mText, theme.fontSize, theme.text);
            }

            bool AnimateContent(float deltaTime) override
            {
                const bool interactionRunning{Control::AnimateContent(deltaTime)};
                mSelected.Advance(deltaTime);
                return interactionRunning || mSelected.IsRunning();
            }

        private:
            std::string           mText;
            Vec2                  mTextSize;
            Animated<float>       mSelected;
            std::function<void()> mOnSelect;
        };
    }

    RadioGroup::RadioGroup(const std::vector<std::string>& options)
    {
        constexpr float kSpacing{8.f};
        SetSpacing(kSpacing);
        for (size_t i{}; i < options.size(); ++i)
            AddChild(std::make_unique<details::RadioItem>(options[i], [this, i] { Select(i); }));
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
