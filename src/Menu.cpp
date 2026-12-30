#include "kxui/Menu.h"

#include <algorithm>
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
        const auto&      theme{context.GetTheme()};
        const auto&      style{theme.dialog};
        const Transition transition{.duration = style.duration};
        Button*          last{};
        auto             actions{row().Spacing(style.buttonSpacing).JustifyItems(Justify::End)};
        for (const auto& [text, onClick] : buttons)
            actions.Child(button(text).Bind(last).OnClick([&context, onClick]
            {
                context.ClosePopup();
                if (onClick)
                    onClick();
            }));

        auto dialog{
            column()
            .Padding(theme.popupBorderWidth)
            .Background(theme.popupBorder, style.radius)
            .FadeIn(transition)
            .SlideIn({0.f, 12.f}, transition)
            .Child(column()
                .MinWidth(style.minWidth)
                .Padding(style.padding)
                .Spacing(style.spacing)
                .AlignItems(Align::Stretch)
                .Background(theme.popup, std::max(0.f, style.radius - theme.popupBorderWidth))
                .Child(label(title).FontSize(theme.fontSize * 1.25f))
                .Child(label(message))
                .Child(std::move(actions)))
        };
        context.OpenDialog(dialog.Build(), last);
    }
}
