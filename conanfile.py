import os

from conan import ConanFile
from conan.tools.build import can_run, check_min_cppstd
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout
from conan.tools.files import copy


class Kxui(ConanFile):
    name = "kxui"
    version = "1.3"
    license = "MIT"
    description = "Retained-mode GUI library in C++23 with GLFW, SDL, Win32, Vulkan, OpenGL and Direct3D backends"
    topics = ("gui", "ui", "vulkan", "opengl", "direct3d", "glfw", "sdl", "win32")

    package_type = "static-library"
    settings = "os", "compiler", "build_type", "arch"
    options = {
        # Build
        "fPIC": [True, False],
        # Window libraries. Conan cannot install both versions of SDL together, because they are the same package.
        # Win32 needs none of them and is removed on other systems than Windows.
        "glfw": [True, False],
        "sdl": ["none", "2", "3"],
        "win32": [True, False],
        # Renderers. Direct3D is removed on other systems than Windows.
        "vulkan": [True, False],
        "opengl": [True, False],
        "d3d11": [True, False],
        "d3d12": [True, False],
        # Modules
        "nodes": [True, False],
        "gizmo": [True, False],
        "charts": [True, False],
        # Development. Does not change the package.
        "tests": [True, False],
    }
    default_options = {
        # Build
        "fPIC": True,
        # Window libraries
        "glfw": False,
        "sdl": "none",
        "win32": False,
        # Renderers
        "vulkan": False,
        "opengl": False,
        "d3d11": False,
        "d3d12": False,
        # Modules
        "nodes": False,
        "gizmo": False,
        "charts": False,
        # Development
        "tests": False,
        # Dependencies
        "freetype/*:with_png": False,
        "freetype/*:with_zlib": False,
        "freetype/*:with_bzip2": False,
        "freetype/*:with_brotli": False,
    }

    # The tests need the font of the demo.
    exports_sources = "CMakeLists.txt", "LICENSE", "cmake/*", "include/*", "src/*", "tests/*", "examples/demo_ui/assets/*"

    def config_options(self):
        if self.settings.os == "Windows":
            del self.options.fPIC
        else:
            del self.options.win32
            del self.options.d3d11
            del self.options.d3d12

    def validate(self):
        check_min_cppstd(self, 23)

    def requirements(self):
        self.requires("freetype/2.13.2")
        if self.options.glfw:
            self.requires("glfw/3.4")
        if self.options.sdl == "2":
            self.requires("sdl/2.32.10")
        elif self.options.sdl == "3":
            self.requires("sdl/3.4.16")

    def build_requirements(self):
        if not self.options.tests:
            return
        self.test_requires("gtest/1.17.0")
        # Reads and writes the images of the visual tests.
        self.test_requires("stb/cci.20240531")

    def layout(self):
        cmake_layout(self)

        # Lets other projects use this folder directly after `conan editable add .`.
        for component in self._components():
            self.cpp.source.components[component].includedirs = ["include"]
            self.cpp.build.components[component].libdirs = ["."]

    def generate(self):
        CMakeDeps(self).generate()

        tc = CMakeToolchain(self)
        tc.cache_variables["KXUI_BUILD_GLFW"] = bool(self.options.glfw)
        tc.cache_variables["KXUI_BUILD_SDL2"] = self.options.sdl == "2"
        tc.cache_variables["KXUI_BUILD_SDL3"] = self.options.sdl == "3"
        tc.cache_variables["KXUI_BUILD_WIN32"] = bool(self.options.get_safe("win32"))
        tc.cache_variables["KXUI_BUILD_NODES"] = bool(self.options.nodes)
        tc.cache_variables["KXUI_BUILD_VULKAN"] = bool(self.options.vulkan)
        tc.cache_variables["KXUI_BUILD_OPENGL"] = bool(self.options.opengl)
        tc.cache_variables["KXUI_BUILD_D3D11"] = bool(self.options.get_safe("d3d11"))
        tc.cache_variables["KXUI_BUILD_D3D12"] = bool(self.options.get_safe("d3d12"))
        tc.cache_variables["KXUI_BUILD_GIZMO"] = bool(self.options.gizmo)
        tc.cache_variables["KXUI_BUILD_CHARTS"] = bool(self.options.charts)
        tc.cache_variables["KXUI_BUILD_TESTS"] = bool(self.options.tests)
        tc.generate()

    def build(self):
        run_tests = bool(self.options.tests) and not self.conf.get("tools.build:skip_test", default=False, check_type=bool)

        cmake = CMake(self)
        cmake.configure(variables={"KXUI_BUILD_EXAMPLES": False, "KXUI_BUILD_TESTS": run_tests})
        cmake.build()
        if run_tests and can_run(self):
            cmake.ctest(cli_args=["--output-on-failure"])

    def package_id(self):
        del self.info.options.tests

    def package(self):
        copy(self, "LICENSE", self.source_folder, os.path.join(self.package_folder, "licenses"))
        CMake(self).install()

    def package_info(self):
        for name, requires in self._components().items():
            component = self.cpp_info.components[name]
            component.set_property("cmake_target_name", f"kxui::{name}")
            component.libs = [f"kxui_{name}"]
            component.requires = requires

        if self.options.glfw and self.settings.os in ("Linux", "FreeBSD"):
            self.cpp_info.components["glfw"].system_libs = ["dl"]
        if self.options.get_safe("win32"):
            self.cpp_info.components["win32"].system_libs = ["user32", "shell32", "comctl32"]
        for name in ("d3d11", "d3d12"):
            if self.options.get_safe(name):
                self.cpp_info.components[name].system_libs = [name, "dxgi", "d3dcompiler"]
        if self.options.vulkan:
            module = os.path.join("cmake", "kxui-vulkan.cmake")
            # Conan ignores this property on components.
            self.cpp_info.set_property("cmake_build_modules", [module])

    def _components(self):
        """The libraries that are built, with the components they need."""
        components = {"core": ["freetype::freetype"]}
        if self.options.glfw:
            components["glfw"] = ["core", "glfw::glfw"]
        if self.options.sdl == "2":
            components["sdl2"] = ["core", "sdl::libsdl2"]
        elif self.options.sdl == "3":
            components["sdl3"] = ["core", "sdl::sdl3"]
        if self.options.nodes:
            components["nodes"] = ["core"]
        if self.options.vulkan:
            components["vulkan"] = ["core"]
        if self.options.opengl:
            components["opengl"] = ["core"]
        if self.options.gizmo:
            components["gizmo"] = ["core"]
        if self.options.charts:
            components["charts"] = ["core"]
        for name in ("win32", "d3d11", "d3d12"):
            if self.options.get_safe(name):
                components[name] = ["core"]
        return components
