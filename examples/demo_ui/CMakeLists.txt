# The user interface that every example shows with its own backends.
add_library(kxui_demo_ui STATIC
        src/DemoEditorPages.cpp
        src/DemoUi.cpp
)
kxui_configure_target(kxui_demo_ui)
target_include_directories(kxui_demo_ui PUBLIC src)
target_link_libraries(kxui_demo_ui PUBLIC kxui::core)

function(kxui_copy_demo_assets target)
    add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PROJECT_SOURCE_DIR}/examples/demo_ui/assets"
            "$<TARGET_FILE_DIR:${target}>/assets"
            VERBATIM
    )
endfunction()
