# The user interface that every example shows with its own backends.
add_library(kxui_demo_ui STATIC
        src/DemoEditorPages.cpp
        src/DemoUi.cpp
)
kxui_configure_target(kxui_demo_ui)
target_include_directories(kxui_demo_ui PUBLIC src)
target_link_libraries(kxui_demo_ui PUBLIC kxui::core)
if(KXUI_BUILD_GIZMO)
    target_sources(kxui_demo_ui PRIVATE src/DemoGizmoPage.cpp)
    target_link_libraries(kxui_demo_ui PRIVATE kxui::gizmo)
    target_compile_definitions(kxui_demo_ui PRIVATE KXUI_DEMO_GIZMO)
endif()

if(KXUI_BUILD_NODES)
    target_sources(kxui_demo_ui PRIVATE src/DemoNodesPage.cpp)
    target_link_libraries(kxui_demo_ui PRIVATE kxui::nodes)
    target_compile_definitions(kxui_demo_ui PRIVATE KXUI_DEMO_NODES)
endif()

if(KXUI_BUILD_CHARTS)
    target_sources(kxui_demo_ui PRIVATE src/DemoChartsPage.cpp)
    target_link_libraries(kxui_demo_ui PRIVATE kxui::charts)
    target_compile_definitions(kxui_demo_ui PRIVATE KXUI_DEMO_CHARTS)
endif()

function(kxui_copy_demo_assets target)
    add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PROJECT_SOURCE_DIR}/examples/demo_ui/assets"
            "$<TARGET_FILE_DIR:${target}>/assets"
            VERBATIM
    )
endfunction()
