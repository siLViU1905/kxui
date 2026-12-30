# The Direct3D 11 device and swapchain that the examples share. A real application brings its own.
add_library(kxui_d3d11_support STATIC src/D3d11Window.cpp)
kxui_configure_target(kxui_d3d11_support)
target_include_directories(kxui_d3d11_support PUBLIC src)
target_link_libraries(kxui_d3d11_support PUBLIC kxui::d3d11)
