#include "kxui/Menu.h"

#include <algorithm>
#include <utility>

#include "kxui/Builders.h"
#include "widgets/MenuRow.h"
#include "widgets/PopupFrame.h"
#include "widgets/SearchList.h"

namespace kxui
{
    namespace details
    {
        void collect_commands(Context& context, const std::vector<MenuItem>& items, const std::string& path,
                              std::vector<std::unique_ptr<OptionItem>>& result)
        {
            for (const auto& item : items)
            {
                if (item.separator || !item.enabled)
                    continue;
                if (!item.items.empty())
                {
                    collect_commands(context, item.items, path + item.text + ": ", result);
                    continue;
                }

                const auto select{[&context, onSelect = item.onSelect]
                {
                    context.ClosePopup();
                    if (onSelect)
                        onSelect();
                }};
                auto option{
                    std::make_unique<OptionItem>(result.size(), path + item.text, item.checked, Dropdown::OptionPaintFunction{}, select)
                };
                option->SetDetail(item.shortcut);
                result.push_back(std::move(option));
            }
        }
    }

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

    void open_command_palette(Context& context, const std::vector<MenuItem>& items, std::string placeholder)
    {
        auto* root{context.GetRoot()};
        if (!root)
            return;

        const auto&                                       theme{context.GetTheme()};
        std::vector<std::unique_ptr<details::OptionItem>> options;
        details::collect_commands(context, items, {}, options);
        auto  content{std::make_unique<details::SearchList>(theme, std::move(placeholder), std::move(options), std::nullopt)};
        auto& list{*content};
        list.SetMinWidth(theme.menu.paletteWidth);

        const float width{theme.menu.paletteWidth + 2.f * (theme.popupBorderWidth + theme.popupPadding)};
        const float left{(context.GetDrawData().displaySize.x - width) / 2.f};
        context.OpenPopup(details::make_fixed_popup_frame(theme, std::move(content)), *root, {
            .placement = PopupPlacement::Position, .position = {left, theme.menu.paletteTop}, .initialFocus = &list.GetField()
        });
        list.RevealMarked();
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
