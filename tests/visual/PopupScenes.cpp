#include <vector>

#include "VisualTest.h"

namespace visual
{
    TEST_F(VisualTest, Dropdowns)
    {
        kxui::Dropdown* dropdown{};
        Show(kxui::column()
            .Padding(16.f)
            .Child(kxui::dropdown({"Coffee", "Tea", "Hot chocolate"}).Selected(1).Bind(dropdown)));
        ASSERT_TRUE(mContext->Focus(*dropdown));
        Press(kxui::Key::Enter);
        Check("dropdown");

        mContext->ClosePopup();
        dropdown->SetSearch("Search");
        Press(kxui::Key::Enter);
        mContext->PushText("TE");
        Check("dropdown_search");
    }

    TEST_F(VisualTest, Menus)
    {
        const std::vector<kxui::MenuItem> items{
            {.text = "New", .shortcut = "Ctrl+N"},
            {.text = "Recent", .items = {{.text = "castle.scene"}}},
            {.separator = true},
            {.text = "Grid", .checked = true},
            {.text = "Save", .enabled = false}
        };
        Show(kxui::column().Child(kxui::menu_bar().Menu("File", items).Menu("Edit", {{.text = "Undo"}})));
        Click({20.f, 16.f});
        Check("menu");

        mContext->ClosePopups();
        kxui::open_command_palette(*mContext, items);
        Check("command_palette");
    }

    TEST_F(VisualTest, DialogsAndMessages)
    {
        Show(kxui::column().Padding(16.f).Child(kxui::label("Behind the dialog")));
        kxui::open_message(*mContext, "Delete everything?", "This cannot be undone.", {{"Cancel", {}}, {"Delete", {}}});
        // Without a duration, so that waiting for the animations does not close them.
        mContext->ShowToast({.text = "castle.scene was deleted", .action = "Undo", .duration = 0.f});
        mContext->ShowToast({
            .text = "The scene could not be saved, because the disk is full.", .duration = 0.f, .color = mContext->GetTheme().error
        });
        Check("dialog_and_messages");
    }
}
