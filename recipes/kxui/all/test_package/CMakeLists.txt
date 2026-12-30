cmake_minimum_required(VERSION 3.25)
project(test_package LANGUAGES CXX)

find_package(kxui REQUIRED CONFIG)

add_executable(test_package test_package.cpp)
target_compile_features(test_package PRIVATE cxx_std_23)
target_link_libraries(test_package PRIVATE kxui::core)
foreach(backend ${KXUI_TEST_BACKENDS})
    string(TOUPPER ${backend} name)
    target_link_libraries(test_package PRIVATE kxui::${backend})
    target_compile_definitions(test_package PRIVATE KXUI_TEST_${name})
endforeach()
