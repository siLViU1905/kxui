#include "ToastStack.h"

#include <algorithm>
#include <utility>

#include "kxui/Builders.h"

namespace kxui::details
{
    // Leaves the keyboard focus where the user is working.
    class ToastButton : public Button
    {
    public:
        using Button::Button;

        bool IsFocusable() const override
        {
            return false;
        }
    };

    ToastStack::ToastStack()
    {
        SetAlign(Align::End);
        SetJustify(Justify::End);
    }

    void ToastStack::Add(const Theme& theme, const Toast& toast)
    {
        const auto&      style{theme.toast};
        const Transition transition{.duration = style.duration};
        const float      radius{std::max(0.f, style.radius - theme.popupBorderWidth)};
        SetPadding(Edges::all(style.margin));
        SetSpacing(style.spacing);
        SetLayoutTransition(transition);

        auto content{
            row()
            .Grow()
            .Padding(style.padding)
            .Spacing(style.spacing)
            .AlignItems(Align::Center)
            .Child(label(toast.text).Grow())
        };
        Column*    frame{};
        const auto addButton{[&](std::string text, std::optional<IconId> icon, std::function<void()> onClick)
        {
            auto button{std::make_unique<ToastButton>(std::move(text))};
            button->SetIcon(icon);
            button->SetOnClick(std::move(onClick));
            button->SetStyle([icon](Theme& target)
            {
                target.button = target.popup;
                target.buttonPadding = Edges::symmetric(icon ? 6.f : 10.f, 6.f);
                target.buttonIconGap = 0.f;
                target.text = icon ? target.placeholder : target.accent;
            });
            content.Child(std::move(button));
        }};

        auto       box{column().Bind(frame)};
        const auto close{[this, frame] { Close(frame); }};
        if (!toast.action.empty())
            addButton(toast.action, std::nullopt, [close, onAction = toast.onAction]
            {
                close();
                if (onAction)
                    onAction();
            });
        addButton({}, IconId::Close, close);

        AddChild(box
            .Padding(theme.popupBorderWidth)
            .AlignItems(Align::Stretch)
            .Background(theme.popupBorder, style.radius)
            .DropShadow()
            .FadeIn(transition)
            .SlideIn({0.f, 12.f}, transition)
            .Child(row()
                .AlignItems(Align::Stretch)
                .Background(theme.popup, radius)
                .Child(column().MinWidth(style.barWidth).Background(toast.color.value_or(theme.accent), {radius, 0.f, 0.f, radius}))
                .Child(std::move(content)))
            .Build());
        mEntries.push_back({frame, toast.duration});
        while (mEntries.size() > std::max<size_t>(1, style.maxCount))
            Close(mEntries.front().widget);
    }

    void ToastStack::CloseAll()
    {
        while (!mEntries.empty())
            Close(mEntries.back().widget);
    }

    void ToastStack::Track(double time, const Widget* hovered)
    {
        // Enough to come back after leaving the message by accident.
        constexpr double kGrace{1.5};

        std::vector<const Widget*> over;
        for (auto& [widget, duration, end] : mEntries)
        {
            if (duration <= 0.f)
                continue;
            if (!end)
                end = time + duration;

            const auto* ancestor{hovered};
            while (ancestor && ancestor != widget)
                ancestor = ancestor->GetParent();
            if (ancestor)
                end = std::max(*end, time + kGrace);
            else if (time >= *end)
                over.push_back(widget);
        }
        for (const auto* widget : over)
            Close(widget);
    }

    std::optional<double> ToastStack::GetNextEnd() const
    {
        std::optional<double> next;
        for (const auto& [widget, duration, end] : mEntries)
            if (duration > 0.f)
                next = std::min(next.value_or(end.value_or(0.)), end.value_or(0.));
        return next;
    }

    Vec2 ToastStack::MeasureContent(const LayoutContext& layout, float maxWidth)
    {
        return Column::MeasureContent(layout, std::min(maxWidth, layout.GetTheme().toast.maxWidth + GetPadding().Size().x));
    }

    void ToastStack::Close(const Widget* widget)
    {
        const auto found{std::ranges::find(mEntries, widget, &Entry::widget)};
        if (found == mEntries.end())
            return;

        auto& closed{*found->widget};
        mEntries.erase(found);
        RemoveChild(closed, {.duration = GetTheme().toast.duration});
    }
}
