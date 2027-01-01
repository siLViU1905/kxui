#include <array>
#include <string>

#include "VisualTest.h"

namespace visual
{
    const std::string kLongText{"A sentence that is too long to fit on a single line of this rather small window"};

    TEST_F(VisualTest, Text)
    {
        Show(kxui::column()
            .Padding(16.f)
            .Spacing(10.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::label("Sizes from 12").FontSize(12.f))
            .Child(kxui::label("to 32").FontSize(32.f).TextColor({92, 140, 245}))
            .Child(kxui::label(kLongText))
            .Child(kxui::label(kLongText).Elide())
            .Child(kxui::label("Română: ăâîșț ĂÂÎȘȚ\nΕλληνικά, Кириллица"))
            .Child(kxui::label("Faded").Opacity(0.4f)));
        Check("text");
    }

    TEST_F(VisualTest, Controls)
    {
        const auto fill{[this]
        {
            Show(kxui::column()
                .Padding(16.f)
                .Spacing(12.f)
                .Child(kxui::row()
                    .Spacing(8.f)
                    .Child(kxui::button("Button"))
                    .Child(kxui::button("Icon").Icon(kxui::IconId::Folder))
                    .Child(kxui::button("Disabled").Enabled(false)))
                .Child(kxui::row()
                    .Spacing(16.f)
                    .Child(kxui::checkbox("Off"))
                    .Child(kxui::checkbox("On").Checked()))
                .Child(kxui::radio_group({"First", "Second"}).Selected(1))
                .Child(kxui::slider(0.f, 1.f).Value(0.3f))
                .Child(kxui::progress_bar(0.6f))
                .Child(kxui::row()
                    .Spacing(8.f)
                    .Child(kxui::dropdown({"One", "Two"}).Selected(0))
                    .Child(kxui::number_input(1.5f))));
        }};
        fill();
        MovePointer({40.f, 30.f});
        Check("controls");

        // The same at the scale of a sharper display.
        SetDisplay({480.f, 360.f}, 1.5f);
        fill();
        MovePointer({479.f, 359.f});
        Check("controls_scaled");
    }

    TEST_F(VisualTest, LightTheme)
    {
        auto theme{mContext->GetTheme()};
        theme.text = {30, 34, 44};
        theme.button = {214, 219, 230};
        theme.field = {250, 250, 252};
        theme.fieldBorder = {176, 184, 200};
        mContext->SetTheme(theme);
        Show(kxui::column()
            .Padding(16.f)
            .Spacing(12.f)
            .Background({236, 238, 243})
            .Child(kxui::button("Button"))
            .Child(kxui::text_input("Text"))
            .Child(kxui::checkbox("Checked").Checked()));
        Check("light_theme");
    }

    TEST_F(VisualTest, TextFields)
    {
        kxui::TextInput* focused{};
        Show(kxui::column()
            .Padding(16.f)
            .Spacing(10.f)
            .Child(kxui::text_input("Selected text").Bind(focused))
            .Child(kxui::text_input().Placeholder("Placeholder"))
            .Child(kxui::text_input("secret").Password())
            .Child(kxui::text_input("12").Error("Needs at least 4 digits, and this message wraps"))
            .Child(kxui::text_area("Several lines\nof text").Size({300.f, 80.f})));
        ASSERT_TRUE(mContext->Focus(*focused));
        for (int i{}; i < 4; ++i)
            Press(kxui::Key::Left, true);
        Check("text_fields");
    }

    TEST_F(VisualTest, Structure)
    {
        Show(kxui::column()
            .Padding(16.f)
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::tabs()
                .Tab("First", kxui::label("Content"))
                .Tab("A title that is far too long for the space", kxui::label("2"))
                .Tab("Another title that is far too long", kxui::label("3")))
            .Child(kxui::collapsible("Section", kxui::label("Inside")).Expanded())
            .Child(kxui::tree_view({
                {.id = 1, .text = "Folder", .children = {{.id = 2, .text = "File", .icon = kxui::IconId::File}}, .expanded = true}
            }).Selected(2))
            .Child(kxui::scroll_view(kxui::label(kLongText + ". " + kLongText + ". " + kLongText)).Height(48.f)));
        Check("structure");
    }

    TEST_F(VisualTest, Tables)
    {
        Show(kxui::table({
                {.title = "Name", .width = 140.f, .grow = 1.f, .less = [](size_t a, size_t b) { return a < b; }},
                {.title = "A long title", .width = 80.f},
                {.title = "Size", .width = 90.f, .align = kxui::Align::End}
            }, 50, [](size_t row, size_t column) { return column == 1 ? kLongText : std::to_string(row * (column + 7)); })
            .Sort({0, true})
            .SelectedRows({47, 45}));
        Check("table");
    }

    TEST_F(VisualTest, Properties)
    {
        std::string          name{"Lamp"};
        float                intensity{3.5f};
        bool                 shadows{true};
        size_t               kind{1};
        kxui::Color          color{222, 88, 88};
        std::array<float, 3> position{1.f, 2.5f, -4.f};
        Show(kxui::column()
            .Padding(16.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::property_grid()
                .Text("Name", kxui::make_property_value(name))
                .Category("Light")
                .Number("Intensity", kxui::make_property_value(intensity, 1.f))
                .Switch("Casts shadows onto everything around it", kxui::make_property_value(shadows, true))
                .Choice("Kind", {"Point", "Spot"}, kxui::make_property_value(kind, 0))
                .Color("Color", kxui::make_property_value(color))
                .Category("Transform")
                .Vector("Position", kxui::make_property_value(position, std::array{0.f, 0.f, 0.f}))
                .Category("Closed", false)
                .Number("Hidden", kxui::make_property_value(intensity))));
        Check("property_grid");
    }

    TEST_F(VisualTest, PropertiesWithNamesOnTheRight)
    {
        float                intensity{3.5f};
        bool                 shadows{true};
        std::array<float, 3> position{1.f, 2.5f, -4.f};
        Show(kxui::column()
            .Padding(16.f)
            .AlignItems(kxui::Align::Stretch)
            .Style([](kxui::Theme& theme) { theme.propertyGrid.namesOnRight = true; })
            .Child(kxui::property_grid()
                .Category("Light")
                .Number("Intensity", kxui::make_property_value(intensity, 1.f))
                .Switch("Casts shadows onto everything around it", kxui::make_property_value(shadows, true))
                .Category("Transform")
                .Vector("Position", kxui::make_property_value(position, std::array{0.f, 0.f, 0.f}))));
        Check("property_grid_names_right");
    }

    TEST_F(VisualTest, Docking)
    {
        Show(kxui::dock_area()
            .Panel("Scene", kxui::label("Scene"))
            .Panel("Console", kxui::label("Console"), {.side = kxui::DockSide::Bottom, .relativeTo = "Scene", .ratio = 0.4f})
            .Panel("Assets", kxui::label("Assets"), {.relativeTo = "Console"})
            .Panel("Inspector", kxui::label("Inspector"), {.side = kxui::DockSide::Right, .ratio = 0.3f}));
        Check("docking");
    }
}
