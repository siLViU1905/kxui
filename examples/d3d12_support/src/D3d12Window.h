#pragma once

#include <array>
#include <memory>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <kxui/backends/D3d12Renderer.h>

namespace d3d12_support
{
    // A device together with the swapchain of the main window. Has to outlive the renderer.
    class D3d12Window
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(D3d12Window)
        ~D3d12Window();

        static kxui::Result<std::unique_ptr<D3d12Window>> create(HWND window);

        // The renderer takes the rest of the settings from info.
        kxui::Result<std::unique_ptr<kxui::D3d12Renderer>> CreateRenderer(kxui::D3d12RendererInfo info) const;

        kxui::Result<void> Draw(kxui::D3d12Renderer& renderer, const kxui::DrawData& drawData);

    private:
        static constexpr UINT        kFrameCount{2};
        static constexpr DXGI_FORMAT kFormat{DXGI_FORMAT_R8G8B8A8_UNORM};

        struct Frame
        {
            Microsoft::WRL::ComPtr<ID3D12Resource>         buffer;
            Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;
            UINT64                                         fenceValue{};
        };

        explicit D3d12Window(HWND window);

        kxui::Result<void> CreateDevice();
        kxui::Result<void> CreateSwapchain();
        kxui::Result<void> CreateCommandObjects();
        kxui::Result<void> Resize(UINT width, UINT height);
        kxui::Result<void> WaitFor(UINT64 fenceValue) const;
        kxui::Result<void> WaitIdle();

        HWND                                              mWindow;
        Microsoft::WRL::ComPtr<IDXGIFactory4>             mFactory;
        Microsoft::WRL::ComPtr<ID3D12Device>              mDevice;
        Microsoft::WRL::ComPtr<ID3D12CommandQueue>        mQueue;
        Microsoft::WRL::ComPtr<IDXGISwapChain3>           mSwapchain;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap>      mTargets;
        Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> mCommandList;
        Microsoft::WRL::ComPtr<ID3D12Fence>               mFence;
        std::array<Frame, kFrameCount>                    mFrames;
        UINT64                                            mFenceValue;
        UINT                                              mWidth;
        UINT                                              mHeight;
    };
}
