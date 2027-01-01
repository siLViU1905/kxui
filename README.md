# kxui

A retained-mode GUI library in C++23. It plugs into an existing application the way Dear ImGui does: the host keeps
its window, graphics device and main loop.

| Target | Contents |
|---|---|
| `kxui::core` | Widgets, layout, animations, input, font atlas. No window or graphics library. |
| `kxui::nodes` | `NodeEditor`, a canvas with nodes that the user links, moves and edits |
| `kxui::glfw` | `GlfwPlatform` |
| `kxui::sdl2`, `kxui::sdl3` | `Sdl2Platform` for SDL 2.26 or newer, `Sdl3Platform` |
| `kxui::win32` | `Win32Platform`, for windows from the Windows API, without a window library. Only on Windows. |
| `kxui::vulkan` | `VulkanRenderer`, for a render pass or dynamic rendering |
| `kxui::opengl` | `OpenGlRenderer`, for OpenGL 3.3 core or newer. Loads its functions at runtime. |
| `kxui::gizmo` | `Gizmo`, the handles for moving, rotating and scaling an object in a 3D view |
| `kxui::charts` | `Chart`, lines, areas, points, bars and histograms with axes, a legend and zoom |
| `kxui::d3d11`, `kxui::d3d12` | `D3d11Renderer` and `D3d12Renderer`, for feature level 11.0. Only on Windows. |

## Supported backends

✅ works, 🟡 written for it but not tested yet, ❌ not supported.

| Window library | X11 | Wayland | Windows | macOS |
|---|:---:|:---:|:---:|:---:|
| GLFW 3.4 | ✅ | 🟡 | ✅ | 🟡 |
| SDL 2.26+ | ✅ | 🟡 | ✅ | 🟡 |
| SDL 3 | ✅ | ✅ | ✅ | 🟡 |
| None, with Win32 | ❌ | ❌ | ✅ | ❌ |

| Renderer | GLFW | SDL2 | SDL3 | Win32 | Systems |
|---|:---:|:---:|:---:|:---:|---|
| Vulkan | ✅ | ✅ | ✅ | ✅ | all |
| OpenGL 3.3+ | ✅ | ✅ | ✅ | ✅ | all |
| Direct3D 11 | ✅ | ✅ | ✅ | ✅ | Windows only |
| Direct3D 12 | ✅ | ✅ | ✅ | ✅ | Windows only |

| Feature | X11 | Wayland | Windows | macOS |
|---|:---:|:---:|:---:|:---:|
| [Windows outside of the main window](#windows-outside-of-the-main-window) | ✅ | ❌ | ✅ | 🟡 |

An application that uses X11 also runs in a Wayland session, through XWayland. The GLFW package of Conan has Wayland
turned off by default, so this is what happens there. OpenGL ES and Metal have no renderer either.

## Widgets

- **Content:** `Label`, `Image`, `Icon`, `ProgressBar`
- **Input:** `Button`, `Checkbox`, `RadioGroup`, `Dropdown`, `TextInput`, `TextArea`, `NumberInput`, `Slider`,
  `ColorPicker`, `ColorEdit`
- **Structure:** `Row`, `Column`, `Grid`, `ScrollView`, `Splitter`, `Tabs`, `Collapsible`, `TreeView`, `ListView`,
  `Table`, `PropertyGrid`, `DockArea`
- **Popups:** `MenuBar`, `open_menu`, `open_command_palette`, `open_message`, tooltips, `Context::ShowToast` and custom popups
  through `Context`

Nothing throws. Functions that can fail return `kxui::Result<T>`, an alias for `std::expected<T, kxui::Error>`.

## Build

Requires Conan 2, CMake 3.25 and Ninja. Only `kxui::core` is built by default. Every backend and every other library is
turned on with [an option](#conan-package), and an example needs a window library, or Win32, and a renderer. The Vulkan renderer
also needs the Vulkan SDK (loader, headers and `glslc`).

```sh
conan install . -s build_type=Debug -s compiler.cppstd=23 -o glfw=True -o vulkan=True -c tools.cmake.cmaketoolchain:generator=Ninja --build=missing
cmake --preset conan-debug
cmake --build --preset conan-debug
./build/Debug/examples/glfw_vulkan/kxui_glfw_vulkan
```

On Windows, with Visual Studio 2022 or newer and without the Vulkan SDK:

```sh
conan install . -s build_type=Debug -s compiler.cppstd=23 -o glfw=True -o d3d11=True --build=missing
cmake --preset conan-default
cmake --build --preset conan-debug
build\examples\glfw_d3d11\Debug\kxui_glfw_d3d11.exe
```

### Tests

The tests are only built with `-o tests=True` in the `conan install` command, which also downloads what they need:

```sh
conan install . -s build_type=Debug -s compiler.cppstd=23 -o tests=True -c tools.cmake.cmaketoolchain:generator=Ninja --build=missing
cmake --preset conan-debug
cmake --build --preset conan-debug
ctest --preset conan-debug
```

### Continuous integration

GitHub Actions builds and tests every pull request and every push to `main`, except for changes to the documentation only.
`.github/workflows/ci.yml` lists the combinations of options:

| Job | Contents |
|---|---|
| `linux-core` | The default package with `test_package`, in Release |
| `linux-sdl3`, `windows-sdl3` | GLFW, SDL3, every renderer of the system, all other libraries and the examples. Win32 too on Windows. |
| `linux-sdl2`, `windows-sdl2` | SDL2 with its examples. Without Vulkan on Windows. |

The tests need no window or GPU, so the backends and the examples are only compiled there.

### Visual tests

`kxui_visual_tests` renders widgets with a small software renderer and compares them with the images in
`tests/visual/references`. When something looks different, it writes the new image and one with the changed pixels in red to
`tests/visual` in the build folder, and CI uploads both. After a change that is meant to look different, this writes new
references, which belong into the same commit:

```sh
KXUI_UPDATE_REFERENCES=1 ctest --preset conan-debug -L visual
```

A new scene is a test with `Show` and `Check("name")` in one of the files in `tests/visual`.

## Conan package

### Install a release

`recipes` holds the recipe of the released versions, in the layout of a
[local recipes index](https://docs.conan.io/2/tutorial/conan_repositories/setup_local_recipes_index.html). A clone of this
repository is therefore a Conan remote, which needs Conan 2.2 or newer:

```sh
git clone https://github.com/siLViU1905/kxui.git
conan remote add kxui ./kxui --type=local-recipes-index
```

A project then requires a version from `recipes/kxui/config.yml` as below, and
`conan install . -s compiler.cppstd=23 --build=missing` downloads the sources of that version and builds them. The tests do
not run. Vulkan and `glslc` come from Conan Center here, so the Vulkan SDK is not needed. The compiler must be GCC 14,
Clang 19, Apple Clang 17, Visual Studio 2022 or newer.

Visual Studio 2026 needs CMake 4.2 or newer, but the `vulkan-loader` package asks for an older one. With `vulkan=True`, add
this to the Conan profile:

```ini
[replace_tool_requires]
cmake/*: cmake/[>=4.2]
```

After a new tag, add its version to `recipes/kxui/config.yml` and its archive to `recipes/kxui/all/conandata.yml`. This
prints the checksum:

```sh
curl -sL https://github.com/siLViU1905/kxui/archive/refs/tags/v1.4.tar.gz | sha256sum
```

### Build the package from this folder

Create the package in the local Conan cache, with the options that the project needs. This also runs the program in
`test_package`, and with `-o tests=True` the tests.

```sh
conan create . -s build_type=Debug -s compiler.cppstd=23 -o glfw=True -o vulkan=True --build=missing
```

Every library is a component. A project turns on the ones it uses and links them:

```python
def requirements(self):
    self.requires("kxui/1.4", options={"glfw": True, "vulkan": True})
```

```cmake
find_package(kxui REQUIRED CONFIG)
target_link_libraries(app PRIVATE kxui::core kxui::glfw kxui::vulkan)
```

| Option | Values | Default |
|---|---|---|
| `glfw` | `True`, `False` | `False` |
| `sdl` | `none`, `2`, `3` | `none` |
| `win32`, only on Windows | `True`, `False` | `False` |
| `vulkan`, `opengl` | `True`, `False` | `False` |
| `d3d11`, `d3d12`, only on Windows | `True`, `False` | `False` |
| `nodes`, `gizmo`, `charts` | `True`, `False` | `False` |
| `tests`, only in a package built from this folder | `True`, `False` | `False` |

In a package built from this folder, Vulkan comes from the system. The profile of the project needs `compiler.cppstd=23`.

To work on kxui and a project that uses it at the same time, run `conan editable add .` here. The project then uses this
folder directly, and `conan build . -s build_type=Debug -s compiler.cppstd=23` rebuilds the library. Pass the same options
here as in the project.

## Usage

```cpp
auto context{kxui::Context::create({.fontPath = "Inter-Regular.ttf"})};
auto platform{kxui::GlfwPlatform::create(**context, window)};
auto renderer{kxui::VulkanRenderer::create(info)};

(*context)->SetRoot(kxui::column()
    .Padding(12.f)
    .Child(kxui::label("Settings"))
    .Child(kxui::button("Save").OnClick([] { save(); }))
    .Build());

// Every frame
(*platform)->NewFrame();
(*context)->Update();
(*renderer)->RenderDrawData((*context)->GetDrawData(), commandBuffer);
```

`Context::Update` returns false when nothing changed, so an application that only draws UI can skip the frame. It can
also wait for events instead of polling, except while `Context::IsAnimating` returns true. `Context::GetWaitTimeout`
limits the wait when a tooltip is about to show.

### Long text

A `Label` wraps at the available width. With `Elide`, it stays on one line and ends with an ellipsis where the space runs
out. The titles and texts of a `Table`, the nodes of a `TreeView` and the field of a `Dropdown` do the same. The titles of `Tabs`
and of a `DockArea` share the space, and a shortened one shows its full text as a tooltip.

```cpp
kxui::label(path).Elide();
```

### Changing widgets later

`Bind` stores a pointer to the widget. A callback that can run after the widget was removed should use a `WidgetRef`, which
then becomes empty.

```cpp
kxui::WidgetRef<kxui::Label> status;
auto page{kxui::column().Child(kxui::label("Loading").Bind(status))};

if (auto* label{status.Get()})
    label->SetText("Done");
```

`SetEnabled(false)` fades a widget and everything inside of it and makes it ignore input.

### Text fields

```cpp
kxui::text_input().Placeholder("Password").Password();
kxui::text_input(key).ReadOnly();
kxui::text_input().MaxLength(6).Filter([](char32_t character) { return character >= U'0' && character <= U'9'; });
```

- `Password` shows dots and keeps the text out of the clipboard. The text of a `ReadOnly` field can still be selected and
  copied.
- `MaxLength` counts characters, not bytes. Like `Filter`, it applies to what the user types and pastes, but not to `SetText`.
- A `TextArea` has `Placeholder`, `ReadOnly` and `MaxLength` as well.
- `SetError` marks the field and shows a message below it. An empty message removes both:

```cpp
kxui::TextInput* port{};
auto field{kxui::text_input().Bind(port)};
field.OnChange([port](const std::string& text) { port->SetError(is_port(text) ? "" : "Between 1 and 65535"); });
```

### Keyboard shortcuts

The `shortcut` of an item in a `MenuBar` works while the menu bar is visible. Other shortcuts belong to the context:

```cpp
kxui::menu_bar().Menu("File", {{.text = "Save", .onSelect = [] { save(); }, .shortcut = "Ctrl+S"}});

(*context)->SetShortcut("F5", [] { run(); });
```

The text combines `Ctrl`, `Shift` and `Alt` with a letter, a digit, `F1` to `F12`, a key such as `Enter`, `PageUp` or
`Delete`, or a character such as `,`. `Ctrl` means Command on macOS. Shortcuts wait while a popup is open, and a focused
text field keeps the keys it uses itself.

`Context::GetPressModifiers` tells whether Ctrl, Shift or Alt was held during a click, also inside of `OnClick`.

### Searching options

`Searchable` adds a text field to the popup of a `Dropdown`, which filters the options while the user types. A command
palette does the same for the items of menus:

```cpp
kxui::dropdown(countries).Placeholder("Country").Searchable();

(*context)->SetShortcut("Ctrl+P", [context = context->get(), items] { kxui::open_command_palette(*context, items); });
```

Every word of the search has to be in the text, in any order and in upper or lower case. The arrow keys move through the
results and Enter picks one.

### Messages

`Context::ShowToast` shows a message in the lower right corner that goes away on its own and does not interrupt the user.

```cpp
(*context)->ShowToast({.text = "castle.scene was deleted", .action = "Undo", .onAction = [] { restore(); }});
```

It waits while the pointer is over it, and with `.duration = 0.f` it stays until the user closes it. `Context::GetWaitTimeout`
tells an application that waits for events when a message has to close.

### Keyboard focus

`Context::Focus` moves the keyboard focus from code and scrolls the widget into view, for example to a search field:

```cpp
(*context)->SetShortcut("Ctrl+F", [context = context->get(), search]
{
    if (context->Focus(*search))
        search->SelectAll();
});
```

A widget that cannot have the focus itself, such as a `TextArea` or a whole form, passes it to the first one inside of it
that can. `Focus` returns false and changes nothing when there is none, when the widget is hidden or disabled, or when a
popup or dialog above it is open. `ClearFocus` takes the focus away from every widget.

### Logging

A Debug build of kxui writes to stderr what it does, such as clicks, popups, drags, viewport windows, loaded fonts and
characters that no font has. Other builds contain no logging code. The build type of kxui decides, not the one of the
application, and the functions exist in every build, so calls to them need no `#ifdef`.

```cpp
// Also shows layouts, hover, focus and display changes.
kxui::set_log_level(kxui::LogLevel::Debug);

// Lists every widget with its position, size and state.
(*context)->LogWidgets();

// Replaces stderr, for example in a program without a console. Must not call kxui.
kxui::set_log_handler([](const kxui::LogMessage& message) { log_file << message.source << ": " << message.text << '\n'; });
```

### Inspector

In a Debug build of kxui, the inspector shows the tree of all widgets, including the open popups, with the position, size
and state of the selected one, which is also marked in the application. "Pick a widget" selects the next one that is
clicked, even if it ignores the mouse. The window can leave the main one, like those of a `DockArea`.

```cpp
(*context)->SetShortcut("Ctrl+Shift+I", [context = context->get()]
{
    context->SetInspectorVisible(!context->IsInspectorVisible());
});
```

Using it neither moves the keyboard focus nor closes popups. In other builds `SetInspectorVisible` does nothing.

### Styles

`Style` changes the theme for one widget and everything inside of it. The rest keeps following the theme of the context.

```cpp
kxui::button("Delete").Style([](kxui::Theme& theme) { theme.button = {222, 88, 88}; });
```

Next to the general sizes and colors, the theme has a style for each kind of widget, such as `checkbox`, `slider` or
`tree`. `Theme.h` lists them all.

```cpp
auto theme{(*context)->GetTheme()};
theme.checkbox.radius = 10.f;
theme.checkbox.fill = kxui::Color{46, 160, 90};
theme.slider.trackHeight = 10.f;
theme.scrollBar.width = 8.f;
(*context)->SetTheme(theme);
```

`font` selects one of the loaded fonts for all text, here only inside of one field:

```cpp
if (const auto mono{(*context)->LoadFont("JetBrainsMono-Regular.ttf")})
    editor.Style([font = *mono](kxui::Theme& theme) { theme.font = font; });
```

An empty color follows a general one. With the theme above, check boxes turn green, while sliders still use `accent`. Menus, dialogs and
tooltips use the theme of the context, not the style of the widget that opens them.

The libraries next to the core keep their styles in `Theme::modules`, where the type selects the style: `NodeStyle`,
`ChartStyle` or `GizmoStyle`, each in a header of that name. They work the same way, for the whole context or for one widget:

```cpp
theme.modules.Get<kxui::NodeStyle>().radius = 14.f;
theme.modules.Get<kxui::GizmoStyle>().lineWidth = 5.f;
(*context)->SetTheme(theme);

kxui::chart().Style([](kxui::Theme& theme) { theme.modules.Get<kxui::ChartStyle>().barShare = 0.9f; });
```

An application can store a style for its own widgets there too. Any type that can be copied and default constructed works.

### Drawing

A widget of your own derives from `Widget`, or from `Control` to get hover, press and focus, and draws with the `Painter`.

```cpp
void PaintContent(kxui::Painter& painter) const override
{
    const auto& bounds{GetBounds()};
    // One radius for all corners, or one for each, clockwise from the top left.
    const kxui::CornerRadii radii{12.f, 12.f, 0.f, 0.f};

    painter.DrawShadow(bounds, {.blur = 20.f, .offset = {0.f, 6.f}}, radii);
    painter.FillGradient(bounds, {top, top, bottom, bottom}, radii);
    painter.StrokeRect(bounds, 1.f, border, radii);
}
```

Containers and images do some of it without a widget of your own: `Background(color, radii)`, `DropShadow()` and
`Image::Radius`.

### Custom looks

`Paint` replaces how a widget is drawn. Its size, clicks, keyboard focus and animations stay.

```cpp
kxui::button("Play").Paint([](kxui::Painter& painter, const kxui::ButtonState& state)
{
    const auto& theme{painter.GetTheme()};
    painter.FillRect(state.bounds, kxui::mix(blue, cyan, state.hover), 20.f);
    if (state.focus > 0.f)
        painter.StrokeRect(state.bounds, 2.f, theme.focusRing, 20.f);
    painter.DrawString(state.textPosition, state.text, theme.fontSize, theme.text);
});
```

| Widgets                                       | What the function draws                    |
|-----------------------------------------------|--------------------------------------------|
| `Button`, `Checkbox`, `Slider`, `ProgressBar` | The whole widget                           |
| `TextInput`, `NumberInput`, `TextArea`        | The field, `paintText()` draws the text    |
| `Dropdown`                                    | The closed field, `PaintOption` an option  |
| `RadioGroup`, `Tabs`, `Collapsible`           | One option or title                        |
| `TreeView` with `PaintRow`                    | One node                                   |
| `Table` with `PaintRow` and `PaintTitle`      | One row or title, `paintCells()` the cells |

`PaintState.h` lists what each widget passes, such as `SliderState::thumb` or `TabState::selected`. Call
`state.paintDefault()` to keep the usual look and only add to it. Text fields and rows also have a function for just their
content:

```cpp
kxui::text_input().Paint([](kxui::Painter& painter, const kxui::TextInputState& state)
{
    const auto& [x, y, width, height]{state.bounds};
    painter.FillRect({x, y + height - 2.f, width, 2.f}, kxui::mix(gray, blue, state.focus));
    state.paintText();
});
```

### Grids

```cpp
// The labels take what they need, the fields share the rest.
kxui::grid({0.f, 1.f}).Spacing(8.f).Child(kxui::label("Name")).Child(kxui::text_input());

// As many equal columns as fit, each at least 120 wide.
kxui::tile_grid(120.f).Spacing(8.f);
```

### Tables

A `Table` only creates the visible cells, so it can hold very many rows. The titles stay in place while the rows scroll,
and the user resizes a column at the edge of its title. A cell is a text or any widget.

```cpp
kxui::Table* table{};
auto files{kxui::table({
        {.title = "Name", .grow = 1.f, .less = [&](size_t a, size_t b) { return assets[a].name < assets[b].name; }},
        {.title = "Size", .width = 90.f, .align = kxui::Align::End,
         .less = [&](size_t a, size_t b) { return assets[a].size < assets[b].size; }}
    }, assets.size(), [&](size_t row, size_t column) { return column == 0 ? assets[row].name : std::to_string(assets[row].size); })
    .Bind(table)
    .OnSelect([&](const std::vector<size_t>& rows) { show(rows); })
    .OnOpen([&](size_t row) { open(assets[row]); })};

// After the data changed.
table->SetRowCount(assets.size());
```

| Input | Effect |
|---|---|
| Click on a title | Sorts up, then down, then not at all. Only for columns with `less`. |
| Ctrl and a click, Shift and a click | Adds or removes a row, selects everything up to a row |
| Arrow keys, Page Up, Page Down, Home, End | Moves the selection, or extends it together with Shift |
| Ctrl+A, Enter or a double click | Selects all rows, opens a row |

Sorting does not touch the data: every function receives the index that the row has in the data, whatever the order on the
screen. `Selection(kxui::RowSelection::Single)` limits the selection to one row. With `Draggable`, the selected rows can be
dragged together.

### Property grids

A `PropertyGrid` shows the properties of an object, with names on the left and editors on the right:

```cpp
kxui::PropertyGrid* grid{};
auto properties{kxui::property_grid()
    .Bind(grid)
    .Category("Light")
    .Number("Intensity", kxui::make_property_value(light.intensity, 1.f), {.min = 0.f, .max = 10.f})
    .Color("Color", kxui::make_property_value(light.color))
    .Switch("Casts shadows", {
        .get = [&] { return light.HasShadows(); }, .set = [&](bool shadows) { light.SetShadows(shadows); }, .initial = true
    })
    .Category("Transform")
    .Vector("Position", kxui::make_property_value(light.position))};
```

- There are also `Text` and `Choice`, and `Property` takes any widget as the editor.
- With an `initial` value, a changed property gets a button that goes back to it. This also calls `set`.
- `Refresh` shows the current values when the application changed them. It is cheap enough to call on every frame.
- To show another object, call `Clear` and add its properties. Categories stay open or closed as the user left them. The
  functions of the old properties are not called any more, so the old object can be destroyed afterwards.
- `SetFilter` searches the names of the properties and categories, for example with the text of a `TextInput`.
- `Theme::propertyGrid.namesOnRight` puts the names behind the editors.

### Node editor

`kxui::nodes` is a library of its own. Enable it with `-o nodes=True` and link it next to `kxui::core`. Nodes have pins
on both sides and can hold any widgets below them. The application chooses the ids.

```cpp
#include <kxui/nodes/NodeEditorBuilder.h>

kxui::NodeEditor* editor{};
auto canvas{kxui::node_editor()
    .Bind(editor)
    .Grow()
    .Node({.id = 1, .title = "Value", .outputs = {{.id = 10, .text = "Out", .type = "float"}}}, kxui::slider(0.f, 1.f))
    .Node({.id = 2, .title = "Result", .position = {260.f, 0.f}, .inputs = {{.id = 20, .text = "In", .type = "float"}}})
    .Link(10, 20)
    .OnLink([&](const kxui::GraphLink& link) { graph.Connect(link.from, link.to); })
    .OnUnlink([&](const kxui::GraphLink& link) { graph.Disconnect(link.from, link.to); })};
```

| Input | Effect |
|---|---|
| Drag from a pin | Makes a link, or takes it away from an input that already has one |
| Drag a node, drag on the canvas | Moves the selected nodes, selects an area |
| Drag the title of a group, drag its edge | Moves the group with everything inside, resizes it |
| Shift or Ctrl and a click | Adds to the selection |
| Wheel, middle button | Zooms, moves the canvas |
| Press or drag on the map | Moves the view there |
| Double click on a link, or on its point | Adds a point that leads the link around other nodes, or removes it |
| Delete, Ctrl+A, Home, arrow keys | Deletes, selects all nodes, shows all nodes, moves the canvas |

- Only pins of the same type can be linked. An input takes one link and an output any number, unless `GraphPin::maxLinks`
  says otherwise. `LinkRule` can refuse more, such as cycles.
- `GraphLink::points` holds the points of a link, which change nothing about what it connects. `OnLinkChanged` reports them.
- A `GraphGroup` is a titled area behind the nodes, and with a `text` it serves as a comment. A node belongs to it while its
  center is inside. `GroupSelection` adds one around the selected nodes.
- `Minimap` shows a map of the whole graph in the lower right corner. `NodeStyle` sets its size and colors.
- The handlers only report what the user did, not calls such as `AddLink`. `GetNodes`, `GetLinks` and `GetGroups` return the
  graph for saving.
- `OnCanvasMenu`, `OnNodeMenu` and `OnLinkDropped` receive a position for `open_menu`. `ToCanvas` converts it into the
  position of a new node.

### Charts

`kxui::charts` is a library of its own. Enable it with `-o charts=True` and link it next to `kxui::core`. A chart can
mix lines, areas, scattered points, bars and histograms.

```cpp
#include <kxui/charts/ChartBuilder.h>

kxui::Chart* load{};
auto page{kxui::column()
    .Child(kxui::chart()
        .Bind(load)
        .Line("CPU", {{0., 12.}, {1., 48.}, {2., 31.}})
        .XAxis({.title = "Time (s)"})
        .YAxis({.title = "Load (%)", .range = kxui::ChartRange{0., 100.}}))
    .Child(kxui::chart()
        .Bars("2025", kxui::make_chart_points(std::vector{42., 55., 61.}))
        .Bars("2026", kxui::make_chart_points(std::vector{51., 49., 73.}))
        .XAxis({.categories = {"January", "February", "March"}})
        .Zoom(kxui::ChartZoom::X))};

// Adds to the first series and keeps the newest 1000 points.
load->AddPoint(0, {time, percent}, 1000);
```

| Input | Effect |
|---|---|
| Wheel | Zooms at the pointer, or only one axis over its labels |
| Drag, middle button, arrow keys | Moves the view |
| Shift and drag | Zooms to an area |
| Double click, Home | Shows everything |
| Plus, minus | Zooms |
| Click in the legend | Hides or shows a series |

- Without zoom, the axes follow the data. The view never leaves the range of the axes, which `ChartAxis::range` can fix.
- A value that is not finite leaves a gap in a line. `ChartAxis::format` writes the values, for example as dates.
- `Area` fills the space between a line and zero. `Scatter` shows points on their own, and the tooltip the one below the
  pointer.
- `Histogram(name, kxui::make_chart_bins(values))` counts how many values fall into each part of their range.
- `ChartAxis::logarithmic` gives every power of ten the same space. Values that are not above zero leave a gap there.
- `OnViewChange` and `SetView` keep several charts at the same part.

### Drag and drop

Any widget can be a source or a target. A payload has a type, data of any kind and a text that follows the pointer.

```cpp
kxui::label("Texture").Draggable([] { return kxui::DragPayload{"asset", std::string{"wood.png"}, "wood.png"}; });

kxui::label("Drop here").OnDrop("asset", [](const kxui::DragPayload& payload) { load(*payload.Get<std::string>()); });
```

`TreeView` does the same for single nodes with `DraggableNodes` and `OnNodeDrop`. Set `ordered` to also allow drops
between nodes. A `ScrollView` scrolls by itself when the pointer gets close to its edge. Payloads can also be dragged
between the main window and floating ones.

Files dropped from the file manager arrive as a payload too, in the main window and in floating ones:

```cpp
kxui::label("Drop files here").OnDrop(kxui::kFilesType, [](const kxui::DragPayload& payload)
{
    for (const auto& file : *payload.Get<std::vector<std::filesystem::path>>())
        load(file);
});
```

The target does not light up while the files are still being dragged, because GLFW, SDL2 and Win32 only report the drop. With
SDL2, call `SDL_free(event.drop.file)` after passing a `SDL_DROPFILE` or `SDL_DROPTEXT` event to the platform.

### Gizmos

`kxui::gizmo` is a library of its own. Enable it with `-o gizmo=True` and link it next to `kxui::core`. A `Gizmo` covers
the part of the window that shows the 3D scene and draws its handles on top. It takes the mouse only while the pointer
is over a handle, so the host can use the rest, for example to turn the camera.

```cpp
#include <kxui/gizmo/GizmoBuilder.h>

kxui::Gizmo* gizmo{};
auto view{kxui::gizmo().Bind(gizmo).Grow().Mode(kxui::GizmoMode::Rotate).Space(kxui::GizmoSpace::Local)};
view.OnChange([&](const kxui::Transform& transform) { object.SetTransform(transform); })
    .OnFinish([&](const kxui::Transform& before, const kxui::Transform& after) { undo.Push(before, after); });

// When the camera or the selection changes. Calling it on every frame costs nothing while they stay the same.
gizmo->SetCamera({.view = kxui::Mat4::from(glm::value_ptr(viewMatrix)),
                  .projection = kxui::Mat4::from(glm::value_ptr(projection))});
gizmo->SetTransform(object.GetTransform());
```

- The projection has to match `gizmo->GetBounds()`. Set `clipYDown` in `GizmoCamera` when Y points down in clip space, as
  in Vulkan without a flipped viewport.
- `Mat4` has the memory layout of GLM and DirectXMath. `to_transform` and `to_matrix` convert between it and `Transform`.
- `SetTransform({})` hides the handles, `SetSnap` makes the values move in steps, and Escape cancels a drag.
- `Texture` shows the scene below the handles, for hosts that render it into a texture.

### SDL

Enable it with `-o sdl=2` or `-o sdl=3` in the `conan install` command. Conan cannot install both at once. Pass every event
to the platform, the rest works as with GLFW:

```cpp
auto platform{kxui::Sdl3Platform::create(**context, window)};

for (SDL_Event event; SDL_PollEvent(&event);)
    (*platform)->ProcessEvent(event);
(*platform)->NewFrame();
```

On Linux, SDL3 can choose Wayland by itself. Floating windows then stay inside the main window, and on GNOME the main window
has no title bar unless SDL was built with `libdecor`. To prefer X11, call this before `SDL_Init`:

```cpp
SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland");
```

SDL2 does not report the display scaling of Windows and X11. Set `Sdl2PlatformOptions::scale` there if you support it.

### Win32

Enable it with `-o win32=True` in the `conan install` command. It works with a window from `CreateWindowExW`, whose class
comes from `RegisterClassExW`:

```cpp
auto platform{kxui::Win32Platform::create(**context, window)};

for (MSG message; PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE);)
{
    TranslateMessage(&message);
    DispatchMessageW(&message);
}
(*platform)->NewFrame();
```

The platform sees the messages before the window procedure of the application, which still receives nearly all of them. To
forward them yourself, set `Win32PlatformOptions::installProcedure` to false and start the window procedure with this:

```cpp
if (const auto result{platform->HandleMessage(window, message, wParam, lParam)})
    return *result;
```

The application makes the process DPI aware, in its manifest or with `SetProcessDpiAwarenessContext`, and resizes its window
on `WM_DPICHANGED`. `examples/win32_support` shows both. It needs Windows 10 1703 or newer.

### OpenGL

Create the renderer while the context is current. It restores the state it changes, so it can draw in the middle of a frame.

```cpp
auto renderer{kxui::OpenGlRenderer::create({.getProcAddress = glfwGetProcAddress})};
(*renderer)->RenderDrawData((*context)->GetDrawData());
```

### Direct3D

Direct3D 11 draws into the bound render target and restores the state of the host:

```cpp
auto renderer{kxui::D3d11Renderer::create({.device = device})};
(*renderer)->RenderDrawData((*context)->GetDrawData());
```

Direct3D 12 records into a command list of the host. The formats have to match the bound render target and depth buffer.
Set your own descriptor heaps, root signature and pipeline again afterwards.

```cpp
auto renderer{kxui::D3d12Renderer::create({.device = device, .queue = queue, .colorFormat = DXGI_FORMAT_R8G8B8A8_UNORM})};
(*renderer)->RenderDrawData((*context)->GetDrawData(), commandList);
```

Both compile their shaders at startup with `d3dcompiler_47.dll`, which is part of Windows.

### Windows outside of the main window

Floating dock windows and popups can leave the main window, like the viewports of Dear ImGui. Set `instance` and
`createSurface` in `VulkanRendererInfo`, `makeCurrent` and `swapBuffers` in `OpenGlRendererInfo`, or `getWindow` in
`D3d11RendererInfo` and `D3d12RendererInfo`, then add this after the main frame:

```cpp
(*platform)->UpdateViewports();
(*renderer)->RenderViewports((*context)->GetViewports());
```

With Vulkan, keep polling while `VulkanRenderer::NeedsViewportRedraw` returns true. To turn viewports off, set
`viewports` to false in the options of the platform, such as `GlfwPlatformOptions`. They are not available when GLFW or
SDL runs on Wayland, because Wayland does not let applications position their windows. Everything then stays inside the
main window.

`DockArea::SaveLayout` and `DockArea::LoadLayout` convert the arrangement of the panels to text and back.

## Examples

There is one for every combination of window library and renderer, built when the options of both are on. The program has
the name of its folder with `kxui_` in front.

| | Vulkan | OpenGL | Direct3D |
|---|---|---|---|
| GLFW, with `-o glfw=True` | `examples/glfw_vulkan` | `examples/glfw_opengl` | `examples/glfw_d3d11`, `examples/glfw_d3d12` |
| SDL2, with `-o sdl=2` | `examples/sdl2_vulkan` | `examples/sdl2_opengl` | `examples/sdl2_d3d11`, `examples/sdl2_d3d12` |
| SDL3, with `-o sdl=3` | `examples/sdl3_vulkan` | `examples/sdl3_opengl` | `examples/sdl3_d3d11`, `examples/sdl3_d3d12` |
| Win32, with `-o win32=True` | `examples/win32_vulkan` | `examples/win32_opengl` | `examples/win32_d3d11`, `examples/win32_d3d12` |

They all show the same demo of every widget and layout feature, similar to the Dear ImGui demo window. The pages for
nodes, gizmos and charts appear when those options are on. Its code is in `examples/demo_ui`. The examples share their
device and swapchain setup in `examples/vulkan_support`, `examples/d3d11_support` and `examples/d3d12_support`, and those for
Win32 their window in `examples/win32_support`.
