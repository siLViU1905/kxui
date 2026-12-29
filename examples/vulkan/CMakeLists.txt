add_executable(kxui_vulkan_demo
        src/Main.cpp
        src/Swapchain.cpp
        src/VulkanContext.cpp
        src/Window.cpp
)
kxui_configure_target(kxui_vulkan_demo)
target_compile_definitions(kxui_vulkan_demo PRIVATE
        VULKAN_HPP_NO_EXCEPTIONS
        VULKAN_HPP_USE_STD_EXPECTED
        VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS
)
target_link_libraries(kxui_vulkan_demo PRIVATE kxui_demo_ui kxui::glfw kxui::vulkan)
kxui_copy_demo_assets(kxui_vulkan_demo)
