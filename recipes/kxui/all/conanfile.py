import os

from conan import ConanFile
from conan.errors import ConanInvalidConfiguration
from conan.tools.build import check_min_cppstd
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout
from conan.tools.files import copy, get, rm, rmdir
from conan.tools.scm import Version

required_conan_version = ">=2.0.9"


class KxuiConan(ConanFile):
    name = "kxui"
    description = "Retained-mode GUI library in C++23 with GLFW, SDL, Win32, Vulkan, OpenGL and Direct3D backends"
    license = "MIT"
    url = "https://github.com/siLViU1905/kxui"
    homepage = "https://github.com/siLViU1905/kxui"
    topics = ("gui", "ui", "vulkan", "opengl", "direct3d", "glfw", "sdl", "win32")
    package_type = "static-library"
    settings = "os", "arch", "compiler", "build_type"
    # The same names and values as in the conanfile.py of the project.
    options = {
        "fPIC": [True, False],
        "glfw": [True, False],
        "sdl": ["none", "2", "3"],
        "win32": [True, False],
        "vulkan": [True, False],
        "opengl": [True, False],
        "d3d11": [True, False],
        "d3d12": [True, False],
        "nodes": [True, False],
        "gizmo": [True, False],
        "charts": [True, False],
    }
    default_options = {
        "fPIC": True,
        "glfw": False,
        "sdl": "none",
        "win32": False,
        "vulkan": False,
        "opengl": False,
        "d3d11": False,
        "d3d12": False,
        "nodes": False,
        "gizmo": False,
        "charts": False,
    }

    @property
    def _compilers_minimum_version(self):
        # The first versions with an explicit object parameter ("deducing this") and std::ranges::find_last.
        return {
            "gcc": "14",
            "clang": "19",
            "apple-clang": "17",
            "msvc": "193",
        }

    @property
    def _components(self):
        """The libraries that are built, with the components they need."""
        components = {"core": ["freetype::freetype"]}
        if self.options.glfw:
            components["glfw"] = ["core", "glfw::glfw"]
        if self.options.sdl == "2":
            components["sdl2"] = ["core", "sdl::libsdl2"]
        elif self.options.sdl == "3":
            components["sdl3"] = ["core", "sdl::sdl3"]
        if self.options.vulkan:
            components["vulkan"] = ["core", "vulkan-loader::vulkan-loader"]
        for name in ("win32", "opengl", "d3d11", "d3d12", "nodes", "gizmo", "charts"):
            if self.options.get_safe(name):
                components[name] = ["core"]
        return components

    def config_options(self):
        if self.settings.os == "Windows":
            del self.options.fPIC
        else:
            del self.options.win32
            del self.options.d3d11
            del self.options.d3d12

    def layout(self):
        cmake_layout(self, src_folder="src")

    def requirements(self):
        self.requires("freetype/2.13.2")
        # The application creates the window, so it includes the headers of the window library too.
        if self.options.glfw:
            self.requires("glfw/3.4", transitive_headers=True)
        if self.options.sdl == "2":
            self.requires("sdl/2.32.10", transitive_headers=True)
        elif self.options.sdl == "3":
            self.requires("sdl/3.4.16", transitive_headers=True)
        if self.options.vulkan:
            # kxui/backends/VulkanRenderer.h includes vulkan/vulkan.h. The headers come with the loader.
            self.requires("vulkan-loader/1.4.357.0", transitive_headers=True)

    def validate(self):
        check_min_cppstd(self, 23)

        minimum_version = self._compilers_minimum_version.get(str(self.settings.compiler))
        if minimum_version and Version(self.settings.compiler.version) < minimum_version:
            raise ConanInvalidConfiguration(
                f"{self.ref} requires C++23 features that {self.settings.compiler} has since version {minimum_version}."
            )

    def build_requirements(self):
        self.tool_requires("cmake/[>=3.25 <4]")
        if self.options.vulkan:
            # For glslc, which compiles the shaders.
            self.tool_requires("shaderc/2026.4")

    def source(self):
        get(self, **self.conan_data["sources"][self.version], strip_root=True)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.cache_variables["KXUI_BUILD_EXAMPLES"] = False
        tc.cache_variables["KXUI_BUILD_TESTS"] = False
        tc.cache_variables["KXUI_BUILD_GLFW"] = bool(self.options.glfw)
        tc.cache_variables["KXUI_BUILD_SDL2"] = self.options.sdl == "2"
        tc.cache_variables["KXUI_BUILD_SDL3"] = self.options.sdl == "3"
        for name in ("win32", "vulkan", "opengl", "d3d11", "d3d12", "nodes", "gizmo", "charts"):
            tc.cache_variables[f"KXUI_BUILD_{name.upper()}"] = bool(self.options.get_safe(name))
        tc.generate()

        deps = CMakeDeps(self)
        # The module of the vulkan-loader package does not define Vulkan::glslc. The one of CMake does, and finds the
        # headers, the loader and glslc through the paths in the toolchain.
        deps.set_property("vulkan-loader", "cmake_find_mode", "none")
        deps.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        copy(self, "LICENSE", self.source_folder, os.path.join(self.package_folder, "licenses"))
        CMake(self).install()
        # Only for packages that take Vulkan from the system.
        rmdir(self, os.path.join(self.package_folder, "cmake"))
        rm(self, "*.pdb", self.package_folder, recursive=True)

    def package_info(self):
        for name, requires in self._components.items():
            component = self.cpp_info.components[name]
            component.set_property("cmake_target_name", f"kxui::{name}")
            component.libs = [f"kxui_{name}"]
            component.requires = requires

        if self.settings.os in ("Linux", "FreeBSD"):
            self.cpp_info.components["core"].system_libs = ["m"]
            if self.options.glfw:
                self.cpp_info.components["glfw"].system_libs = ["dl"]
        if self.options.get_safe("win32"):
            self.cpp_info.components["win32"].system_libs = ["user32", "shell32", "comctl32"]
        for name in ("d3d11", "d3d12"):
            if self.options.get_safe(name):
                self.cpp_info.components[name].system_libs = [name, "dxgi", "d3dcompiler"]
