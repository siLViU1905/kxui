#include "kxui/Menu.h"

#include <utility>

#include "kxui/Builders.h"
#include "widgets/MenuRow.h"
#include "widgets/PopupFrame.h"

namespace kxui
{
    void open_menu(Context& context, Widget& anchor, const std::vector<MenuItem>& items, PopupOptions options)
    {
        auto    rows{column().AlignItems(Align::Stretch)};
        Widget* first{};
        for (const auto& item : items)
        {
            auto row{std::make_unique<details::MenuRow>(item, options.placement == PopupPlacement::Beside)};
            if (!first && row->IsFocusable())
                first = row.get();
            rows.Child(std::move(row));
        }

        options.initialFocus = first;
        context.OpenPopup(details::make_popup_frame(context.GetTheme(), rows.Build()), anchor, options);
    }

    void open_message(Context& context, const std::string& title, const std::string& message,
                      const std::vector<DialogButton>& buttons)
    {
        constexpr float      kRadius{12.f};
        constexpr float      kWidth{360.f};
        constexpr Transition kTransition{.duration = 0.15f};

        const auto& theme{context.GetTheme()};
        Button*     last{};
        auto        actions{row().Spacing(8.f).JustifyItems(Justify::End)};
        for (const auto& [text, onClick] : buttons)
            actions.Child(button(text).Bind(last).OnClick([&context, onClick]
            {
                context.ClosePopup();
                if (onClick)
                    onClick();
            }));

        auto dialog{
            column()
            .Padding(1.f)
            .Background(theme.popupBorder, kRadius)
            .FadeIn(kTransition)
            .SlideIn({0.f, 12.f}, kTransition)
            .Child(column()
                .MinWidth(kWidth)
                .Padding(20.f)
                .Spacing(14.f)
                .AlignItems(Align::Stretch)
                .Background(theme.popup, kRadius - 1.f)
                .Child(label(title).FontSize(theme.fontSize * 1.25f))
                .Child(label(message))
                .Child(std::move(actions)))
        };
        context.OpenDialog(dialog.Build(), last);
    }
}
