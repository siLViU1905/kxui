find_package(GTest REQUIRED CONFIG)

add_executable(kxui_tests AnimationTest.cpp ContextTest.cpp InspectorTest.cpp LogTest.cpp PainterTest.cpp TableTest.cpp Utf8Test.cpp
        WidgetsTest.cpp)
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
