#pragma once

#include <functional>
#include <memory>
#include <span>

#include "kxui/Core.h"
#include "kxui/DrawData.h"

struct ID3D11Device;
struct ID3D11ShaderResourceView;

namespace kxui
{
    struct D3d11RendererInfo
    {
        // Needs feature level 11.0.
        ID3D11Device* device{};

        // Only needed for RenderViewports. Returns the HWND of a viewport, or null when it has no window.
        std::function<void*(ViewportId)> getWindow;
    };

    // Draws with the immediate context of the device.
    class D3d11Renderer
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(D3d11Renderer)
        ~D3d11Renderer();

        static Result<std::unique_ptr<D3d11Renderer>> create(const D3d11RendererInfo& info);

        // Uploads tightly packed 8 bit RGBA pixels with straight alpha.
        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        // Uses a 2D texture of the host and keeps a reference to it.
        Result<TextureId> AddTexture(ID3D11ShaderResourceView* view);
        Result<void>      RemoveTexture(TextureId texture);

        // Draws into the first bound render target and restores the state it changes.
        Result<void> RenderDrawData(const DrawData& drawData);
        // Draws and presents everything outside of the main window. Call it in every iteration of the main loop, so that
        // closed viewports release their windows.
        Result<void> RenderViewports(std::span<const Viewport> viewports);

    private:
        class Impl;

        explicit D3d11Renderer(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> mImpl;
    };
}
