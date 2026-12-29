from conan import ConanFile
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout


class Kxui(ConanFile):
    name = "kxui"
    version = "0.1.0"
    settings = "os", "compiler", "build_type", "arch"

    options = {
        "glfw": [True, False],
        # Conan cannot install both versions together, because they are the same package.
        "sdl": ["none", "2", "3"],
        "vulkan": [True, False],
        "opengl": [True, False],
        "examples": [True, False],
    }
    default_options = {
        "glfw": True,
        "sdl": "none",
        "vulkan": True,
        "opengl": True,
        "examples": True,
        "freetype/*:with_png": False,
        "freetype/*:with_zlib": False,
        "freetype/*:with_bzip2": False,
        "freetype/*:with_brotli": False,
    }

    def requirements(self):
        self.requires("freetype/2.13.2")
        if self.options.glfw:
            self.requires("glfw/3.4")
        if self.options.sdl == "2":
            self.requires("sdl/2.32.10")
        elif self.options.sdl == "3":
            self.requires("sdl/3.4.16")

    def build_requirements(self):
        self.test_requires("gtest/1.17.0")

    def layout(self):
        cmake_layout(self)

    def generate(self):
        CMakeDeps(self).generate()

        tc = CMakeToolchain(self)
        tc.cache_variables["KXUI_BUILD_GLFW"] = bool(self.options.glfw)
        tc.cache_variables["KXUI_BUILD_SDL2"] = self.options.sdl == "2"
        tc.cache_variables["KXUI_BUILD_SDL3"] = self.options.sdl == "3"
        tc.cache_variables["KXUI_BUILD_VULKAN"] = bool(self.options.vulkan)
        tc.cache_variables["KXUI_BUILD_OPENGL"] = bool(self.options.opengl)
        tc.cache_variables["KXUI_BUILD_EXAMPLES"] = bool(self.options.examples)
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
        cmake.ctest()
