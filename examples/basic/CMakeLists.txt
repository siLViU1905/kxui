add_executable(kxui_basic
        src/DemoEditorPages.cpp
        src/DemoUi.cpp
        src/Main.cpp
        src/Swapchain.cpp
        src/VulkanContext.cpp
        src/Window.cpp
)
kxui_configure_target(kxui_basic)
target_compile_definitions(kxui_basic PRIVATE
        VULKAN_HPP_NO_EXCEPTIONS
        VULKAN_HPP_USE_STD_EXPECTED
        VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS
)
target_link_libraries(kxui_basic PRIVATE kxui::glfw kxui::vulkan)

add_custom_command(TARGET kxui_basic POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:kxui_basic>/assets"
        VERBATIM
)
