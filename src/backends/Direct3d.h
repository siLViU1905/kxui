#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include "kxui/Core.h"
#include "kxui/DrawData.h"

// What the Direct3D 11 and 12 renderers have in common. Everything is inline, so that the two libraries stay independent.
namespace kxui::details
{
    using Microsoft::WRL::ComPtr;

    // The window of a viewport always uses this format and number of buffers.
    inline constexpr DXGI_FORMAT kViewportFormat{DXGI_FORMAT_R8G8B8A8_UNORM};
    inline constexpr UINT        kViewportBuffers{2};

    inline constexpr std::string_view kHlslShaders{R"(
cbuffer Constants : register(b0)
{
    float2 displaySize;
};

Texture2D colorTexture : register(t0);
SamplerState colorSampler : register(s0);

struct Fragment
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};

Fragment vertex_main(float2 position : POSITION, float2 uv : TEXCOORD0, float4 color : COLOR0)
{
    Fragment result;
    float2 clip = position / displaySize * 2.0 - 1.0;
    result.position = float4(clip.x, -clip.y, 0.0, 1.0);
    result.uv = uv;
    result.color = color;
    return result;
}

float4 color_main(Fragment fragment) : SV_TARGET
{
    return fragment.color * colorTexture.Sample(colorSampler, fragment.uv);
}

// The font atlas only has coverage, in the red channel.
float4 coverage_main(Fragment fragment) : SV_TARGET
{
    return float4(fragment.color.rgb, fragment.color.a * colorTexture.Sample(colorSampler, fragment.uv).r);
}
)"};

    inline Result<void> check(HRESULT result, std::string_view operation)
    {
        if (SUCCEEDED(result))
            return {};
        return std::unexpected(Error{
            ErrorCode::RendererFailure, std::format("{} failed: 0x{:08X}", operation, static_cast<uint32_t>(result))
        });
    }

    inline Result<ComPtr<ID3DBlob>> compile_shader(const char* entryPoint, const char* target)
    {
        ComPtr<ID3DBlob> code;
        ComPtr<ID3DBlob> messages;
        const HRESULT    result{
            D3DCompile(kHlslShaders.data(), kHlslShaders.size(), "kxui.hlsl", nullptr, nullptr, entryPoint, target,
                       D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &messages)
        };
        if (SUCCEEDED(result))
            return code;

        const std::string reason{messages ? static_cast<const char*>(messages->GetBufferPointer()) : "unknown reason"};
        return std::unexpected(Error{ErrorCode::RendererFailure, std::format("Cannot compile {}: {}", entryPoint, reason)});
    }

    inline Vec2 get_framebuffer_size(const DrawData& drawData)
    {
        return {std::round(drawData.displaySize.x * drawData.scale), std::round(drawData.displaySize.y * drawData.scale)};
    }

    // Empty when nothing of the command would be visible.
    inline std::optional<RECT> get_scissor(const DrawCommand& command, float scale, Vec2 framebuffer)
    {
        const auto toPixel{[scale](float value, float limit)
        {
            return static_cast<LONG>(std::round(std::clamp(value * scale, 0.f, limit)));
        }};
        const auto&    clip{command.clipRect};
        const RECT scissor{
            toPixel(clip.x, framebuffer.x), toPixel(clip.y, framebuffer.y), toPixel(clip.x + clip.width, framebuffer.x),
            toPixel(clip.y + clip.height, framebuffer.y)
        };
        if (scissor.right <= scissor.left || scissor.bottom <= scissor.top || !command.indexCount)
            return std::nullopt;
        return scissor;
    }

    // The device is the queue for Direct3D 12.
    inline Result<ComPtr<IDXGISwapChain1>> create_swapchain(IDXGIFactory2* factory, IUnknown* device, HWND window, Vec2 size)
    {
        DXGI_SWAP_CHAIN_DESC1 description{};
        description.Width = static_cast<UINT>(size.x);
        description.Height = static_cast<UINT>(size.y);
        description.Format = kViewportFormat;
        description.SampleDesc.Count = 1;
        description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        description.BufferCount = kViewportBuffers;
        description.Scaling = DXGI_SCALING_STRETCH;
        description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

        ComPtr<IDXGISwapChain1> swapchain;
        return check(factory->CreateSwapChainForHwnd(device, window, &description, nullptr, nullptr, &swapchain),
                     "CreateSwapChainForHwnd")
            .transform([&]
            {
                // Alt+Enter must not turn a tooltip into a fullscreen window.
                factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
                return std::move(swapchain);
            });
    }
}
