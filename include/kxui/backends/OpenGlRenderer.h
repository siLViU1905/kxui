#pragma once

#include <functional>
#include <memory>
#include <span>

#include "kxui/Core.h"
#include "kxui/DrawData.h"

namespace kxui
{
    using GlFunction = void (*)();

    struct OpenGlRendererInfo
    {
        // Looks up OpenGL functions, for example glfwGetProcAddress.
        GlFunction (*getProcAddress)(const char* name){};

        // Only needed for RenderViewports. The context of every viewport has to share objects with the main one.
        std::function<void(ViewportId)> makeCurrent;
        std::function<void(ViewportId)> swapBuffers;
    };

    // Needs OpenGL 3.3 or newer. The main context must be current during every call, including destruction.
    class OpenGlRenderer
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(OpenGlRenderer)
        ~OpenGlRenderer();

        static Result<std::unique_ptr<OpenGlRenderer>> create(const OpenGlRendererInfo& info);

        // Uploads tightly packed 8 bit RGBA pixels with straight alpha.
        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        // Uses a 2D texture owned by the host. The name is the one from glGenTextures.
        Result<TextureId> AddTexture(uint32_t name);
        Result<void>      RemoveTexture(TextureId texture);

        // Draws into the bound framebuffer and restores the state it changes.
        void RenderDrawData(const DrawData& drawData);
        // Draws and presents everything outside of the main window, then makes the main context current again.
        void RenderViewports(std::span<const Viewport> viewports);

    private:
        class Impl;

        explicit OpenGlRenderer(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> mImpl;
    };
}
