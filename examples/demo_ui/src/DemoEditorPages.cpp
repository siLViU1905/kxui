#include "DemoUi.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo
{
    namespace details
    {
        constexpr kxui::Color kAccent{92, 140, 245};
        constexpr kxui::Color kMuted{128, 136, 156};

        // Types of the payloads on the drag and drop page.
        constexpr std::string_view kColorType{"color"};
        constexpr std::string_view kNodeType{"node"};

        kxui::LabelBuilder section(std::string text)
        {
            return kxui::label(std::move(text)).FontSize(18.f).TextColor(kAccent);
        }

        kxui::LabelBuilder note(std::string text)
        {
            return kxui::label(std::move(text)).FontSize(14.f).TextColor(kMuted);
        }

        std::vector<kxui::TreeNode> make_scene()
        {
            using kxui::IconId;
            return {
                {
                    .id = 1, .text = "Scene", .children = {
                        {.id = 2, .text = "Camera", .icon = IconId::Play},
                        {
                            .id = 3, .text = "Environment", .children = {
                                {.id = 4, .text = "Sun", .icon = IconId::File},
                                {.id = 5, .text = "Terrain", .icon = IconId::File}
                            },
                            .icon = IconId::Folder
                        },
                        {.id = 6, .text = "Player", .icon = IconId::File}
                    },
                    .icon = IconId::Folder, .expanded = true
                }
            };
        }

        kxui::TreeNode* find_node(std::vector<kxui::TreeNode>& nodes, uint64_t id)
        {
            for (auto& node : nodes)
            {
                if (node.id == id)
                    return &node;
                if (auto* found{find_node(node.children, id)})
                    return found;
            }
            return nullptr;
        }

        // Removes a node together with its children and returns it.
        kxui::TreeNode take_node(std::vector<kxui::TreeNode>& nodes, uint64_t id)
        {
            for (auto node{nodes.begin()}; node != nodes.end(); ++node)
            {
                if (node->id == id)
                {
                    auto taken{std::move(*node)};
                    nodes.erase(node);
                    return taken;
                }
                if (find_node(node->children, id))
                    return take_node(node->children, id);
            }
            return {};
        }

        // Inserts a node where it was dropped and returns the name of the place.
        std::string insert_node(std::vector<kxui::TreeNode>& nodes, const kxui::NodeDrop& drop, kxui::TreeNode node)
        {
            if (!drop.id)
            {
                nodes.push_back(std::move(node));
                return "the top level";
            }
            if (drop.placement == kxui::NodePlacement::Inside)
            {
                auto* parent{find_node(nodes, *drop.id)};
                parent->children.push_back(std::move(node));
                parent->expanded = true;
                return parent->text;
            }

            const auto sibling{std::ranges::find(nodes, *drop.id, &kxui::TreeNode::id)};
            if (sibling == nodes.end())
            {
                for (auto& parent : nodes)
                    if (find_node(parent.children, *drop.id))
                        return insert_node(parent.children, drop, std::move(node));
                return {};
            }
            const bool before{drop.placement == kxui::NodePlacement::Before};
            auto       place{std::format("the place {} {}", before ? "before" : "after", sibling->text)};
            nodes.insert(before ? sibling : sibling + 1, std::move(node));
            return place;
        }

        std::string read_text(const std::filesystem::path& path)
        {
            std::ifstream file{path};
            return {std::istreambuf_iterator<char>{file}, {}};
        }

        struct Asset
        {
            std::string      name;
            std::string_view type;
            size_t           kilobytes{};
            bool             loaded{};
        };

        std::vector<Asset> make_assets(size_t count)
        {
            constexpr std::string_view names[]{"Castle", "Forest", "River", "Bridge", "Tower", "Cave", "Village"};
            constexpr std::string_view types[]{"Texture", "Mesh", "Sound", "Material"};

            std::vector<Asset> assets;
            for (size_t i{}; i < count; ++i)
                assets.push_back({std::format("{} {}", names[i * 5 % std::size(names)], i + 1), types[i * 7 % std::size(types)],
                                  i * 7919 % 4096 + 1, i % 3 == 0});
            return assets;
        }

        auto make_transform_row(std::string_view name, float value)
        {
            auto fields{kxui::row().Spacing(6.f).AlignItems(kxui::Align::Center)};
            fields.Child(kxui::column().MinWidth(64.f).Child(kxui::label(std::string{name})));
            for (const std::string_view axis : {"X", "Y", "Z"})
                fields.Child(kxui::number_input(value).Step(0.05f).Width(68.f).Tooltip(std::format("{} {}", name, axis)));
            return fields;
        }
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildPropertiesPage()
    {
        struct Light
        {
            std::string          name{"Lamp"};
            bool                 enabled{true};
            size_t               kind{};
            float                intensity{3.5f};
            kxui::Color          color{255, 214, 170};
            bool                 shadows{true};
            float                softness{0.25f};
            std::array<float, 3> position{1.f, 2.5f, -4.f};
            std::array<float, 3> rotation{};
        };

        const auto          light{std::make_shared<Light>()};
        kxui::PropertyGrid* grid{};
        auto                properties{
            kxui::property_grid()
            .Bind(grid)
            .Text("Name", kxui::make_property_value(light->name))
            .Switch("Enabled", kxui::make_property_value(light->enabled, true))
            .Category("Transform")
            .Vector("Position", kxui::make_property_value(light->position, std::array{0.f, 0.f, 0.f}))
            .Vector("Rotation", kxui::make_property_value(light->rotation, std::array{0.f, 0.f, 0.f}), {.step = 1.f, .decimals = 0})
            .Category("Light")
            .Choice("Kind", {"Point", "Spot", "Directional"}, kxui::make_property_value(light->kind, 0))
            .Number("Intensity", kxui::make_property_value(light->intensity, 1.f), {.min = 0.f, .max = 10.f, .step = 0.05f})
            .Color("Color", kxui::make_property_value(light->color, kxui::Color{255, 255, 255}))
            .Category("Shadows", false)
            .Switch("Casts shadows", kxui::make_property_value(light->shadows, true))
            .Number("Softness of the edges", kxui::make_property_value(light->softness, 0.25f), {.min = 0.f, .max = 1.f, .step = 0.01f})
        };

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::note("Drag the edge of the names to resize them. The arrow next to a value goes back to the default."))
            .Child(kxui::text_input().Placeholder("Search the properties").OnChange([grid](const std::string& text)
            {
                grid->SetFilter(text);
            }))
            .Child(std::move(properties))
            .Child(kxui::row()
                .Child(kxui::button("Move the light").OnClick([light, grid]
                {
                    light->position[0] += 1.f;
                    grid->Refresh();
                })))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildMenusPage()
    {
        kxui::Label* status{};
        auto         statusLabel{kxui::label("Nothing selected yet").Bind(status)};
        const auto   report{[status](std::string text)
        {
            return [status, text = std::move(text)] { status->SetText("Selected: " + text); };
        }};

        const std::vector<kxui::MenuItem> recent{
            {.text = "castle.scene", .onSelect = report("castle.scene")},
            {.text = "forest.scene", .onSelect = report("forest.scene")},
            {.text = "Older", .items = {{.text = "cave.scene", .onSelect = report("cave.scene")}}}
        };
        const std::vector<kxui::MenuItem> file{
            {.text = "New", .onSelect = report("New"), .shortcut = "Ctrl+N"},
            {.text = "Open recent", .items = recent},
            {.separator = true},
            {.text = "Save", .shortcut = "Ctrl+S", .enabled = false}
        };
        const std::vector<kxui::MenuItem> view{
            {.text = "Grid", .onSelect = report("Grid"), .shortcut = "Alt+G", .checked = true},
            {.text = "Gizmos", .onSelect = report("Gizmos"), .shortcut = "F2"}
        };

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::section("Menu bar"))
            .Child(kxui::menu_bar().Spacing(4.f).Menu("File", file).Menu("View", view))
            .Child(std::move(statusLabel))
            .Child(details::section("Context menu"))
            .Child(kxui::column()
                .Padding(24.f)
                .Background({details::kAccent.r, details::kAccent.g, details::kAccent.b, 32}, 8.f)
                .ContextMenu(file)
                .Child(kxui::label("Right click in here")))
            .Child(details::section("Dialogs"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Delete everything").Icon(kxui::IconId::Trash).OnClick([this, report]
                {
                    kxui::open_message(mContext, "Delete everything?", "This only pretends to delete, so nothing is lost.",
                                       {{"Cancel", report("Cancel")}, {"Delete", report("Delete")}});
                })))
            .Child(details::section("Messages"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Delete a scene").OnClick([this, report]
                {
                    mContext.ShowToast({.text = "castle.scene was deleted", .action = "Undo", .onAction = report("Undo")});
                }))
                .Child(kxui::button("Fail").OnClick([this]
                {
                    mContext.ShowToast({
                        .text = "The scene could not be saved, because the disk is full. This message stays until it is closed.",
                        .duration = 0.f, .color = mContext.GetTheme().error
                    });
                })))
            .Child(details::section("Tooltips"))
            .Child(kxui::button("Rest the pointer here").Tooltip("Tooltips wrap when they are long, and they disappear "
                                                                 "as soon as you do something else."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildSectionsPage()
    {
        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::section("Tabs"))
            .Child(kxui::tabs()
                .Tab("General", kxui::column()
                    .Spacing(8.f)
                    .Child(kxui::checkbox("Start with the system"))
                    .Child(kxui::checkbox("Check for updates").Checked()))
                .Tab("Quality", kxui::radio_group({"Low", "Medium", "High"}).Selected(1))
                .Tab("About", kxui::label("Hidden tabs keep their state. Change something and come back.")))
            .Child(details::section("Collapsible"))
            .Child(kxui::collapsible("Transform", kxui::column()
                .Spacing(6.f)
                .Child(details::make_transform_row("Position", 0.f))
                .Child(details::make_transform_row("Rotation", 0.f))
                .Child(details::make_transform_row("Scale", 1.f))).Expanded())
            .Child(kxui::collapsible("Notes", kxui::label("Everything below moves while a section opens or closes.")))
            .Child(details::section("Splitter"))
            .Child(kxui::column()
                .Padding(1.f)
                .AlignItems(kxui::Align::Stretch)
                .Background({details::kAccent.r, details::kAccent.g, details::kAccent.b, 32}, 8.f)
                .Child(kxui::split_row(
                    kxui::column().Padding(12.f).Child(kxui::label("Drag the edge between these two texts.")),
                    kxui::column().Padding(12.f).Child(kxui::label("Both sides wrap to the width they get.")))
                    .Ratio(0.4f)))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildListsPage()
    {
        static constexpr size_t kRowCount{100'000};
        constexpr float         kRowHeight{26.f};

        kxui::Label*    selected{};
        kxui::ListView* list{};
        auto            selectedLabel{kxui::label("Nothing selected").Bind(selected)};
        auto            rows{
            kxui::list_view(kRowCount, kRowHeight, [](size_t index)
            {
                return kxui::label(std::format("Log line {} of {}", index + 1, kRowCount));
            })
            .Bind(list)
            .Height(180.f)
        };

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::section("Tree"))
            .Child(kxui::tree_view(details::make_scene())
                .OnSelect([selected](uint64_t id) { selected->SetText(std::format("Selected node {}", id)); })
                .OnOpen([selected](uint64_t id) { selected->SetText(std::format("Opened node {}", id)); })
                .OnNodeMenu([this, selected](uint64_t id, kxui::Vec2 position)
                {
                    const auto report{[selected, id](std::string_view action)
                    {
                        return [selected, id, action] { selected->SetText(std::format("{} node {}", action, id)); };
                    }};
                    kxui::open_menu(mContext, *selected, {
                        {.text = "Rename", .onSelect = report("Rename")},
                        {.text = "Duplicate", .onSelect = report("Duplicate")}
                    }, {.placement = kxui::PopupPlacement::Position, .position = position});
                }))
            .Child(std::move(selectedLabel))
            .Child(details::note("Double click opens a node and right click shows its menu."))
            .Child(details::section("100,000 rows"))
            .Child(std::move(rows))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("First").OnClick([list] { list->ScrollToRow(0); }))
                .Child(kxui::button("Middle").OnClick([list] { list->ScrollToRow(kRowCount / 2); }))
                .Child(kxui::button("Last").OnClick([list] { list->ScrollToRow(kRowCount); })))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildTablePage()
    {
        constexpr size_t kAssetCount{10'000};

        enum Column : size_t
        {
            Loaded,
            Name,
            Type,
            Size
        };

        // Shared by the functions of the table, which live as long as the page.
        const auto   assets{std::make_shared<std::vector<details::Asset>>(details::make_assets(kAssetCount))};
        const auto   by{[assets](auto member)
        {
            return [assets, member](size_t first, size_t second) { return (*assets)[first].*member < (*assets)[second].*member; };
        }};
        kxui::Label* status{};
        kxui::Table* table{};
        auto         statusLabel{kxui::label("Nothing selected").Bind(status)};
        auto         tableBuilder{
            kxui::table({
                {.title = "Loaded", .width = 86.f, .align = kxui::Align::Center, .less = by(&details::Asset::loaded)},
                {.title = "Name", .width = 160.f, .grow = 1.f, .less = by(&details::Asset::name)},
                {.title = "Type", .width = 110.f, .less = by(&details::Asset::type)},
                {.title = "Size", .width = 110.f, .align = kxui::Align::End, .less = by(&details::Asset::kilobytes)}
            }, kAssetCount, [assets](size_t row, size_t column)
            {
                auto& asset{(*assets)[row]};
                auto  cell{kxui::row()};
                if (column == Loaded)
                    cell.Child(kxui::checkbox("").Checked(asset.loaded).OnChange([&asset](bool loaded) { asset.loaded = loaded; }));
                else
                    cell.Child(kxui::label(column == Name ? asset.name : column == Type ? std::string{asset.type}
                                                                       : std::format("{} KB", asset.kilobytes)).Elide());
                return cell;
            })
            .Bind(table)
            .Height(380.f)
            .RowHeight(30.f)
        };
        tableBuilder
            .OnSelect([status](const std::vector<size_t>& rows) { status->SetText(std::format("Selected rows: {}", rows.size())); })
            .OnOpen([status, assets](size_t row) { status->SetText(std::format("Opened {}", (*assets)[row].name)); })
            .OnRowMenu([this, status, table](size_t, kxui::Vec2 position)
            {
                kxui::open_menu(mContext, *status, {
                    {.text = "Count", .onSelect = [status, table]
                    {
                        status->SetText(std::format("The menu belongs to {} rows", table->GetSelectedRows().size()));
                    }},
                    {.text = "Select nothing", .onSelect = [table] { table->SetSelectedRows({}); }}
                }, {.placement = kxui::PopupPlacement::Position, .position = position});
            });

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::note("Click a title to sort and drag its edge to resize. Ctrl and Shift select more rows."))
            .Child(std::move(tableBuilder))
            .Child(std::move(statusLabel))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Show the first asset").OnClick([table] { table->ScrollToRow(0); }))
                .Child(kxui::button("Show the last asset").OnClick([table] { table->ScrollToRow(kAssetCount - 1); })))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildIconsPage()
    {
        constexpr std::pair<std::string_view, kxui::IconId> icons[]{
            {"Check", kxui::IconId::Check}, {"Close", kxui::IconId::Close}, {"Plus", kxui::IconId::Plus},
            {"Minus", kxui::IconId::Minus}, {"ChevronUp", kxui::IconId::ChevronUp},
            {"ChevronDown", kxui::IconId::ChevronDown}, {"ChevronLeft", kxui::IconId::ChevronLeft},
            {"ChevronRight", kxui::IconId::ChevronRight}, {"ArrowUp", kxui::IconId::ArrowUp},
            {"ArrowDown", kxui::IconId::ArrowDown}, {"ArrowLeft", kxui::IconId::ArrowLeft},
            {"ArrowRight", kxui::IconId::ArrowRight}, {"Menu", kxui::IconId::Menu}, {"Search", kxui::IconId::Search},
            {"Folder", kxui::IconId::Folder}, {"File", kxui::IconId::File}, {"Trash", kxui::IconId::Trash},
            {"Edit", kxui::IconId::Edit}, {"Play", kxui::IconId::Play}, {"Pause", kxui::IconId::Pause},
            {"Warning", kxui::IconId::Warning}, {"Reset", kxui::IconId::Reset}
        };
        constexpr size_t kPerRow{7};

        auto grid{kxui::column().Spacing(14.f)};
        for (size_t start{}; start < std::size(icons); start += kPerRow)
        {
            auto line{kxui::row().Spacing(28.f)};
            for (size_t i{start}; i < std::min(start + kPerRow, std::size(icons)); ++i)
                line.Child(kxui::icon(icons[i].second).Size(28.f).Tooltip(std::string{icons[i].first}));
            grid.Child(std::move(line));
        }

        return kxui::column()
            .Spacing(12.f)
            .Child(details::section("Built-in icons"))
            .Child(std::move(grid))
            .Child(details::note("Rest the pointer on an icon to see its name."))
            .Child(details::section("In buttons"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Play").Icon(kxui::IconId::Play))
                .Child(kxui::button("Edit").Icon(kxui::IconId::Edit))
                .Child(kxui::button("").Icon(kxui::IconId::Search).Tooltip("Search")))
            .Child(details::section("Icon fonts"))
            .Child(details::note("Context::AddFallbackFont makes the characters of an icon font available in every text."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildDockingPage()
    {
        kxui::Label*    inspected{};
        kxui::Label*    status{};
        kxui::DockArea* docking{};
        auto            statusLabel{details::note("").Bind(status)};
        auto            inspector{
            kxui::column()
            .Spacing(8.f)
            .Child(kxui::label("Nothing selected").Bind(inspected))
            .Child(kxui::number_input(1.f).Tooltip("Scale"))
            .Child(kxui::checkbox("Visible").Checked())
        };

        auto area{
            kxui::dock_area()
            .Bind(docking)
            .Panel("Viewport", kxui::image(mImage, {288.f, 192.f}), {.closable = false})
            .Panel("Hierarchy", kxui::tree_view(details::make_scene()).OnSelect([inspected](uint64_t id)
            {
                inspected->SetText(std::format("Node {}", id));
            }), {.side = kxui::DockSide::Left, .ratio = 0.3f})
            .Panel("Console", kxui::label("Everything is fine."),
                   {.side = kxui::DockSide::Bottom, .relativeTo = "Viewport", .ratio = 0.3f})
            .Panel("Assets", kxui::label("Drag my tab somewhere else."), {.relativeTo = "Console"})
            // Not closable, because the hierarchy writes into it.
            .Panel("Inspector", std::move(inspector),
                   {.floating = kxui::Rect{330.f, 50.f, 220.f, 190.f}, .closable = false})
        };

        const auto defaultLayout{docking->SaveLayout()};
        if (const auto saved{details::read_text(mLayoutPath)}; !saved.empty())
            status->SetText(docking->LoadLayout(saved) ? "Restored the saved layout" : "The saved layout is broken");

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::note("Drag a tab onto a marker to dock it, or drop it anywhere else to make it float, even outside "
                                 "of this window. Floating windows move by the space next to their tabs and resize at "
                                 "their edges."))
            .Child(kxui::row()
                .Spacing(8.f)
                .AlignItems(kxui::Align::Center)
                .Child(kxui::button("Save layout").OnClick([this, docking, status]
                {
                    std::ofstream file{mLayoutPath};
                    file << docking->SaveLayout();
                    status->SetText(file ? "Saved. The layout comes back the next time you open this page."
                                         : "Could not write the layout file");
                }))
                .Child(kxui::button("Reset").OnClick([docking, status, defaultLayout]
                {
                    status->SetText(docking->LoadLayout(defaultLayout) ? "Back to the default layout" : "");
                }))
                .Child(std::move(statusLabel).Grow()))
            .Child(std::move(area).Grow())
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildDragDropPage()
    {
        constexpr std::pair<std::string_view, kxui::Color> colors[]{
            {"Red", {222, 88, 88}}, {"Green", {58, 166, 104}}, {"Blue", {92, 140, 245}}, {"Yellow", {232, 190, 80}}
        };
        constexpr kxui::Color kEmptySlot{58, 64, 82};

        kxui::Label* status{};
        auto         statusLabel{kxui::label("Nothing dropped yet").Bind(status)};

        auto palette{kxui::row().Spacing(8.f)};
        for (const auto& [name, color] : colors)
            palette.Child(kxui::column()
                .Padding(kxui::Edges::symmetric(16.f, 10.f))
                .Background(color, 6.f)
                .Draggable([name, color] { return kxui::DragPayload{std::string{details::kColorType}, color, std::string{name}}; })
                .Child(kxui::label(std::string{name}).TextColor({20, 22, 30})));

        auto slots{kxui::row().Spacing(8.f)};
        for (int i{1}; i <= 3; ++i)
        {
            kxui::Column* slot{};
            auto          builder{
                kxui::column().Bind(slot).Padding(24.f).Background(kEmptySlot, 6.f).Child(kxui::label(std::format("Slot {}", i)))
            };
            builder.OnDrop(std::string{details::kColorType}, [slot, status, i](const kxui::DragPayload& payload)
            {
                slot->SetBackground(*payload.Get<kxui::Color>(), 6.f);
                status->SetText(std::format("{} dropped on slot {}", payload.label, i));
            });
            slots.Child(std::move(builder));
        }

        if (mDragScene.empty())
            mDragScene = details::make_scene();
        kxui::TreeView* tree{};
        auto            treeBuilder{kxui::tree_view(mDragScene).Bind(tree)};
        treeBuilder
            .DraggableNodes([this](uint64_t id) -> std::optional<kxui::DragPayload>
            {
                const auto* node{details::find_node(mDragScene, id)};
                return kxui::DragPayload{std::string{details::kNodeType}, id, node->text};
            })
            .OnNodeDrop({
                .type = std::string{details::kNodeType},
                .onDrop = [this, tree, status](const kxui::NodeDrop& drop, const kxui::DragPayload& payload)
                {
                    auto moved{details::take_node(mDragScene, *payload.Get<uint64_t>())};
                    status->SetText(std::format("{} moved to {}", payload.label, details::insert_node(mDragScene, drop, std::move(moved))));
                    tree->SetNodes(mDragScene);
                },
                // A node cannot become its own descendant.
                .accepts = [this](const kxui::NodeDrop& drop, const kxui::DragPayload& payload)
                {
                    auto* moved{details::find_node(mDragScene, *payload.Get<uint64_t>())};
                    return moved && (!drop.id || (*drop.id != moved->id && !details::find_node(moved->children, *drop.id)));
                },
                .ordered = true
            });

        kxui::Label* fileNames{};
        auto         fileArea{kxui::column()
            .Padding(24.f)
            .Background(kEmptySlot, 6.f)
            .Child(kxui::label("Drop files from the file manager here").Bind(fileNames))};
        fileArea.OnDrop(kxui::kFilesType, [fileNames, status](const kxui::DragPayload& payload)
        {
            const auto& files{*payload.Get<std::vector<std::filesystem::path>>()};
            std::string names;
            for (const auto& file : files)
            {
                const auto name{file.filename().u8string()};
                names += names.empty() ? "" : "\n";
                names.append(name.begin(), name.end());
            }
            fileNames->SetText(names);
            status->SetText(std::format("Files dropped: {}", files.size()));
        });

        return kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::note("Escape cancels a drag. Only the places that accept what you drag light up.\n"
                                 "A node can go into another one or between two of them."))
            .Child(details::section("Colors"))
            .Child(std::move(palette))
            .Child(std::move(slots))
            .Child(details::section("Files"))
            .Child(std::move(fileArea))
            .Child(details::section("Scene"))
            .Child(std::move(treeBuilder))
            .Child(kxui::row()
                .Child(kxui::button("Drop a node here to delete it")
                    .Icon(kxui::IconId::Trash)
                    .OnDrop(std::string{details::kNodeType}, [this, tree, status](const kxui::DragPayload& payload)
                    {
                        details::take_node(mDragScene, *payload.Get<uint64_t>());
                        tree->SetNodes(mDragScene);
                        status->SetText(std::format("{} deleted", payload.label));
                    })))
            .Child(std::move(statusLabel))
            .Build();
    }
}
