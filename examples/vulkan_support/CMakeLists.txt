# The Vulkan device and swapchain that the examples share. A real application brings its own.
add_library(kxui_vulkan_support STATIC
        src/Swapchain.cpp
        src/VulkanContext.cpp
)
kxui_configure_target(kxui_vulkan_support)
target_include_directories(kxui_vulkan_support PUBLIC src)
target_compile_definitions(kxui_vulkan_support PUBLIC
        VULKAN_HPP_NO_EXCEPTIONS
        VULKAN_HPP_USE_STD_EXPECTED
        VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS
)
target_link_libraries(kxui_vulkan_support PUBLIC kxui::vulkan)
