#include "kxui/widgets/Dropdown.h"

#include <algorithm>

#include "OptionItem.h"
#include "PopupFrame.h"
#include "kxui/Builders.h"
#include "kxui/Context.h"

namespace kxui
{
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
            auto item{std::make_unique<details::OptionItem>(i, mOptions[i], mSelected == i, mPaintOption, [this, i]
            {
                GetContext()->ClosePopup();
                Select(i);
            })};
            if (mSelected.value_or(0) == i)
                selected = item.get();
            items.Child(std::move(item));
        }

        // The popup is not a child, so it has to be given the style.
        const Theme theme{GetTheme()};
        auto        frame{details::make_popup_frame(theme, items.Build())};
        frame->SetStyle([theme](Theme& target) { target = theme; });
        GetContext()->OpenPopup(std::move(frame), *this, {.initialFocus = selected});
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

    void Dropdown::SetPaintFunction(PaintFunction paint)
    {
        mPaint = std::move(paint);
        InvalidatePaint();
    }

    void Dropdown::SetOptionPaintFunction(OptionPaintFunction paint)
    {
        mPaintOption = std::move(paint);
    }

    Vec2 Dropdown::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        const auto& theme{layout.GetTheme()};
        Vec2        text{layout.MeasureText(mPlaceholder, theme.fontSize)};
        for (const auto& option : mOptions)
            text.x = std::max(text.x, layout.MeasureText(option, theme.fontSize).x);

        const Vec2 size{text + theme.fieldPadding.Size() + Vec2{theme.dropdown.chevronGap + theme.dropdown.chevronSize.x, 0.f}};
        return {mWidth.value_or(size.x), size.y};
    }

    void Dropdown::PaintContent(Painter& painter) const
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

    DropdownState Dropdown::GetState(const Theme& theme) const
    {
        const auto&   style{theme.dropdown};
        const auto&   bounds{GetBounds()};
        const Rect    content{bounds.Inset(theme.fieldPadding)};
        DropdownState state;
        FillState(state);
        state.text = mSelected ? mOptions[*mSelected] : mPlaceholder;
        state.placeholder = !mSelected;
        state.textPosition = content.Position();
        state.textClip = content.Inset({0.f, 0.f, style.chevronGap + style.chevronSize.x, 0.f});
        state.chevron = {
            content.x + content.width - style.chevronSize.x, bounds.y + (bounds.height - style.chevronSize.y) / 2.f,
            style.chevronSize.x, style.chevronSize.y
        };
        state.open = GetContext() && GetContext()->HasPopupFrom(*this);
        return state;
    }

    void Dropdown::PaintDefault(Painter& painter, const DropdownState& state) const
    {
        const auto& theme{painter.GetTheme()};
        const auto& style{theme.dropdown};

        PaintFocusRing(painter, state.bounds, theme.fieldRadius);
        painter.FillRect(state.bounds, mix(theme.fieldBorder, theme.focusRing, state.hover * 0.5f), theme.fieldRadius);
        painter.FillRect(state.bounds.Inset(Edges::all(theme.fieldBorderWidth)), theme.field,
                         std::max(0.f, theme.fieldRadius - theme.fieldBorderWidth));

        painter.PushClip(state.textClip);
        painter.DrawString(state.textPosition, GetLayoutContext().ElideText(state.text, theme.fontSize, state.textClip.width),
                           theme.fontSize, state.placeholder ? theme.placeholder : theme.text);
        painter.PopClip();

        const Vec2 tip{state.chevron.x + state.chevron.width / 2.f, state.chevron.y + state.chevron.height};
        for (const float side : {-1.f, 1.f})
            painter.DrawLine(tip, tip + Vec2{side * state.chevron.width / 2.f, -state.chevron.height},
                             style.chevronStroke, style.chevron.value_or(theme.placeholder));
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
