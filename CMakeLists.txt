cmake_minimum_required(VERSION 3.25)
project(kxui VERSION 0.1.0 LANGUAGES C CXX)

option(KXUI_BUILD_GLFW "Build the GLFW platform backend" ON)
option(KXUI_BUILD_VULKAN "Build the Vulkan renderer backend" ON)
option(KXUI_BUILD_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
option(KXUI_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

function(kxui_configure_target target)
    target_compile_features(${target} PUBLIC cxx_std_23)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /wd4100 /permissive- /utf-8 /EHs-c-)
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
        src/Context.cpp
        src/FontAtlas.cpp
        src/LayoutContext.cpp
        src/Painter.cpp
        src/Utf8.cpp
        src/widgets/Button.cpp
        src/widgets/Container.cpp
        src/widgets/Label.cpp
        src/widgets/LinearLayout.cpp
        src/widgets/Widget.cpp
)
add_library(kxui::core ALIAS kxui_core)
kxui_configure_target(kxui_core)
target_include_directories(kxui_core PUBLIC include PRIVATE src)
target_link_libraries(kxui_core PRIVATE Freetype::Freetype)

if(KXUI_BUILD_GLFW)
    find_package(glfw3 REQUIRED CONFIG)

    add_library(kxui_glfw STATIC src/backends/GlfwPlatform.cpp)
    add_library(kxui::glfw ALIAS kxui_glfw)
    kxui_configure_target(kxui_glfw)
    target_link_libraries(kxui_glfw PUBLIC kxui::core glfw)
endif()

if(KXUI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
