find_package(GTest REQUIRED CONFIG)

add_executable(kxui_tests AnimationTest.cpp ContextTest.cpp InspectorTest.cpp LogTest.cpp PainterTest.cpp PropertyGridTest.cpp
        TableTest.cpp Utf8Test.cpp WidgetsTest.cpp)
kxui_configure_target(kxui_tests)
target_include_directories(kxui_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_definitions(kxui_tests PRIVATE
        KXUI_TEST_FONT="${PROJECT_SOURCE_DIR}/examples/demo_ui/assets/Inter-Regular.ttf"
)
target_link_libraries(kxui_tests PRIVATE kxui::core GTest::gtest_main)

if(KXUI_BUILD_GIZMO)
    target_sources(kxui_tests PRIVATE GizmoTest.cpp)
    target_link_libraries(kxui_tests PRIVATE kxui::gizmo)
endif()

if(KXUI_BUILD_NODES)
    target_sources(kxui_tests PRIVATE NodeEditorTest.cpp)
    target_link_libraries(kxui_tests PRIVATE kxui::nodes)
endif()

if(KXUI_BUILD_CHARTS)
    target_sources(kxui_tests PRIVATE ChartTest.cpp)
    target_link_libraries(kxui_tests PRIVATE kxui::charts)
endif()

include(GoogleTest)
gtest_discover_tests(kxui_tests)

# Renders widgets without a GPU and compares them with the images in visual/references.
find_package(stb REQUIRED CONFIG)

add_executable(kxui_visual_tests
        visual/Image.cpp
        visual/PainterScenes.cpp
        visual/PopupScenes.cpp
        visual/RendererTest.cpp
        visual/SoftwareRenderer.cpp
        visual/VisualTest.cpp
        visual/WidgetScenes.cpp
)
kxui_configure_target(kxui_visual_tests)
target_compile_definitions(kxui_visual_tests PRIVATE
        KXUI_TEST_FONT="${PROJECT_SOURCE_DIR}/examples/demo_ui/assets/Inter-Regular.ttf"
        KXUI_REFERENCE_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/visual/references"
        KXUI_OUTPUT_FOLDER="${CMAKE_CURRENT_BINARY_DIR}/visual"
        # For std::getenv.
        $<$<CXX_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>
)
target_link_libraries(kxui_visual_tests PRIVATE kxui::core GTest::gtest_main stb::stb)

if(KXUI_BUILD_GIZMO)
    target_sources(kxui_visual_tests PRIVATE visual/GizmoScenes.cpp)
    target_link_libraries(kxui_visual_tests PRIVATE kxui::gizmo)
endif()

if(KXUI_BUILD_NODES)
    target_sources(kxui_visual_tests PRIVATE visual/NodeScenes.cpp)
    target_link_libraries(kxui_visual_tests PRIVATE kxui::nodes)
endif()

if(KXUI_BUILD_CHARTS)
    target_sources(kxui_visual_tests PRIVATE visual/ChartScenes.cpp)
    target_link_libraries(kxui_visual_tests PRIVATE kxui::charts)
endif()

gtest_discover_tests(kxui_visual_tests PROPERTIES LABELS visual)
