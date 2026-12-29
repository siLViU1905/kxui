find_package(GTest REQUIRED CONFIG)

add_executable(kxui_tests Utf8Test.cpp)
kxui_configure_target(kxui_tests)
target_include_directories(kxui_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(kxui_tests PRIVATE kxui::core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(kxui_tests)
