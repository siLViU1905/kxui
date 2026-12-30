#pragma once

#include <memory>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <d3d11.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <kxui/backends/D3d11Renderer.h>

namespace d3d11_support
{
    // A device together with the swapchain of the main window.
    class D3d11Window
    {
    public:
        KXUI_DECLARE_NON_COPYABLE_NON_MOVABLE(D3d11Window)
        ~D3d11Window() = default;

        static kxui::Result<std::unique_ptr<D3d11Window>> create(HWND window);

        // The renderer takes the rest of the settings from info.
        kxui::Result<std::unique_ptr<kxui::D3d11Renderer>> CreateRenderer(kxui::D3d11RendererInfo info) const;

        kxui::Result<void> Draw(kxui::D3d11Renderer& renderer, const kxui::DrawData& drawData);

    private:
        explicit D3d11Window(HWND window);

        kxui::Result<void> CreateDevice();
        kxui::Result<void> CreateSwapchain();
        kxui::Result<void> Resize(UINT width, UINT height);

        HWND                                           mWindow;
        Microsoft::WRL::ComPtr<ID3D11Device>           mDevice;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext>    mContext;
        Microsoft::WRL::ComPtr<IDXGISwapChain1>        mSwapchain;
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> mTarget;
        UINT                                           mWidth;
        UINT                                           mHeight;
    };
}
