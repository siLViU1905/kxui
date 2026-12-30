import os

from conan import ConanFile
from conan.tools.build import can_run
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout


class KxuiTest(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps"

    def requirements(self):
        self.requires(self.tested_reference_str)

    def layout(self):
        cmake_layout(self)

    def generate(self):
        options = self.dependencies["kxui"].options
        backends = [name for name in ("glfw", "win32", "nodes", "vulkan", "opengl", "d3d11", "d3d12") if options.get_safe(name)]
        if options.sdl != "none":
            backends.append(f"sdl{options.sdl}")
        if options.gizmo:
            backends.append("gizmo")
        if options.charts:
            backends.append("charts")

        tc = CMakeToolchain(self)
        tc.cache_variables["KXUI_TEST_BACKENDS"] = ";".join(backends)
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def test(self):
        if can_run(self):
            self.run(os.path.join(self.cpp.build.bindir, "test_package"), env="conanrun")
