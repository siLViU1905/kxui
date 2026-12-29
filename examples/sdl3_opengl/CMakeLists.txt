add_executable(kxui_sdl3_opengl src/Main.cpp)
kxui_configure_target(kxui_sdl3_opengl)
target_link_libraries(kxui_sdl3_opengl PRIVATE kxui_demo_ui kxui::sdl3 kxui::opengl OpenGL::GL)
kxui_copy_demo_assets(kxui_sdl3_opengl)
