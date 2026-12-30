#include "D3d11Window.h"

#include <array>
#include <format>
#include <string_view>
#include <utility>

namespace d3d11_support
{
    namespace details
    {
        using Microsoft::WRL::ComPtr;

        kxui::Result<void> check(HRESULT result, std::string_view operation)
        {
            if (SUCCEEDED(result))
                return {};
            return std::unexpected(kxui::Error{
                kxui::ErrorCode::RendererFailure, std::format("{} failed: 0x{:08X}", operation, static_cast<uint32_t>(result))
            });
        }
    }

    D3d11Window::D3d11Window(HWND window) : mWindow(window), mWidth(0), mHeight(0)
    {
    }

    kxui::Result<std::unique_ptr<D3d11Window>> D3d11Window::create(HWND window)
    {
        std::unique_ptr<D3d11Window> result{new D3d11Window(window)};
        return result->CreateDevice().and_then([&] { return result->CreateSwapchain(); }).transform([&] { return std::move(result); });
    }

    kxui::Result<void> D3d11Window::CreateDevice()
    {
        const auto createDevice{[this](UINT flags)
        {
            constexpr D3D_FEATURE_LEVEL level{D3D_FEATURE_LEVEL_11_0};
            return D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, &level, 1, D3D11_SDK_VERSION, &mDevice, nullptr,
                                     &mContext);
        }};
#ifndef NDEBUG
        // Fails when the Graphics Tools of Windows are not installed.
        if (SUCCEEDED(createDevice(D3D11_CREATE_DEVICE_DEBUG)))
            return {};
#endif
        return details::check(createDevice(0), "D3D11CreateDevice");
    }

    kxui::Result<void> D3d11Window::CreateSwapchain()
    {
        DXGI_SWAP_CHAIN_DESC1 description{};
        description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        description.SampleDesc.Count = 1;
        description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        description.BufferCount = 2;
        description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

        details::ComPtr<IDXGIDevice>   device;
        details::ComPtr<IDXGIAdapter>  adapter;
        details::ComPtr<IDXGIFactory2> factory;
        return details::check(mDevice.As(&device), "Querying IDXGIDevice")
            .and_then([&] { return details::check(device->GetAdapter(&adapter), "IDXGIDevice::GetAdapter"); })
            .and_then([&] { return details::check(adapter->GetParent(IID_PPV_ARGS(&factory)), "Querying IDXGIFactory2"); })
            .and_then([&]
            {
                return details::check(factory->CreateSwapChainForHwnd(mDevice.Get(), mWindow, &description, nullptr, nullptr, &mSwapchain),
                                      "CreateSwapChainForHwnd");
            });
    }

    kxui::Result<std::unique_ptr<kxui::D3d11Renderer>> D3d11Window::CreateRenderer(kxui::D3d11RendererInfo info) const
    {
        info.device = mDevice.Get();
        return kxui::D3d11Renderer::create(info);
    }

    kxui::Result<void> D3d11Window::Resize(UINT width, UINT height)
    {
        if (mTarget && width == mWidth && height == mHeight)
            return {};

        mContext->OMSetRenderTargets(0, nullptr, nullptr);
        mTarget.Reset();
        details::ComPtr<ID3D11Texture2D> buffer;
        return details::check(mSwapchain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0), "ResizeBuffers")
            .and_then([&] { return details::check(mSwapchain->GetBuffer(0, IID_PPV_ARGS(&buffer)), "IDXGISwapChain::GetBuffer"); })
            .and_then([&]
            {
                return details::check(mDevice->CreateRenderTargetView(buffer.Get(), nullptr, &mTarget), "CreateRenderTargetView");
            })
            .transform([&]
            {
                mWidth = width;
                mHeight = height;
            });
    }

    kxui::Result<void> D3d11Window::Draw(kxui::D3d11Renderer& renderer, const kxui::DrawData& drawData)
    {
        RECT area{};
        GetClientRect(mWindow, &area);
        // A minimized window has no size.
        if (area.right <= 0 || area.bottom <= 0)
            return {};
        if (auto result{Resize(static_cast<UINT>(area.right), static_cast<UINT>(area.bottom))}; !result)
            return result;

        constexpr std::array background{0.07f, 0.075f, 0.095f, 1.f};
        mContext->ClearRenderTargetView(mTarget.Get(), background.data());
        // Presenting unbinds the target, so it has to be set for every frame.
        mContext->OMSetRenderTargets(1, mTarget.GetAddressOf(), nullptr);
        return renderer.RenderDrawData(drawData).and_then([&] { return details::check(mSwapchain->Present(1, 0), "Present"); });
    }
}
