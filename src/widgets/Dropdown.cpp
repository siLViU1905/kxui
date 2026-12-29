#include "kxui/widgets/Dropdown.h"

#include <algorithm>

#include "OptionItem.h"
#include "kxui/Builders.h"
#include "kxui/Context.h"

namespace kxui
{
    namespace details
    {
        constexpr float      kChevronWidth{10.f};
        constexpr float      kChevronHeight{5.f};
        constexpr float      kChevronStroke{1.75f};
        constexpr float      kChevronGap{12.f};
        constexpr float      kDropdownBorder{1.f};
        constexpr float      kPopupPadding{4.f};
        constexpr float      kPopupMaxHeight{260.f};
        constexpr float      kPopupSlide{-6.f};
        constexpr Transition kPopupTransition{.duration = 0.12f};
    }

    Dropdown::Dropdown(std::vector<std::string> options) : mOptions(std::move(options))
    {
    }

    void Dropdown::Activate()
    {
        if (mOptions.empty())
            return;

        auto    items{column().AlignItems(Align::Stretch)};
        Widget* selected{};
        for (size_t i{}; i < mOptions.size(); ++i)
        {
            auto item{std::make_unique<details::OptionItem>(mOptions[i], mSelected == i, [this, i]
            {
                GetContext()->ClosePopup();
                Select(i);
            })};
            if (mSelected.value_or(0) == i)
                selected = item.get();
            items.Child(std::move(item));
        }

        const auto& theme{GetContext()->GetTheme()};
        const float radius{theme.fieldRadius + details::kPopupPadding};
        auto        popup{
            column()
            .Padding(details::kDropdownBorder)
            .AlignItems(Align::Stretch)
            .Background(theme.popupBorder, radius)
            .FadeIn(details::kPopupTransition)
            .SlideIn({0.f, details::kPopupSlide}, details::kPopupTransition)
            .Child(column()
                .Grow()
                .Padding(details::kPopupPadding)
                .AlignItems(Align::Stretch)
                .Background(theme.popup, radius - details::kDropdownBorder)
                .Child(scroll_view(std::move(items)).MaxHeight(details::kPopupMaxHeight).Grow()))
        };
        GetContext()->OpenPopup(popup.Build(), *this, {.initialFocus = selected});
    }

    void Dropdown::SetOptions(std::vector<std::string> options)
    {
        mOptions = std::move(options);
        mSelected.reset();
        InvalidateLayout();
    }

    std::optional<size_t> Dropdown::GetSelected() const
    {
        return mSelected;
    }

    void Dropdown::SetSelected(std::optional<size_t> index)
    {
        if (index && *index >= mOptions.size())
            return;

        mSelected = index;
        InvalidatePaint();
    }

    void Dropdown::SetPlaceholder(std::string placeholder)
    {
        mPlaceholder = std::move(placeholder);
        InvalidateLayout();
    }

    void Dropdown::SetWidth(std::optional<float> width)
    {
        mWidth = width;
        InvalidateLayout();
    }

    void Dropdown::SetOnChange(OnChange onChange)
    {
        mOnChange = std::move(onChange);
    }

    Vec2 Dropdown::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        Vec2        text{layout.MeasureText(mPlaceholder, theme.fontSize)};
        for (const auto& option : mOptions)
            text.x = std::max(text.x, layout.MeasureText(option, theme.fontSize).x);

        const Vec2 size{text + theme.fieldPadding.Size() + Vec2{details::kChevronGap + details::kChevronWidth, 0.f}};
        return {mWidth.value_or(size.x), size.y};
    }

    void Dropdown::PaintContent(Painter& painter) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& bounds{GetBounds()};
        const Rect  content{bounds.Inset(theme.fieldPadding)};

        PaintFocusRing(painter, bounds, theme.fieldRadius);
        painter.FillRect(bounds, mix(theme.fieldBorder, theme.focusRing, GetHoverAmount() * 0.5f), theme.fieldRadius);
        painter.FillRect(bounds.Inset(Edges::all(details::kDropdownBorder)), theme.field,
                         theme.fieldRadius - details::kDropdownBorder);

        painter.PushClip(content.Inset({0.f, 0.f, details::kChevronGap + details::kChevronWidth, 0.f}));
        if (mSelected)
            painter.DrawString(content.Position(), mOptions[*mSelected], theme.fontSize, theme.text);
        else
            painter.DrawString(content.Position(), mPlaceholder, theme.fontSize, theme.placeholder);
        painter.PopClip();

        const Vec2 tip{
            content.x + content.width - details::kChevronWidth / 2.f,
            bounds.y + (bounds.height + details::kChevronHeight) / 2.f
        };
        for (const float side : {-1.f, 1.f})
            painter.DrawLine(tip, tip + Vec2{side * details::kChevronWidth / 2.f, -details::kChevronHeight},
                             details::kChevronStroke, theme.placeholder);
    }

    bool Dropdown::HandleKey(const KeyPressed& event)
    {
        if ((event.key != Key::Up && event.key != Key::Down) || mOptions.empty())
            return false;

        if (!mSelected)
            Select(0);
        else if (event.key == Key::Down && *mSelected + 1 < mOptions.size())
            Select(*mSelected + 1);
        else if (event.key == Key::Up && *mSelected > 0)
            Select(*mSelected - 1);
        return true;
    }

    void Dropdown::Select(size_t index)
    {
        if (mSelected == index)
            return;

        SetSelected(index);
        // Copied because the handler may replace itself.
        if (const auto onChange{mOnChange})
            onChange(index);
    }
}
