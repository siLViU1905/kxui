# kxui

A retained-mode GUI library in C++23. It plugs into an existing application the way Dear ImGui does: the host keeps
its window, Vulkan device and main loop.

| Target | Contents |
|---|---|
| `kxui::core` | Widgets, layout, animations, input, font atlas. No GLFW or Vulkan. |
| `kxui::glfw` | `GlfwPlatform` |
| `kxui::vulkan` | `VulkanRenderer`, for a render pass or dynamic rendering |

Widgets:

- **Content:** `Label`, `Image`, `Icon`, `ProgressBar`
- **Input:** `Button`, `Checkbox`, `RadioGroup`, `Dropdown`, `TextInput`, `TextArea`, `NumberInput`, `Slider`,
  `ColorPicker`, `ColorEdit`
- **Structure:** `Row`, `Column`, `ScrollView`, `Splitter`, `Tabs`, `Collapsible`, `TreeView`, `ListView`, `DockArea`
- **Popups:** `MenuBar`, `open_menu`, `open_message`, tooltips and custom popups through `Context`

Nothing throws. Functions that can fail return `kxui::Result<T>`, an alias for `std::expected<T, kxui::Error>`.

## Build

Requires Conan 2, CMake 3.25, Ninja and the Vulkan SDK (loader, headers and `glslc`).

```sh
conan install . -s build_type=Debug -s compiler.cppstd=23 -c tools.cmake.cmaketoolchain:generator=Ninja --build=missing
cmake --preset conan-debug
cmake --build --preset conan-debug
ctest --preset conan-debug
./build/Debug/examples/basic/kxui_basic
```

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
### Windows outside of the main window

Floating dock windows and popups can leave the main window, like the viewports of Dear ImGui. Set `instance` and
`createSurface` in `VulkanRendererInfo`, then add this after submitting the main frame:

```cpp
(*platform)->UpdateViewports();
(*renderer)->RenderViewports((*context)->GetViewports());
```

Keep polling while `VulkanRenderer::NeedsViewportRedraw` returns true. To turn viewports off, set
`GlfwPlatformOptions::viewports` to false. They are not available when GLFW runs on Wayland, because Wayland does not let
applications position their windows. Everything then stays inside the main window.

`DockArea::SaveLayout` and `DockArea::LoadLayout` convert the arrangement of the panels to text and back.

`examples/basic` is a demo of every widget and layout feature, similar to the Dear ImGui demo window.
