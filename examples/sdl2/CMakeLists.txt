add_executable(kxui_sdl2_demo src/Main.cpp)
kxui_configure_target(kxui_sdl2_demo)
target_link_libraries(kxui_sdl2_demo PRIVATE kxui_demo_ui kxui::sdl2 kxui::opengl OpenGL::GL)
kxui_copy_demo_assets(kxui_sdl2_demo)
