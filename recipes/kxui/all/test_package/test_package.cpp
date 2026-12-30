#include <cstdio>
#include <print>
#include <string_view>

#include <kxui/kxui.h>

#ifdef KXUI_TEST_GLFW
#include <kxui/backends/GlfwPlatform.h>
#endif
#ifdef KXUI_TEST_SDL2
#include <kxui/backends/Sdl2Platform.h>
#endif
#ifdef KXUI_TEST_SDL3
#include <kxui/backends/Sdl3Platform.h>
#endif
#ifdef KXUI_TEST_WIN32
#include <kxui/backends/Win32Platform.h>
#endif
#ifdef KXUI_TEST_NODES
#include <kxui/nodes/NodeEditorBuilder.h>
#endif
#ifdef KXUI_TEST_VULKAN
#include <kxui/backends/VulkanRenderer.h>
#endif
#ifdef KXUI_TEST_OPENGL
#include <kxui/backends/OpenGlRenderer.h>
#endif
#ifdef KXUI_TEST_D3D11
#include <kxui/backends/D3d11Renderer.h>
#endif
#ifdef KXUI_TEST_D3D12
#include <kxui/backends/D3d12Renderer.h>
#endif
#ifdef KXUI_TEST_GIZMO
#include <kxui/gizmo/GizmoBuilder.h>
#endif
#ifdef KXUI_TEST_CHARTS
#include <kxui/charts/ChartBuilder.h>
#endif

namespace test_package
{
    // Fails in a predictable way, so that no display or GPU is needed.
    template<typename Result>
    bool expect_error(std::string_view name, const Result& result, kxui::ErrorCode expected)
    {
        const bool passed{!result && result.error().code == expected};
        std::println("{}: {}", name, passed ? "ok" : "unexpected result");
        return passed;
    }

    // The platforms need a window. Reading the address through volatile keeps the linker from skipping the library.
    template<typename Function>
    bool expect_linked(std::string_view name, Function* function)
    {
        Function* const volatile address{function};
        std::println("{}: {}", name, address ? "ok" : "not linked");
        return address;
    }
}

int main()
{
    using test_package::expect_error;
    using test_package::expect_linked;
    constexpr auto kInvalid{kxui::ErrorCode::InvalidArgument};

    const auto root{kxui::column().Child(kxui::label("Hello")).Child(kxui::button("Button")).Build()};
    const auto context{kxui::Context::create({.fontPath = "missing.ttf"})};
    bool       passed{root->GetChildren().size() == 2 && expect_error("core", context, kxui::ErrorCode::FileNotFound)};

#ifdef KXUI_TEST_GLFW
    passed &= expect_linked("glfw", &kxui::GlfwPlatform::create);
#endif
#ifdef KXUI_TEST_SDL2
    passed &= expect_linked("sdl2", &kxui::Sdl2Platform::create);
#endif
#ifdef KXUI_TEST_SDL3
    passed &= expect_linked("sdl3", &kxui::Sdl3Platform::create);
#endif
#ifdef KXUI_TEST_WIN32
    passed &= expect_linked("win32", &kxui::Win32Platform::create);
#endif
#ifdef KXUI_TEST_NODES
    passed &= kxui::node_editor().Node({.id = 1}).Build()->GetNodes().size() == 1;
#endif
#ifdef KXUI_TEST_VULKAN
    passed &= expect_error("vulkan", kxui::VulkanRenderer::create({}), kInvalid);
#endif
#ifdef KXUI_TEST_OPENGL
    passed &= expect_error("opengl", kxui::OpenGlRenderer::create({}), kInvalid);
#endif
#ifdef KXUI_TEST_D3D11
    passed &= expect_error("d3d11", kxui::D3d11Renderer::create({}), kInvalid);
#endif
#ifdef KXUI_TEST_D3D12
    passed &= expect_error("d3d12", kxui::D3d12Renderer::create({}), kInvalid);
#endif
#ifdef KXUI_TEST_GIZMO
    passed &= expect_linked("gizmo", &kxui::to_transform) && kxui::gizmo().Build()->IsInteractive();
#endif
#ifdef KXUI_TEST_CHARTS
    passed &= kxui::chart().Line("Line", {{0., 1.}}).Build()->GetSeries().size() == 1;
#endif
    return passed ? 0 : 1;
}
