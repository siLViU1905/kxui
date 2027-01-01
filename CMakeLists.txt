cmake_minimum_required(VERSION 3.25)
project(kxui VERSION 1.3 LANGUAGES C CXX)

option(KXUI_BUILD_GLFW "Build the GLFW platform backend" OFF)
option(KXUI_BUILD_SDL2 "Build the SDL2 platform backend" OFF)
option(KXUI_BUILD_SDL3 "Build the SDL3 platform backend" OFF)
option(KXUI_BUILD_WIN32 "Build the platform backend for plain Win32 windows, only on Windows" OFF)
option(KXUI_BUILD_VULKAN "Build the Vulkan renderer backend" OFF)
option(KXUI_BUILD_OPENGL "Build the OpenGL 3.3 renderer backend" OFF)
option(KXUI_BUILD_D3D11 "Build the Direct3D 11 renderer backend, only on Windows" OFF)
option(KXUI_BUILD_D3D12 "Build the Direct3D 12 renderer backend, only on Windows" OFF)
option(KXUI_BUILD_GIZMO "Build the handles for moving, rotating and scaling objects in a 3D view" OFF)
option(KXUI_BUILD_NODES "Build the node editor" OFF)
option(KXUI_BUILD_CHARTS "Build the charts" OFF)
option(KXUI_BUILD_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
option(KXUI_BUILD_TESTS "Build the tests" OFF)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# CMake enables exceptions by default with MSVC. Every target turns them off in
# kxui_configure_target, and the compiler warns (D9025) when it gets both flags.
if(MSVC)
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

include(GNUInstallDirs)

function(kxui_configure_target target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    # Private, because an application gets the logging of the library it links, not of its own configuration.
    target_compile_definitions(${target} PRIVATE $<$<CONFIG:Debug>:KXUI_LOG_ENABLED>)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /wd4100 /permissive- /utf-8 /bigobj /EHs-c-)
        target_compile_definitions(${target} PRIVATE NOMINMAX _HAS_EXCEPTIONS=0)
    else()
        target_compile_options(${target} PRIVATE
                -Wall
                -Wextra
                -Wno-unused-parameter
                -Wno-missing-field-initializers
                -fno-exceptions
        )
    endif()
endfunction()

find_package(freetype REQUIRED CONFIG)

add_library(kxui_core STATIC
        src/Animation.cpp
        src/Context.cpp
        src/FontAtlas.cpp
        src/Hsv.cpp
        src/Input.cpp
        src/Inspector.cpp
        src/LayoutContext.cpp
        src/Log.cpp
        src/Menu.cpp
        src/Painter.cpp
        src/Search.cpp
        src/TextEditor.cpp
        src/Utf8.cpp
        src/backends/ViewportWindows.cpp
        src/widgets/Button.cpp
        src/widgets/Checkbox.cpp
        src/widgets/Collapsible.cpp
        src/widgets/ColorEdit.cpp
        src/widgets/ColorField.cpp
        src/widgets/ColorPicker.cpp
        src/widgets/Container.cpp
        src/widgets/Control.cpp
        src/widgets/DockArea.cpp
        src/widgets/DockLayout.cpp
        src/widgets/DockWindowFrame.cpp
        src/widgets/Dropdown.cpp
        src/widgets/Grid.cpp
        src/widgets/Icon.cpp
        src/widgets/Image.cpp
        src/widgets/Label.cpp
        src/widgets/LinearLayout.cpp
        src/widgets/ListView.cpp
        src/widgets/MenuBar.cpp
        src/widgets/MenuRow.cpp
        src/widgets/NumberInput.cpp
        src/widgets/OptionItem.cpp
        src/widgets/PopupFrame.cpp
        src/widgets/ProgressBar.cpp
        src/widgets/PropertyGrid.cpp
        src/widgets/RadioGroup.cpp
        src/widgets/ScrollBar.cpp
        src/widgets/ScrollView.cpp
        src/widgets/SearchList.cpp
        src/widgets/Slider.cpp
        src/widgets/SplitHandle.cpp
        src/widgets/Splitter.cpp
        src/widgets/TabRow.cpp
        src/widgets/TabTitle.cpp
        src/widgets/Table.cpp
        src/widgets/TableBody.cpp
        src/widgets/TableHeader.cpp
        src/widgets/TableModel.cpp
        src/widgets/Tabs.cpp
        src/widgets/TextArea.cpp
        src/widgets/TextAreaContent.cpp
        src/widgets/TextInput.cpp
        src/widgets/TextPosition.cpp
        src/widgets/ToastStack.cpp
        src/widgets/TreeView.cpp
        src/widgets/VirtualRows.cpp
        src/widgets/Widget.cpp
)
add_library(kxui::core ALIAS kxui_core)
kxui_configure_target(kxui_core)
target_include_directories(kxui_core PUBLIC include PRIVATE src)
target_link_libraries(kxui_core PRIVATE Freetype::Freetype)

if(KXUI_BUILD_GLFW)
    find_package(glfw3 REQUIRED CONFIG)

    add_library(kxui_glfw STATIC src/backends/GlfwPlatform.cpp src/backends/GlfwX11.cpp)
    add_library(kxui::glfw ALIAS kxui_glfw)
    kxui_configure_target(kxui_glfw)
    target_link_libraries(kxui_glfw PUBLIC kxui::core glfw PRIVATE ${CMAKE_DL_LIBS})
endif()

foreach(version 2 3)
    if(KXUI_BUILD_SDL${version})
        find_package(SDL${version} REQUIRED CONFIG)

        add_library(kxui_sdl${version} STATIC src/backends/Sdl${version}Platform.cpp)
        add_library(kxui::sdl${version} ALIAS kxui_sdl${version})
        kxui_configure_target(kxui_sdl${version})
        target_link_libraries(kxui_sdl${version} PUBLIC kxui::core SDL${version}::SDL${version})
    endif()
endforeach()

if(KXUI_BUILD_WIN32)
    if(NOT WIN32)
        message(FATAL_ERROR "The Win32 platform is only available on Windows")
    endif()

    add_library(kxui_win32 STATIC src/backends/Win32Platform.cpp)
    add_library(kxui::win32 ALIAS kxui_win32)
    kxui_configure_target(kxui_win32)
    target_link_libraries(kxui_win32 PUBLIC kxui::core user32 shell32 comctl32)
endif()

if(KXUI_BUILD_VULKAN)
    find_package(Vulkan 1.3 REQUIRED COMPONENTS glslc)

    set(KXUI_SHADER_OUTPUTS)
    foreach(shader kxui.vert kxui.frag)
        set(source "${CMAKE_CURRENT_SOURCE_DIR}/src/backends/shaders/${shader}")
        set(output "${CMAKE_CURRENT_BINARY_DIR}/shaders/${shader}.inc")
        add_custom_command(
                OUTPUT "${output}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
                COMMAND Vulkan::glslc -O -mfmt=num -o "${output}" "${source}"
                DEPENDS "${source}"
                COMMENT "Compiling ${shader}"
                VERBATIM
        )
        list(APPEND KXUI_SHADER_OUTPUTS "${output}")
    endforeach()

    add_library(kxui_vulkan STATIC
            src/backends/VulkanRenderer.cpp
            src/backends/VulkanSwapchain.cpp
            ${KXUI_SHADER_OUTPUTS}
    )
    add_library(kxui::vulkan ALIAS kxui_vulkan)
    kxui_configure_target(kxui_vulkan)
    target_include_directories(kxui_vulkan PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/shaders")
    target_link_libraries(kxui_vulkan PUBLIC kxui::core Vulkan::Vulkan)
endif()

if(KXUI_BUILD_OPENGL)
    add_library(kxui_opengl STATIC
            src/backends/OpenGlFunctions.cpp
            src/backends/OpenGlRenderer.cpp
            src/backends/OpenGlState.cpp
    )
    add_library(kxui::opengl ALIAS kxui_opengl)
    kxui_configure_target(kxui_opengl)
    target_link_libraries(kxui_opengl PUBLIC kxui::core)
endif()

foreach(version 11 12)
    if(KXUI_BUILD_D3D${version})
        if(NOT WIN32)
            message(FATAL_ERROR "Direct3D ${version} is only available on Windows")
        endif()

        add_library(kxui_d3d${version} STATIC src/backends/D3d${version}Renderer.cpp)
        add_library(kxui::d3d${version} ALIAS kxui_d3d${version})
        kxui_configure_target(kxui_d3d${version})
        target_link_libraries(kxui_d3d${version} PUBLIC kxui::core d3d${version} dxgi d3dcompiler)
    endif()
endforeach()

if(KXUI_BUILD_GIZMO)
    add_library(kxui_gizmo STATIC
            src/gizmo/Gizmo.cpp
            src/gizmo/GizmoView.cpp
            src/gizmo/Math.cpp
    )
    add_library(kxui::gizmo ALIAS kxui_gizmo)
    kxui_configure_target(kxui_gizmo)
    target_link_libraries(kxui_gizmo PUBLIC kxui::core)
endif()

if(KXUI_BUILD_NODES)
    add_library(kxui_nodes STATIC src/nodes/LinkPath.cpp src/nodes/NodeEditor.cpp src/nodes/NodeFrame.cpp)
    add_library(kxui::nodes ALIAS kxui_nodes)
    kxui_configure_target(kxui_nodes)
    target_link_libraries(kxui_nodes PUBLIC kxui::core)
endif()

if(KXUI_BUILD_CHARTS)
    add_library(kxui_charts STATIC src/charts/Chart.cpp src/charts/ChartScale.cpp)
    add_library(kxui::charts ALIAS kxui_charts)
    kxui_configure_target(kxui_charts)
    target_link_libraries(kxui_charts PUBLIC kxui::core)
endif()

# Installs a library with the public headers that belong to it.
function(kxui_install target)
    install(TARGETS ${target} ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    foreach(header ${ARGN})
        install(FILES "include/kxui/backends/${header}" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/kxui/backends")
    endforeach()
endfunction()

kxui_install(kxui_core)
install(DIRECTORY include/kxui DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" PATTERN backends EXCLUDE PATTERN gizmo EXCLUDE PATTERN nodes EXCLUDE PATTERN charts EXCLUDE)
if(KXUI_BUILD_GLFW)
    kxui_install(kxui_glfw GlfwPlatform.h)
endif()
if(KXUI_BUILD_SDL2)
    kxui_install(kxui_sdl2 Sdl2Platform.h)
endif()
if(KXUI_BUILD_SDL3)
    kxui_install(kxui_sdl3 Sdl3Platform.h)
endif()
if(KXUI_BUILD_WIN32)
    kxui_install(kxui_win32 Win32Platform.h)
endif()
if(KXUI_BUILD_VULKAN)
    kxui_install(kxui_vulkan VulkanRenderer.h)
    # At the same place as in the source folder, so that Conan finds it in both.
    install(FILES cmake/kxui-vulkan.cmake DESTINATION cmake)
endif()
if(KXUI_BUILD_OPENGL)
    kxui_install(kxui_opengl OpenGlRenderer.h)
endif()
if(KXUI_BUILD_D3D11)
    kxui_install(kxui_d3d11 D3d11Renderer.h)
endif()
if(KXUI_BUILD_D3D12)
    kxui_install(kxui_d3d12 D3d12Renderer.h)
endif()

if(KXUI_BUILD_GIZMO)
    kxui_install(kxui_gizmo)
    install(DIRECTORY include/kxui/gizmo DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/kxui")
endif()
if(KXUI_BUILD_NODES)
    kxui_install(kxui_nodes)
    install(DIRECTORY include/kxui/nodes DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/kxui")
endif()
if(KXUI_BUILD_CHARTS)
    kxui_install(kxui_charts)
    install(DIRECTORY include/kxui/charts DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/kxui")
endif()

if(KXUI_BUILD_EXAMPLES)
    add_subdirectory(examples/demo_ui)
    if(KXUI_BUILD_VULKAN)
        add_subdirectory(examples/vulkan_support)
    endif()
    if(KXUI_BUILD_OPENGL)
        # The examples call a few OpenGL functions themselves. The backend does not need the library.
        find_package(OpenGL REQUIRED)
    endif()

    if(KXUI_BUILD_D3D11)
        add_subdirectory(examples/d3d11_support)
    endif()
    if(KXUI_BUILD_D3D12)
        add_subdirectory(examples/d3d12_support)
    endif()

    if(KXUI_BUILD_WIN32)
        add_subdirectory(examples/win32_support)
    endif()

    # One example for every combination of the enabled backends.
    foreach(platform GLFW SDL2 SDL3 WIN32)
        foreach(renderer VULKAN OPENGL D3D11 D3D12)
            if(KXUI_BUILD_${platform} AND KXUI_BUILD_${renderer})
                string(TOLOWER "${platform}_${renderer}" example)
                add_subdirectory(examples/${example})
            endif()
        endforeach()
    endforeach()
endif()

if(KXUI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
