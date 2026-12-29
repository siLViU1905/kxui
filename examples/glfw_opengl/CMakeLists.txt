add_executable(kxui_glfw_opengl src/Main.cpp)
kxui_configure_target(kxui_glfw_opengl)
target_link_libraries(kxui_glfw_opengl PRIVATE kxui_demo_ui kxui::glfw kxui::opengl OpenGL::GL)
kxui_copy_demo_assets(kxui_glfw_opengl)
