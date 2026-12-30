add_executable(kxui_win32_opengl src/Main.cpp src/WglContext.cpp)
kxui_configure_target(kxui_win32_opengl)
target_link_libraries(kxui_win32_opengl PRIVATE kxui_demo_ui kxui_win32_support kxui::opengl OpenGL::GL)
kxui_copy_demo_assets(kxui_win32_opengl)
