add_executable(kxui_opengl_demo src/Main.cpp)
kxui_configure_target(kxui_opengl_demo)
target_link_libraries(kxui_opengl_demo PRIVATE kxui_demo_ui kxui::glfw kxui::opengl OpenGL::GL)
kxui_copy_demo_assets(kxui_opengl_demo)
