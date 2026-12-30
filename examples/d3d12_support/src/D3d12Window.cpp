#include "D3d12Window.h"

#include <format>
#include <string_view>
#include <utility>

namespace d3d12_support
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

        void transition(ID3D12GraphicsCommandList* commandList, ID3D12Resource* resource, D3D12_RESOURCE_STATES before,
                        D3D12_RESOURCE_STATES after)
        {
            D3D12_RESOURCE_BARRIER barrier{};
            barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barrier.Transition.pResource = resource;
            barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            barrier.Transition.StateBefore = before;
            barrier.Transition.StateAfter = after;
            commandList->ResourceBarrier(1, &barrier);
        }
    }

    D3d12Window::D3d12Window(HWND window) : mWindow(window), mFenceValue(0), mWidth(0), mHeight(0)
    {
    }

    D3d12Window::~D3d12Window()
    {
        if (mFence)
            (void)WaitIdle();
    }

    kxui::Result<std::unique_ptr<D3d12Window>> D3d12Window::create(HWND window)
    {
        std::unique_ptr<D3d12Window> result{new D3d12Window(window)};
        return result->CreateDevice()
            .and_then([&] { return result->CreateSwapchain(); })
            .and_then([&] { return result->CreateCommandObjects(); })
            .transform([&] { return std::move(result); });
    }

    kxui::Result<void> D3d12Window::CreateDevice()
    {
#ifndef NDEBUG
        // Not available when the Graphics Tools of Windows are not installed.
        if (details::ComPtr<ID3D12Debug> debug; SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))
            debug->EnableDebugLayer();
#endif
        constexpr D3D12_COMMAND_QUEUE_DESC queue{D3D12_COMMAND_LIST_TYPE_DIRECT, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
        return details::check(CreateDXGIFactory1(IID_PPV_ARGS(&mFactory)), "CreateDXGIFactory1")
            .and_then([&]
            {
                return details::check(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&mDevice)), "D3D12CreateDevice");
            })
            .and_then([&] { return details::check(mDevice->CreateCommandQueue(&queue, IID_PPV_ARGS(&mQueue)), "CreateCommandQueue"); });
    }

    kxui::Result<void> D3d12Window::CreateSwapchain()
    {
        DXGI_SWAP_CHAIN_DESC1 description{};
        description.Format = kFormat;
        description.SampleDesc.Count = 1;
        description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        description.BufferCount = kFrameCount;
        description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

        D3D12_DESCRIPTOR_HEAP_DESC targets{};
        targets.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        targets.NumDescriptors = kFrameCount;

        details::ComPtr<IDXGISwapChain1> swapchain;
        return details::check(mFactory->CreateSwapChainForHwnd(mQueue.Get(), mWindow, &description, nullptr, nullptr, &swapchain),
                              "CreateSwapChainForHwnd")
            .and_then([&] { return details::check(swapchain.As(&mSwapchain), "Querying IDXGISwapChain3"); })
            .and_then([&] { return details::check(mDevice->CreateDescriptorHeap(&targets, IID_PPV_ARGS(&mTargets)), "CreateDescriptorHeap"); });
    }

    kxui::Result<void> D3d12Window::CreateCommandObjects()
    {
        constexpr auto kType{D3D12_COMMAND_LIST_TYPE_DIRECT};

        for (auto& frame : mFrames)
        {
            const HRESULT result{mDevice->CreateCommandAllocator(kType, IID_PPV_ARGS(&frame.allocator))};
            if (auto checked{details::check(result, "CreateCommandAllocator")}; !checked)
                return checked;
        }
        return details::check(mDevice->CreateCommandList(0, kType, mFrames.front().allocator.Get(), nullptr, IID_PPV_ARGS(&mCommandList)),
                              "CreateCommandList")
            .and_then([&] { return details::check(mCommandList->Close(), "Closing a command list"); })
            .and_then([&] { return details::check(mDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&mFence)), "CreateFence"); });
    }

    kxui::Result<std::unique_ptr<kxui::D3d12Renderer>> D3d12Window::CreateRenderer(kxui::D3d12RendererInfo info) const
    {
        info.device = mDevice.Get();
        info.queue = mQueue.Get();
        info.framesInFlight = kFrameCount;
        info.colorFormat = kFormat;
        return kxui::D3d12Renderer::create(info);
    }

    kxui::Result<void> D3d12Window::WaitFor(UINT64 fenceValue) const
    {
        if (mFence->GetCompletedValue() >= fenceValue)
            return {};
        // Without an event, this blocks until the value is reached.
        return details::check(mFence->SetEventOnCompletion(fenceValue, nullptr), "Waiting for a fence");
    }

    kxui::Result<void> D3d12Window::WaitIdle()
    {
        return details::check(mQueue->Signal(mFence.Get(), ++mFenceValue), "Signaling a fence").and_then([this]
        {
            return WaitFor(mFenceValue);
        });
    }

    kxui::Result<void> D3d12Window::Resize(UINT width, UINT height)
    {
        if (width == mWidth && height == mHeight)
            return {};

        if (auto result{WaitIdle()}; !result)
            return result;
        for (auto& frame : mFrames)
            frame.buffer.Reset();
        if (auto result{details::check(mSwapchain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0), "ResizeBuffers")}; !result)
            return result;

        const UINT step{mDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV)};
        auto       target{mTargets->GetCPUDescriptorHandleForHeapStart()};
        for (UINT index{}; index < kFrameCount; ++index)
        {
            auto&         buffer{mFrames[index].buffer};
            const HRESULT result{mSwapchain->GetBuffer(index, IID_PPV_ARGS(&buffer))};
            if (auto checked{details::check(result, "IDXGISwapChain::GetBuffer")}; !checked)
                return checked;
            mDevice->CreateRenderTargetView(buffer.Get(), nullptr, target);
            target.ptr += step;
        }
        mWidth = width;
        mHeight = height;
        return {};
    }

    kxui::Result<void> D3d12Window::Draw(kxui::D3d12Renderer& renderer, const kxui::DrawData& drawData)
    {
        RECT area{};
        GetClientRect(mWindow, &area);
        // A minimized window has no size.
        if (area.right <= 0 || area.bottom <= 0)
            return {};
        if (auto result{Resize(static_cast<UINT>(area.right), static_cast<UINT>(area.bottom))}; !result)
            return result;

        const UINT index{mSwapchain->GetCurrentBackBufferIndex()};
        auto&      frame{mFrames[index]};
        return WaitFor(frame.fenceValue)
            .and_then([&] { return details::check(frame.allocator->Reset(), "Resetting a command allocator"); })
            .and_then([&] { return details::check(mCommandList->Reset(frame.allocator.Get(), nullptr), "Resetting a command list"); })
            .and_then([&]
            {
                constexpr std::array background{0.07f, 0.075f, 0.095f, 1.f};
                auto                 target{mTargets->GetCPUDescriptorHandleForHeapStart()};
                target.ptr += SIZE_T{index} * mDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

                details::transition(mCommandList.Get(), frame.buffer.Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
                mCommandList->OMSetRenderTargets(1, &target, FALSE, nullptr);
                mCommandList->ClearRenderTargetView(target, background.data(), 0, nullptr);
                return renderer.RenderDrawData(drawData, mCommandList.Get());
            })
            .and_then([&]
            {
                details::transition(mCommandList.Get(), frame.buffer.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
                return details::check(mCommandList->Close(), "Closing a command list");
            })
            .and_then([&]
            {
                ID3D12CommandList* const submitted{mCommandList.Get()};
                mQueue->ExecuteCommandLists(1, &submitted);
                return details::check(mSwapchain->Present(1, 0), "Present");
            })
            .and_then([&]
            {
                frame.fenceValue = ++mFenceValue;
                return details::check(mQueue->Signal(mFence.Get(), mFenceValue), "Signaling a fence");
            });
    }
}
