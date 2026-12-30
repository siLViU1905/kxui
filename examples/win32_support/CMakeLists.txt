# The main window that the Win32 examples share. A real application brings its own.
add_library(kxui_win32_support STATIC src/Win32Window.cpp)
kxui_configure_target(kxui_win32_support)
target_include_directories(kxui_win32_support PUBLIC src)
target_link_libraries(kxui_win32_support PUBLIC kxui::win32)
