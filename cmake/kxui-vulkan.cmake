# Used by the Conan package. Vulkan comes from the system, so the package cannot carry its location.
find_package(Vulkan 1.3 REQUIRED)
target_link_libraries(kxui::vulkan INTERFACE Vulkan::Vulkan)
