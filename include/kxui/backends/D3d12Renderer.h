#pragma once

#include <functional>
#include <memory>
#include <span>

#include <dxgiformat.h>

#include "kxui/Core.h"
#include "kxui/DrawData.h"

struct ID3D12CommandQueue;
struct ID3D12Device;
struct ID3D12GraphicsCommandList;
struct ID3D12Resource;

namespace kxui
{
    struct D3d12RendererInfo
    {
        ID3D12Device*       device{};
        // A direct queue, for uploads and for the windows of viewports.
        ID3D12CommandQueue* queue{};
        // Must be at least the number of frames the host lets the GPU lag behind.
        uint32_t            framesInFlight{2};
        // How many textures besides the font atlas can exist at once.
        uint32_t            maxTextures{64};

        // Of the render target and depth buffer that are bound during RenderDrawData.
        DXGI_FORMAT colorFormat{DXGI_FORMAT_R8G8B8A8_UNORM};
        DXGI_FORMAT depthFormat{DXGI_FORMAT_UNKNOWN};
        uint32_t    sampleCount{1};
        uint32_t    sampleQuality{};

        // Only needed for RenderViewports. Returns the HWND of a viewport, or null when it has no window.
        std::function<void*(ViewportId)> getWindow;
    };

    // Waits for the queue when it is destroyed. Commands of RenderDrawData must not be submitted after that.
    class D3d12Renderer
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(D3d12Renderer)
        ~D3d12Renderer();

        static Result<std::unique_ptr<D3d12Renderer>> create(const D3d12RendererInfo& info);

        // Uploads tightly packed 8 bit RGBA pixels with straight alpha. Waits for the queue.
        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        // Uses a 2D texture of the host and keeps a reference to it. It must be in the state PIXEL_SHADER_RESOURCE whenever
        // it is drawn. The format is only needed when the one of the resource is typeless.
        Result<TextureId> AddTexture(ID3D12Resource* resource, DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN);
        // Waits for the queue. The texture must not be used by commands that are recorded but not submitted.
        Result<void>      RemoveTexture(TextureId texture);

        // Records into a command list that has its render target set. Call once per frame. Replaces the descriptor heaps, the
        // root signature and the rest of the pipeline state, so the host has to set its own again afterwards.
        // Submits to the queue and waits when the font texture changed.
        Result<void> RenderDrawData(const DrawData& drawData, ID3D12GraphicsCommandList* commandList);

        // Draws and presents everything outside of the main window. Call it after the main frame was submitted, in every
        // iteration of the main loop, so that closed viewports release their windows.
        Result<void> RenderViewports(std::span<const Viewport> viewports);

    private:
        class Impl;

        explicit D3d12Renderer(std::unique_ptr<Impl> impl);

        std::unique_ptr<Impl> mImpl;
    };
}
