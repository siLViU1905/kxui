#include "DemoUi.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string_view>
#include <utility>
#include <vector>

namespace demo
{
    namespace details
    {
        constexpr kxui::Color kAccent{92, 140, 245};
        constexpr kxui::Color kMuted{128, 136, 156};
        constexpr kxui::Color kSuccess{58, 166, 104};
        constexpr kxui::Color kDanger{222, 88, 88};
        constexpr size_t      kMaxDynamicItems{7};
        constexpr float       kFocusMargin{4.f};
        constexpr uint64_t    kFirstGroupId{1000};

        struct PanelColors
        {
            kxui::Color shell;
            kxui::Color sidebar;
            kxui::Color page;
        };

        constexpr PanelColors kDarkPanels{{18, 19, 24}, {26, 28, 37}, {32, 35, 46}};
        constexpr PanelColors kLightPanels{{214, 218, 228}, {232, 235, 242}, {248, 249, 252}};

        kxui::Theme make_light_theme()
        {
            kxui::Theme theme;
            theme.text = {34, 38, 50};
            theme.button = {208, 214, 228};
            theme.buttonHovered = {190, 199, 220};
            theme.buttonPressed = {172, 182, 208};
            theme.focusRing = kAccent;
            theme.thumb = {255, 255, 255};
            theme.field = {255, 255, 255};
            theme.fieldBorder = {190, 197, 214};
            theme.popup = {255, 255, 255};
            theme.popupBorder = {200, 206, 221};
            return theme;
        }

        // Takes the styles that the "Control shape" buttons change and leaves the rest of the theme alone.
        void use_controls_of(kxui::Theme& theme, const kxui::Theme& source)
        {
            theme.checkbox = source.checkbox;
            theme.radio = source.radio;
            theme.slider = source.slider;
            theme.progressBar = source.progressBar;
            theme.scrollBar = source.scrollBar;
        }

        kxui::Theme make_square_controls()
        {
            kxui::Theme theme;
            theme.checkbox.radius = 0.f;
            theme.checkbox.fill = kxui::Color{46, 160, 90};
            theme.slider.trackRadius = 0.f;
            theme.progressBar.radius = 0.f;
            theme.scrollBar.radius = 0.f;
            return theme;
        }

        kxui::Theme make_large_controls()
        {
            kxui::Theme theme;
            theme.checkbox.size = 32.f;
            theme.checkbox.radius = 10.f;
            theme.checkbox.markWidth = 3.f;
            theme.radio.size = 32.f;
            theme.radio.dotRadius = 7.f;
            theme.slider.height = 36.f;
            theme.slider.trackHeight = 12.f;
            theme.slider.thumbRadius = 14.f;
            theme.progressBar.height = 16.f;
            theme.scrollBar.width = 20.f;
            theme.scrollBar.thumbWidth = 12.f;
            return theme;
        }

        void paint_glowing_button(kxui::Painter& painter, const kxui::ButtonState& state)
        {
            constexpr kxui::Color kLeft{92, 140, 245};
            constexpr kxui::Color kRight{186, 92, 235};

            const auto& theme{painter.GetTheme()};
            const float radius{state.bounds.height / 2.f};
            auto        glow{kLeft};
            glow.a = static_cast<uint8_t>(90.f + 120.f * state.hover);
            painter.DrawShadow(state.bounds, {.color = glow, .blur = 8.f + 8.f * state.hover, .offset = {0.f, 3.f}}, radius);

            const auto left{kxui::mix(kLeft, {0, 0, 0}, 0.25f * state.press)};
            const auto right{kxui::mix(kRight, {0, 0, 0}, 0.25f * state.press)};
            painter.FillGradient(state.bounds, {left, right, right, left}, radius);
            if (state.focus > 0.f)
                painter.StrokeRect(state.bounds, theme.focusRingWidth, {255, 255, 255}, radius);
            if (state.icon)
                kxui::paint_icon(painter, *state.icon, state.iconBounds, {255, 255, 255});
            painter.DrawString(state.textPosition, state.text, theme.fontSize, {255, 255, 255});
        }

        // Needs room for a switch that is twice as wide as the box.
        void paint_switch(kxui::Painter& painter, const kxui::CheckboxState& state)
        {
            const auto&      theme{painter.GetTheme()};
            const float      radius{state.box.height / 2.f};
            const kxui::Rect track{state.box.x, state.box.y, 2.f * state.box.width, state.box.height};
            painter.FillRect(track, kxui::mix(theme.fieldBorder, theme.accent, state.checked), radius);
            if (state.focus > 0.f)
                painter.StrokeRect(track, theme.focusRingWidth, theme.focusRing, radius);

            const float x{track.x + radius + (track.width - 2.f * radius) * state.checked};
            painter.FillCircle({x, track.y + radius}, radius - 3.f + state.hover, theme.thumb);
            painter.DrawString(state.textPosition, state.text, theme.fontSize, theme.text);
        }

        void paint_card(kxui::Painter& painter, const kxui::RadioState& state)
        {
            const auto& theme{painter.GetTheme()};
            painter.FillRect(state.bounds, kxui::mix(theme.field, theme.button, state.hover), theme.fieldRadius);
            painter.StrokeRect(state.bounds, 1.f + state.selected, kxui::mix(theme.fieldBorder, theme.accent, state.selected),
                               theme.fieldRadius);
            if (state.focus > 0.f)
                painter.StrokeRect(state.bounds.Inset(kxui::Edges::all(4.f)), 1.f, theme.focusRing, theme.fieldRadius);
            painter.DrawString(state.textPosition, state.text, theme.fontSize,
                               kxui::mix(theme.placeholder, theme.text, state.selected));
        }

        // The usual slider, on top of marks for every tenth of the range.
        void paint_marked_slider(kxui::Painter& painter, const kxui::SliderState& state)
        {
            constexpr int kMarks{10};

            const auto& theme{painter.GetTheme()};
            const float inset{theme.slider.thumbRadius};
            for (int i{}; i <= kMarks; ++i)
            {
                const float progress{static_cast<float>(i) / static_cast<float>(kMarks)};
                const float x{state.bounds.x + inset + (state.bounds.width - 2.f * inset) * progress};
                painter.FillRect({x - 1.f, state.bounds.y, 2.f, state.bounds.height},
                                 progress <= state.progress ? theme.accent : theme.fieldBorder);
            }
            state.paintDefault();
        }

        void paint_segments(kxui::Painter& painter, const kxui::ProgressBarState& state)
        {
            constexpr int   kSegments{12};
            constexpr float kGap{3.f};

            const auto& theme{painter.GetTheme()};
            const float width{(state.bounds.width + kGap) / static_cast<float>(kSegments)};
            for (int i{}; i < kSegments; ++i)
            {
                const float amount{std::clamp(state.progress * static_cast<float>(kSegments) - static_cast<float>(i), 0.f, 1.f)};
                painter.FillRect({state.bounds.x + width * static_cast<float>(i), state.bounds.y, width - kGap, state.bounds.height},
                                 kxui::mix(theme.fieldBorder, theme.accent, amount), 2.f);
            }
        }

        void paint_pill_dropdown(kxui::Painter& painter, const kxui::DropdownState& state)
        {
            const auto& theme{painter.GetTheme()};
            const float radius{state.bounds.height / 2.f};
            painter.FillRect(state.bounds, kxui::mix(theme.button, theme.buttonHovered, state.hover), radius);
            if (state.open || state.focus > 0.f)
                painter.StrokeRect(state.bounds, theme.focusRingWidth, theme.accent, radius);
            painter.PushClip(state.textClip);
            painter.DrawString(state.textPosition, state.text, theme.fontSize, state.placeholder ? theme.placeholder : theme.text);
            painter.PopClip();
            kxui::paint_icon(painter, state.open ? kxui::IconId::ChevronUp : kxui::IconId::ChevronDown,
                             state.chevron.Inset(kxui::Edges::all(-4.f)), theme.accent);
        }

        void paint_marked_option(kxui::Painter& painter, const kxui::OptionState& state)
        {
            const auto& theme{painter.GetTheme()};
            const float highlight{std::max(state.hover, state.focus)};
            painter.FillRect(state.bounds, kxui::mix(theme.popup, theme.buttonHovered, highlight), theme.fieldRadius);
            if (state.selected)
                painter.FillRect({state.bounds.x, state.bounds.y + 6.f, 3.f, state.bounds.height - 12.f}, theme.accent, 1.5f);
            painter.DrawString(state.textPosition + kxui::Vec2{4.f * highlight, 0.f}, state.text, theme.fontSize, theme.text);
        }

        // Only a line below the text. Works for every field that has a paintText.
        template<typename State>
        void paint_underlined(kxui::Painter& painter, const State& state)
        {
            const auto& theme{painter.GetTheme()};
            const float bottom{state.bounds.y + state.bounds.height};
            const float width{state.bounds.width * state.focus};
            painter.FillRect({state.bounds.x, bottom - 1.f, state.bounds.width, 1.f},
                             kxui::mix(theme.fieldBorder, theme.text, state.hover));
            painter.FillRect({state.bounds.x + (state.bounds.width - width) / 2.f, bottom - 2.f, width, 2.f}, theme.accent);
            state.paintText();
        }

        void paint_pill_tab(kxui::Painter& painter, const kxui::TabState& state)
        {
            const auto& theme{painter.GetTheme()};
            const float radius{state.bounds.height / 2.f};
            painter.FillRect(state.bounds, state.selected ? theme.accent : kxui::mix(theme.field, theme.button, state.hover), radius);
            if (state.focus > 0.f)
                painter.StrokeRect(state.bounds, theme.focusRingWidth, theme.text, radius);
            painter.DrawString(state.textPosition, state.text, theme.fontSize, state.selected ? theme.thumb : theme.text);
        }

        void paint_row_card(kxui::Painter& painter, const kxui::TableRowState& state)
        {
            const auto& theme{painter.GetTheme()};
            const auto  card{state.bounds.Inset({2.f, 2.f, 2.f, 2.f})};
            painter.FillRect(card, state.hovered ? theme.button : theme.field, theme.fieldRadius);
            if (state.selected)
                painter.FillRect({card.x, card.y, 4.f, card.height}, theme.accent, 2.f);
            if (state.focused)
                painter.StrokeRect(card, 1.f, theme.focusRing, theme.fieldRadius);
            state.paintCells();
        }

        void paint_quiet_title(kxui::Painter& painter, const kxui::TableTitleState& state)
        {
            const auto& theme{painter.GetTheme()};
            const auto  color{state.sorted ? theme.accent : kxui::mix(theme.placeholder, theme.text, std::max(state.hover, state.focus))};
            painter.PushClip(state.textClip);
            painter.DrawString(state.textPosition, state.text, theme.fontSize, color);
            painter.PopClip();
            if (state.sorted)
                kxui::paint_icon(painter, state.descending ? kxui::IconId::ChevronDown : kxui::IconId::ChevronUp, state.sortIcon, color);
        }

        std::string_view to_string(kxui::Align align)
        {
            switch (align)
            {
                case kxui::Align::Start: return "Start";
                case kxui::Align::Center: return "Center";
                case kxui::Align::End: return "End";
                case kxui::Align::Stretch: return "Stretch";
            }
            return "Unknown";
        }

        std::string_view to_string(kxui::Justify justify)
        {
            switch (justify)
            {
                case kxui::Justify::Start: return "Start";
                case kxui::Justify::Center: return "Center";
                case kxui::Justify::End: return "End";
            }
            return "Unknown";
        }

        std::string describe_clicks(int count)
        {
            return std::format("Clicked {} {}", count, count == 1 ? "time" : "times");
        }

        kxui::LabelBuilder heading(std::string text)
        {
            return kxui::label(std::move(text)).FontSize(18.f).TextColor(kAccent);
        }

        kxui::LabelBuilder hint(std::string text)
        {
            return kxui::label(std::move(text)).FontSize(14.f).TextColor(kMuted);
        }

        // Marks a button whose action cannot be taken back.
        void danger(kxui::Theme& theme)
        {
            theme.button = kDanger;
            theme.buttonHovered = {236, 112, 112};
            theme.buttonPressed = {190, 66, 66};
            theme.text = {255, 255, 255};
        }

        bool contains_ignoring_case(std::string_view text, std::string_view search)
        {
            const auto lower{[](char character)
            {
                return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
            }};
            return !std::ranges::search(text, search, {}, lower, lower).empty() || search.empty();
        }

        // Keeps the pages whose name contains the search, and the groups around them.
        std::vector<kxui::TreeNode> filter_pages(std::vector<kxui::TreeNode> groups, std::string_view search)
        {
            for (auto& group : groups)
                std::erase_if(group.children, [search](const kxui::TreeNode& page)
                {
                    return !contains_ignoring_case(page.text, search);
                });
            std::erase_if(groups, [](const kxui::TreeNode& group) { return group.children.empty(); });
            return groups;
        }

        // Steps through a fixed range and starts over after the maximum.
        float cycle(float value, float step, float min, float max)
        {
            return value + step > max ? min : value + step;
        }
    }

    DemoUi::DemoUi(kxui::Context& context, kxui::TextureId image, std::filesystem::path layoutPath)
        : mContext(context), mImage(image), mLayoutPath(std::move(layoutPath))
    {
        BuildShell();
        ApplyPanelColors();
        ShowPage("Text", &DemoUi::BuildTextPage);
        // Only a Debug build of kxui has the inspector.
        static_cast<void>(mContext.SetShortcut("Ctrl+Shift+I", [this]
        {
            mContext.SetInspectorVisible(!mContext.IsInspectorVisible());
        }));
        static_cast<void>(mContext.SetShortcut("Ctrl+F", [this]
        {
            if (mContext.Focus(*mSearch))
                mSearch->SelectAll();
        }));
    }

    void DemoUi::BuildShell()
    {
        struct Group
        {
            std::string_view                                       title;
            std::vector<std::pair<std::string_view, PageBuilder>> pages;
        };
        const std::vector<Group> groups{
            {"Basics", {
                {"Text", &DemoUi::BuildTextPage},
                {"Buttons", &DemoUi::BuildButtonsPage},
                {"Images", &DemoUi::BuildImagesPage},
                {"Icons", &DemoUi::BuildIconsPage}
            }},
            {"Input", {
                {"Checkboxes", &DemoUi::BuildCheckboxesPage},
                {"Dropdowns", &DemoUi::BuildDropdownsPage},
                {"Text input", &DemoUi::BuildInputsPage},
                {"Numbers", &DemoUi::BuildSlidersPage},
                {"Colors", &DemoUi::BuildColorsPage}
            }},
            {"Structure", {
                {"Layout", &DemoUi::BuildLayoutPage},
                {"Scrolling", &DemoUi::BuildScrollingPage},
                {"Sections", &DemoUi::BuildSectionsPage},
                {"Trees and lists", &DemoUi::BuildListsPage},
                {"Table", &DemoUi::BuildTablePage},
                {"Properties", &DemoUi::BuildPropertiesPage},
                {"Menus and dialogs", &DemoUi::BuildMenusPage},
                {"Docking", &DemoUi::BuildDockingPage}
            }},
            {"Behavior", {
#ifdef KXUI_DEMO_NODES
                {"Node editor", &DemoUi::BuildNodesPage},
#endif
                {"Drag and drop", &DemoUi::BuildDragDropPage},
#ifdef KXUI_DEMO_GIZMO
                {"Gizmos", &DemoUi::BuildGizmoPage},
#endif
#ifdef KXUI_DEMO_CHARTS
                {"Charts", &DemoUi::BuildChartsPage},
#endif
                {"Dynamic widgets", &DemoUi::BuildDynamicPage},
                {"Animation", &DemoUi::BuildAnimationPage},
                {"Theme", &DemoUi::BuildThemePage},
                {"Custom looks", &DemoUi::BuildLooksPage},
                {"Stats", &DemoUi::BuildStatsPage}
            }}
        };

        std::vector<std::pair<std::string_view, PageBuilder>> pages;
        std::vector<kxui::TreeNode>                           nodes;
        for (const auto& [title, groupPages] : groups)
        {
            // Groups have no page, so their ids lie outside of the page indices.
            kxui::TreeNode node{.id = details::kFirstGroupId + nodes.size(), .text = std::string{title}, .expanded = true};
            for (const auto& page : groupPages)
            {
                node.children.push_back({.id = pages.size(), .text = std::string{page.first}});
                pages.push_back(page);
            }
            nodes.push_back(std::move(node));
        }

        const auto showPage{[this, pages](uint64_t id)
        {
            if (id < pages.size())
                ShowPage(std::string{pages[id].first}, pages[id].second);
        }};

        std::vector<kxui::MenuItem> commands;
        for (const auto& group : nodes)
        {
            commands.push_back({.text = group.text});
            for (const auto& page : group.children)
                commands.back().items.push_back({.text = page.text, .onSelect = [showPage, id = page.id] { showPage(id); }});
        }
        commands.push_back({
            .text = "Search the pages", .onSelect = [this] { mContext.Focus(*mSearch); }, .shortcut = "Ctrl+F"
        });
        static_cast<void>(mContext.SetShortcut("Ctrl+P", [this, commands]
        {
            kxui::open_command_palette(mContext, commands, "Go to a page");
        }));

        kxui::TreeView* tree{};
        auto            treeView{kxui::tree_view(nodes).Bind(tree).Selected(0).OnSelect(showPage)};
        auto            search{kxui::text_input().Bind(mSearch).Placeholder("Search (Ctrl+F)").Width(214.f)};
        search
            .OnChange([tree, nodes](const std::string& text)
            {
                // The page stays open while the search hides its node.
                const auto selected{tree->GetSelected()};
                tree->SetNodes(details::filter_pages(nodes, text));
                tree->SetSelected(selected);
            })
            .OnSubmit([tree, showPage](const std::string&)
            {
                if (tree->GetNodes().empty())
                    return;
                const auto id{tree->GetNodes().front().children.front().id};
                tree->SetSelected(id);
                showPage(id);
            });

        auto sidebar{
            kxui::column()
            .Bind(mSidebar)
            .Padding(12.f)
            .Spacing(8.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::label("kxui demo").FontSize(22.f))
            .Child(std::move(search))
            .Child(kxui::scroll_view(std::move(treeView)).Height(0.f).Grow())
        };

        mContext.SetRoot(kxui::row()
            .Bind(mShell)
            .Padding(12.f)
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(std::move(sidebar))
            .Child(kxui::column()
                .Bind(mPage)
                .Grow()
                .Padding(24.f)
                .Spacing(16.f)
                .AlignItems(kxui::Align::Stretch)
                .Child(kxui::column()
                    .Padding(kxui::Edges::symmetric(details::kFocusMargin, 0.f))
                    .Child(kxui::label("").Bind(mPageTitle).FontSize(28.f)))
                .Child(kxui::scroll_view(kxui::column()).Bind(mPageContent).Height(0.f).Grow()))
            .Build());
    }

    void DemoUi::ShowPage(std::string title, PageBuilder builder)
    {
        mPageTitle->SetText(std::move(title));
        auto page{(this->*builder)()};
        page->SetGrow(1.f);
        page->FadeIn();
        page->SlideIn({24.f, 0.f});
        mPageContent->SetContent(kxui::column()
            .Padding(details::kFocusMargin)
            .AlignItems(kxui::Align::Stretch)
            .Child(std::move(page))
            .Build());
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildTextPage()
    {
        kxui::Label* editable{};
        auto         page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Sizes"))
            .Child(kxui::row()
                .Spacing(16.f)
                .AlignItems(kxui::Align::End)
                .Child(kxui::label("12 px").FontSize(12.f))
                .Child(kxui::label("16 px").FontSize(16.f))
                .Child(kxui::label("24 px").FontSize(24.f))
                .Child(kxui::label("40 px").FontSize(40.f)))
            .Child(details::heading("Colors"))
            .Child(kxui::row()
                .Spacing(16.f)
                .Child(kxui::label("Theme color"))
                .Child(kxui::label("Accent").TextColor(details::kAccent))
                .Child(kxui::label("Success").TextColor(details::kSuccess))
                .Child(kxui::label("Danger").TextColor(details::kDanger)))
            .Child(details::heading("UTF-8 and line breaks"))
            .Child(kxui::label("Română: ăâîșț ĂÂÎȘȚ\nΕλληνικά, Кириллица, 12 € ± 5 %"))
            .Child(details::heading("Wrapping"))
            .Child(kxui::label("Labels wrap at the available width. Make the window narrower to watch this paragraph "
                               "use more lines and push everything below it down."))
            .Child(details::heading("Shortening"))
            .Child(kxui::label("This label stays on a single line. Make the window narrower to watch an ellipsis replace the "
                               "end of it, as in the cells of a table.")
                .Elide())
            .Child(details::heading("Changing text"))
            .Child(kxui::label("This label can change").Bind(editable))
        };

        page.Child(kxui::row()
            .Spacing(8.f)
            .Child(kxui::button("Short").OnClick([editable] { editable->SetText("Short"); }))
            .Child(kxui::button("Long").OnClick([editable]
            {
                editable->SetText("A longer text, and the layout follows");
            })));
        return page.Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildButtonsPage()
    {
        kxui::Label*  counter{};
        kxui::Button* renamed{};
        kxui::Button* oneShot{};

        auto page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::heading("OnClick"))
            .Child(kxui::label(details::describe_clicks(mClickCount)).Bind(counter))
        };

        const auto setCount{[this, counter](int count)
        {
            mClickCount = count;
            counter->SetText(details::describe_clicks(count));
        }};

        page.Child(kxui::row()
            .Spacing(8.f)
            .Child(kxui::button("Click me").OnClick([this, setCount] { setCount(mClickCount + 1); }))
            .Child(kxui::button("Reset").OnClick([setCount] { setCount(0); })));

        auto rename{kxui::button("Rename me").Bind(renamed)};
        rename.OnClick([renamed] { renamed->SetText("Renamed, and resized to fit"); });

        auto once{kxui::button("Works once").Bind(oneShot)};
        once.OnClick([oneShot]
        {
            oneShot->SetText("Handler removed");
            oneShot->SetOnClick({});
        });

        kxui::Row* group{};
        auto       locked{
            kxui::row()
            .Bind(group)
            .Spacing(8.f)
            .AlignItems(kxui::Align::Center)
            .Enabled(false)
            .Child(kxui::button("Save"))
            .Child(kxui::text_input("Some text").Width(140.f))
            .Child(kxui::slider(0.f, 1.f).Value(0.5f).Width(120.f))
        };
        auto lock{kxui::checkbox("Enable the row below")};
        lock.OnChange([group](bool checked) { group->SetEnabled(checked); });

        return page
            .Child(details::heading("Changing a button from its own handler"))
            .Child(kxui::row().Spacing(8.f).Child(std::move(rename)).Child(std::move(once)))
            .Child(details::heading("Style"))
            .Child(kxui::row()
                .Spacing(8.f)
                .AlignItems(kxui::Align::Center)
                .Child(kxui::button("Delete").Icon(kxui::IconId::Trash).Style(details::danger))
                .Child(kxui::button("Large").Style([](kxui::Theme& theme)
                {
                    theme.fontSize = 22.f;
                    theme.buttonRadius = 20.f;
                    theme.buttonPadding = kxui::Edges::symmetric(28.f, 10.f);
                })))
            .Child(details::heading("Disabled"))
            .Child(std::move(lock))
            .Child(std::move(locked))
            .Child(details::heading("States"))
            .Child(details::hint("Hover and press a button to see its colors.\n"
                                 "Release outside of it to cancel the click.\n"
                                 "Press Tab or Shift+Tab to move the focus ring, then Enter or Space to click."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildCheckboxesPage()
    {
        kxui::Label*                 state{};
        std::vector<kxui::Checkbox*> toppings;

        auto stateLabel{kxui::label("Notifications are on").Bind(state)};
        auto list{kxui::column().Spacing(8.f)};
        for (const auto* name : {"Cheese", "Mushrooms", "Olives"})
            list.Child(kxui::checkbox(name).Bind(toppings.emplace_back()));

        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("OnChange"))
            .Child(kxui::checkbox("Notifications").Checked().OnChange([state](bool checked)
            {
                state->SetText(checked ? "Notifications are on" : "Notifications are off");
            }))
            .Child(std::move(stateLabel))
            .Child(details::heading("Controlling others"))
            .Child(kxui::checkbox("Everything").OnChange([toppings](bool checked)
            {
                for (auto* topping : toppings)
                    topping->SetChecked(checked);
            }))
            .Child(kxui::column().Padding({24.f, 0.f, 0.f, 0.f}).Child(std::move(list)))
            .Child(details::heading("Radio buttons"))
            .Child(kxui::radio_group({"Small", "Medium", "Large"}).Selected(1))
            .Child(details::heading("Connected to the theme"))
            .Child(kxui::checkbox("Animate controls")
                .Checked(mContext.GetTheme().interactionDuration > 0.f)
                .OnChange([this](bool checked)
                {
                    auto theme{mContext.GetTheme()};
                    theme.interactionDuration = checked ? kxui::Theme{}.interactionDuration : 0.f;
                    ApplyTheme(theme);
                }))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildDropdownsPage()
    {
        std::vector<std::string> numbers;
        for (int i{1}; i <= 40; ++i)
            numbers.push_back(std::format("Option {}", i));

        kxui::Label* order{};
        auto         orderLabel{kxui::label("Nothing ordered yet").Bind(order)};

        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("OnChange"))
            .Child(kxui::dropdown({"Coffee", "Tea", "Hot chocolate"})
                .Placeholder("Choose a drink")
                .OnChange([order](size_t index)
                {
                    constexpr std::string_view drinks[]{"Coffee", "Tea", "Hot chocolate"};
                    order->SetText(std::format("{}, coming right up", drinks[index]));
                }))
            .Child(std::move(orderLabel))
            .Child(details::heading("Many options"))
            .Child(kxui::dropdown(std::move(numbers)).Selected(24).Width(200.f))
            .Child(details::heading("Search"))
            .Child(kxui::dropdown({"Argentina", "Brazil", "Canada", "Denmark", "Egypt", "France", "Germany", "Hungary", "India",
                                   "Japan", "Kenya", "Mexico", "New Zealand", "Norway", "Peru", "Poland", "Portugal",
                                   "România", "South Africa", "South Korea", "Spain", "Sweden", "Türkiye", "Vietnam"})
                .Placeholder("Choose a country").Searchable().Width(200.f))
            .Child(details::heading("Connected to the theme"))
            .Child(kxui::dropdown({"Dark", "Light"}).Selected(mLightTheme ? 1 : 0).OnChange([this](size_t index)
            {
                mLightTheme = index == 1;
                ApplyTheme(mLightTheme ? details::make_light_theme() : kxui::Theme{});
            }))
            .Child(details::hint("Enter opens the list, the arrows move through it and Escape closes it. The arrows also "
                                 "change a closed dropdown."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildInputsPage()
    {
        kxui::Label*     greeting{};
        kxui::Label*     length{};
        kxui::Label*     submitted{};
        kxui::TextInput* message{};
        kxui::TextInput* pin{};

        auto greetingLabel{kxui::label("Hello, stranger!").Bind(greeting)};
        auto lengthLabel{details::hint("0 bytes").Bind(length)};
        auto submittedLabel{kxui::label("Nothing sent yet").Bind(submitted)};
        auto messageInput{kxui::text_input().Bind(message).Placeholder("Type and press Enter").Width(320.f)};

        const auto send{[submitted, message](const std::string& text)
        {
            submitted->SetText(text.empty() ? "Nothing to send" : std::format("Sent: {}", text));
            message->SetText({});
        }};
        messageInput.OnSubmit(send);

        auto pinInput{
            kxui::text_input()
            .Bind(pin)
            .Placeholder("PIN with 4 digits")
            .MaxLength(4)
            .Filter([](char32_t character) { return character >= U'0' && character <= U'9'; })
        };
        pinInput.OnChange([pin](const std::string& text)
        {
            pin->SetError(text.empty() || text.size() == 4 ? "" : std::format("{} more to go", 4 - text.size()));
        });

        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("OnChange"))
            .Child(kxui::text_input().Placeholder("Your name").OnChange([greeting, length](const std::string& text)
            {
                greeting->SetText(std::format("Hello, {}!", text.empty() ? "stranger" : text));
                length->SetText(std::format("{} bytes", text.size()));
            }))
            .Child(std::move(greetingLabel))
            .Child(std::move(lengthLabel))
            .Child(details::heading("OnSubmit"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(std::move(messageInput))
                .Child(kxui::button("Send").OnClick([send, message] { send(std::string{message->GetText()}); })))
            .Child(std::move(submittedLabel))
            .Child(details::heading("Long text scrolls"))
            .Child(kxui::text_input("This text is longer than the field, so it scrolls to keep the caret visible")
                .Width(320.f))
            .Child(details::heading("Passwords, limits and errors"))
            .Child(kxui::text_input("secret").Password())
            .Child(std::move(pinInput))
            .Child(kxui::text_input("Copy me").ReadOnly())
            .Child(details::heading("Several lines"))
            .Child(kxui::text_area("A text area wraps its text.\n\nPress Enter for a new line.").Size({420.f, 120.f}))
            .Child(kxui::text_area("").Placeholder("At most 100 characters").MaxLength(100).Size({420.f, 60.f}))
            .Child(details::hint("Double click selects a word. Ctrl+Z and Ctrl+Y undo and redo, and Ctrl with the arrows moves "
                                 "by whole words."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildSlidersPage()
    {
        const auto labeled{[](kxui::SliderBuilder slider, float initial, auto describe)
        {
            kxui::Label* value{};
            auto         label{kxui::label(describe(initial)).Bind(value)};
            slider.Value(initial).OnChange([value, describe](float current) { value->SetText(describe(current)); });
            return kxui::row()
                .Spacing(16.f)
                .AlignItems(kxui::Align::Center)
                .Child(std::move(slider))
                .Child(std::move(label));
        }};

        kxui::ProgressBar* progress{};
        auto               progressBar{kxui::progress_bar(0.4f).Bind(progress)};
        auto               progressButtons{
            kxui::row()
            .Spacing(8.f)
            .Child(kxui::button("Less").OnClick([progress] { progress->SetValue(progress->GetValue() - 0.2f); }))
            .Child(kxui::button("More").OnClick([progress] { progress->SetValue(progress->GetValue() + 0.2f); }))
        };

        kxui::Label* preview{};
        auto         sample{kxui::label("Resize me").FontSize(24.f).Bind(preview)};

        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Continuous"))
            .Child(labeled(kxui::slider(0.f, 1.f), 0.5f, [](float value) { return std::format("{:.3f}", value); }))
            .Child(details::heading("Steps of 5"))
            .Child(labeled(kxui::slider(-50.f, 50.f).Step(5.f), 0.f, [](float value) { return std::format("{:.0f}", value); }))
            .Child(details::heading("Wide"))
            .Child(labeled(kxui::slider(0.f, 100.f).Width(420.f), 25.f, [](float value) { return std::format("{:.0f} %", value); }))
            .Child(details::heading("Number inputs"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::number_input(1.5f).Step(0.1f).Tooltip("Drag sideways, or click to type"))
                .Child(kxui::number_input(50.f).Range(0.f, 100.f).Step(1.f).Decimals(0).Tooltip("From 0 to 100")))
            .Child(details::heading("Live font size"))
            .Child(kxui::slider(12.f, 64.f).Step(1.f).Value(24.f).OnChange([preview](float size) { preview->SetFontSize(size); }))
            .Child(std::move(sample))
            .Child(details::heading("Progress"))
            .Child(std::move(progressBar))
            .Child(std::move(progressButtons))
            .Child(details::hint("The arrow keys, Home and End move a focused slider."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildColorsPage()
    {
        const auto describe{[](kxui::Color color)
        {
            return std::format("#{:02X}{:02X}{:02X}\nRGB {}, {}, {}", color.r, color.g, color.b, color.r, color.g, color.b);
        }};

        kxui::Column* swatch{};
        kxui::Label*  code{};
        auto          info{
            kxui::column()
            .Spacing(12.f)
            .Child(kxui::column().Bind(swatch).Padding(48.f).Background(mPickedColor, 8.f))
            .Child(kxui::label(describe(mPickedColor)).Bind(code))
            .Child(kxui::button("Use as accent color").OnClick([this]
            {
                auto theme{mContext.GetTheme()};
                theme.accent = mPickedColor;
                theme.focusRing = mPickedColor;
                ApplyTheme(theme);
            }))
            .Child(kxui::slider(0.f, 1.f).Value(0.6f).Width(160.f))
        };

        return kxui::column()
            .Spacing(16.f)
            .Child(details::hint("Drag in the field or the bar. With the keyboard, use the arrows, and Shift for the hue."))
            .Child(kxui::row()
                .Spacing(24.f)
                .Child(kxui::color_edit(mPickedColor)
                    .Alpha()
                    .MinWidth(340.f)
                    .OnChange([this, swatch, code, describe](kxui::Color color)
                    {
                        mPickedColor = color;
                        swatch->SetBackground(color, 8.f);
                        code->SetText(describe(color));
                    }))
                .Child(std::move(info)))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildImagesPage()
    {
        constexpr kxui::Vec2 size{static_cast<float>(kImageWidth), static_cast<float>(kImageHeight)};

        kxui::Image* picture{};
        auto         resizable{kxui::image(mImage, size).Bind(picture)};
        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Tint"))
            .Child(kxui::row()
                .Spacing(12.f)
                .Child(kxui::image(mImage, size * 0.75f))
                .Child(kxui::image(mImage, size * 0.75f).Tint({255, 150, 150}))
                .Child(kxui::image(mImage, size * 0.75f).Tint({255, 255, 255, 110})))
            .Child(details::heading("Corners and shadow"))
            .Child(kxui::row()
                .Spacing(24.f)
                .Child(kxui::image(mImage, size * 0.75f).Radius(16.f))
                .Child(kxui::image(mImage, size * 0.75f).Radius({40.f, 0.f, 40.f, 0.f}))
                .Child(kxui::column()
                    .Background({92, 140, 245}, 16.f)
                    .DropShadow({.blur = 20.f, .offset = {0.f, 6.f}})
                    .Child(kxui::image(mImage, size * 0.75f).Radius(16.f))))
            .Child(details::heading("Size and opacity"))
            .Child(kxui::row()
                .Spacing(16.f)
                .Child(kxui::slider(0.25f, 2.f).Value(1.f).OnChange([picture, size](float scale)
                {
                    picture->SetSize(size * scale);
                }))
                .Child(kxui::slider(0.f, 1.f).Value(1.f).OnChange([picture](float opacity) { picture->SetOpacity(opacity); })))
            .Child(std::move(resizable))
            .Build();
    }

    std::vector<uint8_t> DemoUi::make_image_pixels()
    {
        constexpr kxui::Color skyTop{52, 58, 132};
        constexpr kxui::Color skyBottom{250, 150, 110};
        constexpr kxui::Color sun{255, 226, 150};
        constexpr kxui::Color hills{38, 44, 78};

        std::vector<uint8_t> pixels;
        pixels.reserve(size_t{kImageWidth} * kImageHeight * 4);
        for (uint32_t y{}; y < kImageHeight; ++y)
            for (uint32_t x{}; x < kImageWidth; ++x)
            {
                const auto  px{static_cast<float>(x)};
                const auto  py{static_cast<float>(y)};
                const float sunDistance{std::hypot(px - 130.f, py - 72.f)};
                const float hillTop{96.f + 12.f * std::sin(px * 0.045f) + 5.f * std::sin(px * 0.11f)};

                auto color{kxui::mix(skyTop, skyBottom, py / static_cast<float>(kImageHeight))};
                color = kxui::mix(color, sun, std::clamp(24.f - sunDistance, 0.f, 1.f));
                color = kxui::mix(color, hills, std::clamp(py - hillTop, 0.f, 1.f));
                pixels.insert(pixels.end(), {color.r, color.g, color.b, color.a});
            }
        return pixels;
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildScrollingPage()
    {
        kxui::Label*      clicked{};
        kxui::ScrollView* view{};

        auto clickedLabel{kxui::label("Nothing clicked yet").Bind(clicked)};
        auto items{kxui::column().Padding(12.f).Spacing(8.f).AlignItems(kxui::Align::Stretch)};
        for (int i{1}; i <= 50; ++i)
            items.Child(kxui::button(std::format("Item {}", i)).OnClick([clicked, i]
            {
                clicked->SetText(std::format("Clicked item {}", i));
            }));

        auto wide{kxui::row().Padding(4.f).Spacing(8.f)};
        for (int i{1}; i <= 20; ++i)
            wide.Child(kxui::button(std::format("Column {}", i)));

        auto list{
            kxui::column()
            .Background({details::kAccent.r, details::kAccent.g, details::kAccent.b, 32}, 8.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::scroll_view(std::move(items)).Bind(view).Height(300.f))
        };
        constexpr kxui::Transition glide{.duration = 0.6f, .easing = kxui::Easing::EaseInOut};
        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::hint("Use the wheel, drag the bar, or press Tab until the focus leaves the visible part."))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("To the top").OnClick([view, glide] { view->ScrollTo(0.f, glide); }))
                .Child(kxui::button("To the end").OnClick([view, glide] { view->ScrollTo(view->GetMaxScroll(), glide); })))
            .Child(std::move(list))
            .Child(std::move(clickedLabel))
            .Child(details::hint("Sideways with Shift and the wheel, or with a touchpad."))
            .Child(kxui::scroll_view(std::move(wide)).MaxHeight(120.f).Horizontal())
            .Child(details::hint("At the end of the list, the wheel scrolls the page if the window is too small for it."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildLayoutPage()
    {
        auto& options{mLayoutOptions};

        auto tiles{kxui::tile_grid(120.f).Spacing(8.f)};
        for (int i{1}; i <= 8; ++i)
            tiles.Child(kxui::column()
                .Padding(10.f)
                .Background({details::kAccent.r, details::kAccent.g, details::kAccent.b, 40}, 6.f)
                .Child(kxui::label(std::format("Tile {}", i))));

        auto page{
            kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::hint("Click an option to step through its values."))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(BuildLayoutOption([&options] { return options.vertical ? "Column" : "Row"; },
                                         [this, &options]
                                         {
                                             options.vertical = !options.vertical;
                                             BuildLayoutPreview();
                                         }))
                .Child(BuildLayoutOption([&options] { return std::format("Align: {}", details::to_string(options.align)); },
                                         [&options]
                                         {
                                             options.align = static_cast<kxui::Align>((std::to_underlying(options.align) + 1) % 4);
                                         }))
                .Child(BuildLayoutOption([&options] { return std::format("Justify: {}", details::to_string(options.justify)); },
                                         [&options]
                                         {
                                             options.justify = static_cast<kxui::Justify>((std::to_underlying(options.justify) + 1) % 3);
                                         })))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(BuildLayoutOption([&options] { return std::format("Spacing: {}", options.spacing); },
                                         [&options] { options.spacing = details::cycle(options.spacing, 8.f, 0.f, 32.f); }))
                .Child(BuildLayoutOption([&options] { return std::format("Padding: {}", options.padding); },
                                         [&options] { options.padding = details::cycle(options.padding, 12.f, 0.f, 36.f); }))
                .Child(BuildLayoutOption([&options] { return std::format("Middle grows: {}", options.grow ? "yes" : "no"); },
                                         [&options] { options.grow = !options.grow; })))
            .Child(kxui::column().Bind(mLayoutPreview).Grow().AlignItems(kxui::Align::Stretch))
            .Child(details::heading("Grid"))
            .Child(kxui::grid({0.f, 1.f, 0.f, 1.f})
                .Spacing({12.f, 8.f})
                .Child(kxui::label("Name"))
                .Child(kxui::text_input("Player"))
                .Child(kxui::label("Tag"))
                .Child(kxui::text_input("Hero"))
                .Child(kxui::label("Speed"))
                .Child(kxui::number_input(4.f))
                .Child(kxui::label("Jump height"))
                .Child(kxui::number_input(1.5f)))
            .Child(details::hint("Tiles use as many columns as fit. Resize the window."))
            .Child(std::move(tiles))
        };

        BuildLayoutPreview();
        return page.Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildLayoutOption(std::function<std::string()> describe,
                                                            std::function<void()> change)
    {
        kxui::Button* option{};
        auto          builder{kxui::button(describe()).Bind(option)};
        builder.OnClick([this, option, describe = std::move(describe), change = std::move(change)]
        {
            change();
            option->SetText(describe());
            ApplyLayoutOptions();
        });
        return builder.Build();
    }

    void DemoUi::BuildLayoutPreview()
    {
        const auto fill{[this](auto layout)
        {
            auto preview{
                layout
                .Grow()
                .LayoutTransition({.duration = 0.3f, .easing = kxui::Easing::EaseInOut})
                .Background({details::kAccent.r, details::kAccent.g, details::kAccent.b, 48}, 8.f)
                .Child(kxui::button("One"))
                .Child(kxui::button("Two").Bind(mPreviewMiddle))
                .Child(kxui::label("Three").FontSize(28.f))
                .Build()
            };
            mPreviewContent = preview.get();
            return preview;
        }};

        mLayoutPreview->Clear();
        if (mLayoutOptions.vertical)
            mLayoutPreview->AddChild(fill(kxui::column()));
        else
            mLayoutPreview->AddChild(fill(kxui::row()));
        ApplyLayoutOptions();
    }

    void DemoUi::ApplyLayoutOptions()
    {
        mPreviewContent->SetPadding(kxui::Edges::all(mLayoutOptions.padding));
        mPreviewContent->SetSpacing(mLayoutOptions.spacing);
        mPreviewContent->SetAlign(mLayoutOptions.align);
        mPreviewContent->SetJustify(mLayoutOptions.justify);
        mPreviewMiddle->SetGrow(mLayoutOptions.grow ? 1.f : 0.f);
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildDynamicPage()
    {
        auto page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::hint("Widgets can be added and removed at any time, even from their own handler."))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Add").OnClick([this] { AddDynamicItem(); }))
                .Child(kxui::button("Remove last").OnClick([this]
                {
                    if (const auto items{mDynamicItems->GetChildren()}; !items.empty())
                        mDynamicItems->RemoveChild(*items.back(), {});
                    RefreshDynamicCount();
                }))
                .Child(kxui::button("Clear").OnClick([this]
                {
                    mDynamicItems->Clear();
                    RefreshDynamicCount();
                })))
            .Child(kxui::label("").Bind(mDynamicCount))
            .Child(kxui::row().Bind(mDynamicItems).Spacing(8.f).LayoutTransition())
            .Child(details::hint("Click a numbered item to make it remove itself."))
        };

        mNextItem = 1;
        for (int i{}; i < 3; ++i)
            AddDynamicItem();
        return page.Build();
    }

    void DemoUi::AddDynamicItem()
    {
        if (mDynamicItems->GetChildren().size() >= details::kMaxDynamicItems)
            return;

        kxui::Button* item{};
        auto          builder{kxui::button(std::format("#{}", mNextItem++)).Bind(item).FadeIn().SlideIn({0.f, 16.f})};
        builder.OnClick([this, item]
        {
            mDynamicItems->RemoveChild(*item, {});
            RefreshDynamicCount();
        });
        mDynamicItems->AddChild(builder.Build());
        RefreshDynamicCount();
    }

    void DemoUi::RefreshDynamicCount()
    {
        // Removed items stay around until they have faded out.
        const auto count{
            std::ranges::count_if(mDynamicItems->GetChildren(), [](const auto& item) { return item->IsReachable(); })
        };
        mDynamicCount->SetText(std::format("{} of {} items", count, details::kMaxDynamicItems));
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildAnimationPage()
    {
        constexpr std::pair<std::string_view, kxui::Easing> easings[]{
            {"Linear", kxui::Easing::Linear},
            {"EaseIn", kxui::Easing::EaseIn},
            {"EaseOut", kxui::Easing::EaseOut},
            {"EaseInOut", kxui::Easing::EaseInOut}
        };
        std::vector<std::pair<kxui::Label*, kxui::Easing>> runners;
        std::vector<kxui::Label*>                          words;
        kxui::Label*                                       ghost{};

        auto track{kxui::column().Spacing(4.f)};
        for (const auto& [name, easing] : easings)
            track.Child(kxui::label(std::string{name}).Bind(runners.emplace_back(nullptr, easing).first));

        auto sentence{kxui::row().Spacing(8.f)};
        for (const std::string_view word : {"Every", "word", "has", "its", "own", "delay"})
            sentence.Child(kxui::label(std::string{word}).FontSize(20.f).Bind(words.emplace_back()));

        const auto race{[runners](float distance)
        {
            return [runners, distance]
            {
                for (const auto& [label, easing] : runners)
                    label->SetOffset({distance, 0.f}, {.duration = 1.f, .easing = easing});
            };
        }};
        const auto fade{[&ghost](float opacity)
        {
            return [label = ghost, opacity] { label->SetOpacity(opacity, {.duration = 0.5f}); };
        }};
        const auto play{[words]
        {
            for (float delay{}; auto* word : words)
            {
                word->FadeIn({.duration = 0.4f, .delay = delay});
                word->SlideIn({0.f, 20.f}, {.duration = 0.4f, .delay = delay});
                delay += 0.08f;
            }
        }};
        play();

        auto faded{kxui::label("Now you see me").Bind(ghost)};
        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Easing"))
            .Child(std::move(track))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Go right").OnClick(race(400.f)))
                .Child(kxui::button("Go back").OnClick(race(0.f))))
            .Child(details::heading("Opacity"))
            .Child(std::move(faded))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Fade out").OnClick(fade(0.f)))
                .Child(kxui::button("Fade in").OnClick(fade(1.f))))
            .Child(details::heading("Delay"))
            .Child(std::move(sentence))
            .Child(kxui::button("Replay").OnClick(play))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildThemePage()
    {
        const auto edit{[this](auto change)
        {
            return [this, change]
            {
                auto theme{mContext.GetTheme()};
                change(theme);
                ApplyTheme(theme);
            };
        }};
        const auto usePreset{[this](bool light)
        {
            return [this, light]
            {
                mLightTheme = light;
                ApplyTheme(light ? details::make_light_theme() : kxui::Theme{});
            };
        }};

        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Presets"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Dark").OnClick(usePreset(false)))
                .Child(kxui::button("Light").OnClick(usePreset(true))))
            .Child(details::heading("Font size"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Smaller").OnClick(edit([](kxui::Theme& theme)
                {
                    theme.fontSize = std::max(12.f, theme.fontSize - 1.f);
                })))
                .Child(kxui::button("Larger").OnClick(edit([](kxui::Theme& theme)
                {
                    theme.fontSize = std::min(20.f, theme.fontSize + 1.f);
                }))))
            .Child(details::heading("Button shape"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Square").OnClick(edit([](kxui::Theme& theme) { theme.buttonRadius = 0.f; })))
                .Child(kxui::button("Rounded").OnClick(edit([](kxui::Theme& theme) { theme.buttonRadius = 6.f; })))
                .Child(kxui::button("Pill").OnClick(edit([](kxui::Theme& theme) { theme.buttonRadius = 100.f; }))))
            .Child(details::heading("Control shape"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Default").OnClick(edit([](kxui::Theme& theme) { details::use_controls_of(theme, {}); })))
                .Child(kxui::button("Square").OnClick(edit([](kxui::Theme& theme)
                {
                    details::use_controls_of(theme, details::make_square_controls());
                })))
                .Child(kxui::button("Large").OnClick(edit([](kxui::Theme& theme)
                {
                    details::use_controls_of(theme, details::make_large_controls());
                }))))
            .Child(kxui::row()
                .Spacing(24.f)
                .Child(kxui::checkbox("Checkbox").Checked())
                .Child(kxui::radio_group({"First", "Second"}).Selected(0))
                .Child(kxui::column()
                    .Spacing(12.f)
                    .Child(kxui::slider(0.f, 1.f).Value(0.6f))
                    .Child(kxui::progress_bar(0.6f))))
            .Child(details::heading("Focus ring"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Thin").OnClick(edit([](kxui::Theme& theme) { theme.focusRingWidth = 1.f; })))
                .Child(kxui::button("Thick").OnClick(edit([](kxui::Theme& theme) { theme.focusRingWidth = 4.f; }))))
            .Child(details::heading("Button animation"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Off").OnClick(edit([](kxui::Theme& theme) { theme.interactionDuration = 0.f; })))
                .Child(kxui::button("Normal").OnClick(edit([](kxui::Theme& theme) { theme.interactionDuration = 0.12f; })))
                .Child(kxui::button("Slow").OnClick(edit([](kxui::Theme& theme) { theme.interactionDuration = 0.6f; }))))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildLooksPage()
    {
        kxui::ProgressBar* progress{};
        auto               bar{kxui::progress_bar(0.4f).Bind(progress).Width(280.f).Paint(details::paint_segments)};
        bar.Style([](kxui::Theme& theme) { theme.progressBar.height = 14.f; });

        return kxui::column()
            .Spacing(16.f)
            .Child(details::hint("Only the drawing is replaced. Clicks, keys, focus and animations work as before."))
            .Child(details::heading("Buttons"))
            .Child(kxui::row()
                .Spacing(16.f)
                .Child(kxui::button("Play").Icon(kxui::IconId::Play).Paint(details::paint_glowing_button))
                .Child(kxui::button("Stop").Paint(details::paint_glowing_button))
                .Child(kxui::button("Disabled").Paint(details::paint_glowing_button).Enabled(false)))
            .Child(details::heading("Checkboxes as switches"))
            .Child(kxui::column()
                .Spacing(8.f)
                .Style([](kxui::Theme& theme)
                {
                    theme.checkbox.size = 24.f;
                    theme.checkbox.textGap = 36.f;
                })
                .Child(kxui::checkbox("Shadows").Checked().Paint(details::paint_switch))
                .Child(kxui::checkbox("Reflections").Paint(details::paint_switch)))
            .Child(details::heading("Radio buttons as cards"))
            .Child(kxui::radio_group({"Low quality", "High quality"})
                .Selected(1)
                .AlignItems(kxui::Align::Stretch)
                .MinWidth(200.f)
                .Paint(details::paint_card)
                .Style([](kxui::Theme& theme)
                {
                    theme.radio.size = 40.f;
                    theme.radio.textGap = -24.f;
                }))
            .Child(details::heading("Slider with marks, progress in segments"))
            .Child(kxui::slider(0.f, 1.f).Value(0.4f).Width(280.f).Paint(details::paint_marked_slider)
                .OnChange([progress](float value) { progress->SetValue(value, kxui::kInstant); }))
            .Child(std::move(bar))
            .Child(details::heading("Dropdown and text fields"))
            .Child(kxui::row()
                .Spacing(16.f)
                .Child(kxui::dropdown({"Forward", "Deferred", "Path tracing"}).Selected(1).Width(150.f)
                    .Paint(details::paint_pill_dropdown)
                    .PaintOption(details::paint_marked_option))
                .Child(kxui::text_input().Placeholder("Name").Width(150.f)
                    .Paint(details::paint_underlined<kxui::TextInputState>))
                .Child(kxui::number_input(1.f).Paint(details::paint_underlined<kxui::TextInputState>)))
            .Child(kxui::text_area("Several lines, with the same line below.").Size({320.f, 60.f})
                .Paint(details::paint_underlined<kxui::TextAreaState>))
            .Child(details::heading("Tabs as pills"))
            .Child(kxui::tabs()
                .Paint(details::paint_pill_tab)
                .Tab("Scene", kxui::label("The titles are drawn by the application."))
                .Tab("Assets", kxui::label("The contents are widgets as usual."))
                .Tab("Console", kxui::label("Nothing to report.")))
            .Child(details::heading("Table rows as cards"))
            .Child(kxui::table({
                    {.title = "Row", .width = 90.f, .less = std::less<size_t>{}},
                    {.title = "Square", .width = 90.f, .align = kxui::Align::End},
                    {.title = "", .grow = 1.f}
                }, 40, [](size_t row, size_t column)
                {
                    return column == 0 ? std::format("Row {}", row) : column == 1 ? std::to_string(row * row) : std::string{};
                })
                .Height(190.f)
                .RowHeight(32.f)
                .SelectedRows({1})
                .PaintRow(details::paint_row_card)
                .PaintTitle(details::paint_quiet_title)
                .Style([](kxui::Theme& theme)
                {
                    theme.table.header = kxui::Color{0, 0, 0, 0};
                    theme.table.cellPadding = 14.f;
                    theme.table.titlePadding.left = 14.f;
                    theme.table.titlePadding.right = 14.f;
                }))
            .Build();
    }

    void DemoUi::ApplyTheme(const kxui::Theme& theme)
    {
        mContext.SetTheme(theme);
        ApplyPanelColors();
    }

    void DemoUi::ApplyPanelColors()
    {
        const auto& panels{mLightTheme ? details::kLightPanels : details::kDarkPanels};
        mShell->SetBackground(panels.shell);
        mSidebar->SetBackground(panels.sidebar, 10.f);
        mPage->SetBackground(panels.page, 10.f);
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildStatsPage()
    {
        auto page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::hint("Values of the last painted frame. Nothing is repainted while the UI is idle."))
            .Child(kxui::label("").Bind(mStats))
            .Child(kxui::button("Refresh").OnClick([this] { RefreshStats(); }))
            .Child(details::hint("In a Debug build, Ctrl+Shift+I shows the inspector with the tree of all widgets."))
        };
        RefreshStats();
        return page.Build();
    }

    void DemoUi::RefreshStats()
    {
        const auto& drawData{mContext.GetDrawData()};
        const auto& font{drawData.fontTexture};
        mStats->SetText(std::format("Painted frames: {}\nVertices: {}\nIndices: {}\nDraw commands: {}\n"
                                    "Font atlas: {} x {}\nDisplay size: {:.0f} x {:.0f}\nScale: {:.2f}",
                                    drawData.version, drawData.vertices.size(), drawData.indices.size(),
                                    drawData.commands.size(), font.width, font.height,
                                    drawData.displaySize.x, drawData.displaySize.y, drawData.scale));
    }
}
