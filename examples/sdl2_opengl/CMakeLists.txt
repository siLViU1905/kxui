add_executable(kxui_sdl2_opengl src/Main.cpp)
kxui_configure_target(kxui_sdl2_opengl)
target_link_libraries(kxui_sdl2_opengl PRIVATE kxui_demo_ui kxui::sdl2 kxui::opengl OpenGL::GL)
kxui_copy_demo_assets(kxui_sdl2_opengl)
