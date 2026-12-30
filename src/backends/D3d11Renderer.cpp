#include "kxui/backends/D3d11Renderer.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <unordered_map>

#include "../Log.h"
#include "Direct3d.h"

#include <d3d11_1.h>

namespace kxui
{
    class D3d11Renderer::Impl
    {
    public:
        explicit Impl(const D3d11RendererInfo& info) : mInfo(info), mFontVersion(0), mNextTexture(1)
        {
        }

        ~Impl();

        Result<void> Initialize();

        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        Result<TextureId> AddTexture(ID3D11ShaderResourceView* view);
        Result<void>      RemoveTexture(TextureId texture);

        Result<void> RenderToBoundTarget(const DrawData& drawData);
        Result<void> RenderViewports(std::span<const Viewport> viewports);

    private:
        template<typename T>
        using ComPtr = details::ComPtr<T>;

        struct Buffer
        {
            ComPtr<ID3D11Buffer> buffer;
            size_t               size{};
        };

        struct Output
        {
            ComPtr<IDXGISwapChain1> swapchain;
            Vec2                    size;
            // The version of the content that the window shows.
            uint64_t                version{};
        };

        Result<void> CreateShaders();
        Result<void> CreateStates();
        Result<void> CreateViewportFactory();
        Result<void> Write(Buffer& target, const void* data, size_t size, UINT bindFlags);
        Result<void> Render(const DrawData& drawData, ID3D11RenderTargetView* target);
        Result<void> RenderOutput(Output& output, const Viewport& viewport, HWND window);
        void         BindPipeline(ID3D11RenderTargetView* target, Vec2 framebuffer);

        Result<ComPtr<ID3D11ShaderResourceView>> Upload(std::span<const uint8_t> pixels, uint32_t width, uint32_t height,
                                                        DXGI_FORMAT format, uint32_t bytesPerPixel) const;

        D3d11RendererInfo mInfo;

        ComPtr<ID3D11Device1>            mDevice;
        ComPtr<ID3D11DeviceContext1>     mContext;
        // Everything this renderer binds goes here instead of into the state of the host.
        ComPtr<ID3DDeviceContextState>   mState;
        ComPtr<ID3D11VertexShader>       mVertexShader;
        ComPtr<ID3D11PixelShader>        mColorShader;
        ComPtr<ID3D11PixelShader>        mCoverageShader;
        ComPtr<ID3D11InputLayout>        mInputLayout;
        ComPtr<ID3D11BlendState>         mBlendState;
        ComPtr<ID3D11RasterizerState>    mRasterizerState;
        ComPtr<ID3D11DepthStencilState>  mDepthState;
        ComPtr<ID3D11SamplerState>       mSampler;
        ComPtr<ID3D11ShaderResourceView> mFontTexture;
        ComPtr<IDXGIFactory2>            mFactory;
        Buffer                           mConstants;
        Buffer                           mVertices;
        Buffer                           mIndices;
        uint64_t                         mFontVersion;
        uint64_t                         mNextTexture;

        std::unordered_map<TextureId, ComPtr<ID3D11ShaderResourceView>> mTextures;
        std::unordered_map<ViewportId, Output>                          mOutputs;
    };

    D3d11Renderer::Impl::~Impl()
    {
        // Swapchains are only destroyed by a flush, and their windows are about to go away.
        mOutputs.clear();
        if (mContext)
            mContext->Flush();
    }

    Result<void> D3d11Renderer::Impl::Initialize()
    {
        const auto level{mInfo.device->GetFeatureLevel()};
        if (level < D3D_FEATURE_LEVEL_11_0)
            return std::unexpected(Error{ErrorCode::RendererFailure, "Direct3D feature level 11.0 is required"});

        return details::check(mInfo.device->QueryInterface(IID_PPV_ARGS(&mDevice)), "Querying ID3D11Device1")
            .and_then([&]
            {
                mDevice->GetImmediateContext1(&mContext);
                const UINT flags{
                    mDevice->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED
                        ? static_cast<UINT>(D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED)
                        : 0u
                };
                return details::check(mDevice->CreateDeviceContextState(flags, &level, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device1),
                                                                        nullptr, &mState), "CreateDeviceContextState");
            })
            .and_then([this] { return CreateShaders(); })
            .and_then([this] { return CreateStates(); });
    }

    Result<void> D3d11Renderer::Impl::CreateShaders()
    {
        const auto vertexCode{details::compile_shader("vertex_main", "vs_5_0")};
        if (!vertexCode)
            return std::unexpected(vertexCode.error());
        const auto colorCode{details::compile_shader("color_main", "ps_5_0")};
        if (!colorCode)
            return std::unexpected(colorCode.error());
        const auto coverageCode{details::compile_shader("coverage_main", "ps_5_0")};
        if (!coverageCode)
            return std::unexpected(coverageCode.error());

        const auto createPixelShader{[this](const ComPtr<ID3DBlob>& code, ComPtr<ID3D11PixelShader>& shader)
        {
            return details::check(mDevice->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader),
                                  "CreatePixelShader");
        }};
        constexpr std::array inputs{
            D3D11_INPUT_ELEMENT_DESC{
                "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(DrawVertex, position), D3D11_INPUT_PER_VERTEX_DATA, 0
            },
            D3D11_INPUT_ELEMENT_DESC{
                "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(DrawVertex, uv), D3D11_INPUT_PER_VERTEX_DATA, 0
            },
            D3D11_INPUT_ELEMENT_DESC{
                "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(DrawVertex, color), D3D11_INPUT_PER_VERTEX_DATA, 0
            }
        };

        const auto& vertex{*vertexCode};
        return details::check(mDevice->CreateVertexShader(vertex->GetBufferPointer(), vertex->GetBufferSize(), nullptr, &mVertexShader),
                              "CreateVertexShader")
            .and_then([&]
            {
                return details::check(mDevice->CreateInputLayout(inputs.data(), static_cast<UINT>(inputs.size()),
                                                                 vertex->GetBufferPointer(), vertex->GetBufferSize(), &mInputLayout),
                                      "CreateInputLayout");
            })
            .and_then([&] { return createPixelShader(*colorCode, mColorShader); })
            .and_then([&] { return createPixelShader(*coverageCode, mCoverageShader); });
    }

    Result<void> D3d11Renderer::Impl::CreateStates()
    {
        D3D11_BLEND_DESC blend{};
        auto&            target{blend.RenderTarget[0]};
        target.BlendEnable = TRUE;
        target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
        target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        target.BlendOp = D3D11_BLEND_OP_ADD;
        target.SrcBlendAlpha = D3D11_BLEND_ONE;
        target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

        D3D11_RASTERIZER_DESC rasterizer{};
        rasterizer.FillMode = D3D11_FILL_SOLID;
        rasterizer.CullMode = D3D11_CULL_NONE;
        rasterizer.DepthClipEnable = TRUE;
        rasterizer.ScissorEnable = TRUE;

        // Valid values are required even though both tests are off.
        constexpr D3D11_DEPTH_STENCILOP_DESC stencil{
            D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_ALWAYS
        };
        D3D11_DEPTH_STENCIL_DESC depth{};
        depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
        depth.FrontFace = stencil;
        depth.BackFace = stencil;

        D3D11_SAMPLER_DESC sampler{};
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampler.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampler.MaxAnisotropy = 1;
        sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sampler.MaxLOD = D3D11_FLOAT32_MAX;

        return details::check(mDevice->CreateBlendState(&blend, &mBlendState), "CreateBlendState")
            .and_then([&] { return details::check(mDevice->CreateRasterizerState(&rasterizer, &mRasterizerState), "CreateRasterizerState"); })
            .and_then([&] { return details::check(mDevice->CreateDepthStencilState(&depth, &mDepthState), "CreateDepthStencilState"); })
            .and_then([&] { return details::check(mDevice->CreateSamplerState(&sampler, &mSampler), "CreateSamplerState"); });
    }

    Result<void> D3d11Renderer::Impl::CreateViewportFactory()
    {
        if (mFactory)
            return {};

        // A swapchain has to come from the factory that the device was created with.
        ComPtr<IDXGIDevice>  device;
        ComPtr<IDXGIAdapter> adapter;
        return details::check(mDevice.As(&device), "Querying IDXGIDevice")
            .and_then([&] { return details::check(device->GetAdapter(&adapter), "IDXGIDevice::GetAdapter"); })
            .and_then([&] { return details::check(adapter->GetParent(IID_PPV_ARGS(&mFactory)), "Querying IDXGIFactory2"); });
    }

    Result<details::ComPtr<ID3D11ShaderResourceView>> D3d11Renderer::Impl::Upload(std::span<const uint8_t> pixels, uint32_t width,
                                                                                  uint32_t height, DXGI_FORMAT format,
                                                                                  uint32_t bytesPerPixel) const
    {
        D3D11_TEXTURE2D_DESC description{};
        description.Width = width;
        description.Height = height;
        description.MipLevels = 1;
        description.ArraySize = 1;
        description.Format = format;
        description.SampleDesc.Count = 1;
        description.Usage = D3D11_USAGE_IMMUTABLE;
        description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        const D3D11_SUBRESOURCE_DATA data{pixels.data(), width * bytesPerPixel, 0};

        ComPtr<ID3D11Texture2D>          texture;
        ComPtr<ID3D11ShaderResourceView> view;
        return details::check(mDevice->CreateTexture2D(&description, &data, &texture), "CreateTexture2D")
            .and_then([&]
            {
                return details::check(mDevice->CreateShaderResourceView(texture.Get(), nullptr, &view), "CreateShaderResourceView");
            })
            .transform([&] { return std::move(view); });
    }

    Result<TextureId> D3d11Renderer::Impl::CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height)
    {
        if (!width || !height || pixels.size() != size_t{width} * height * 4)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Texture pixels do not match width x height x 4"});

        return Upload(pixels, width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 4).and_then([this](const auto& view)
        {
            return AddTexture(view.Get());
        });
    }

    Result<TextureId> D3d11Renderer::Impl::AddTexture(ID3D11ShaderResourceView* view)
    {
        if (!view)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The texture view is null"});

        const TextureId id{mNextTexture++};
        mTextures.emplace(id, view);
        return id;
    }

    Result<void> D3d11Renderer::Impl::RemoveTexture(TextureId texture)
    {
        if (mTextures.erase(texture) == 0)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Unknown texture"});
        return {};
    }

    Result<void> D3d11Renderer::Impl::Write(Buffer& target, const void* data, size_t size, UINT bindFlags)
    {
        constexpr size_t kMinSize{16 * 1024};

        if (target.size < size)
        {
            // Grows by more than needed, so that an animation does not create a buffer every frame.
            const size_t      capacity{bindFlags == D3D11_BIND_CONSTANT_BUFFER ? size : std::max(kMinSize, size + size / 2)};
            D3D11_BUFFER_DESC description{};
            description.ByteWidth = static_cast<UINT>(capacity);
            description.Usage = D3D11_USAGE_DYNAMIC;
            description.BindFlags = bindFlags;
            description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            target = {};
            if (auto result{details::check(mDevice->CreateBuffer(&description, nullptr, &target.buffer), "CreateBuffer")}; !result)
                return result;
            target.size = capacity;
        }

        D3D11_MAPPED_SUBRESOURCE mapped{};
        return details::check(mContext->Map(target.buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Mapping a buffer")
            .transform([&]
            {
                std::memcpy(mapped.pData, data, size);
                mContext->Unmap(target.buffer.Get(), 0);
            });
    }

    void D3d11Renderer::Impl::BindPipeline(ID3D11RenderTargetView* target, Vec2 framebuffer)
    {
        constexpr UINT       stride{sizeof(DrawVertex)};
        constexpr UINT       offset{};
        const D3D11_VIEWPORT viewport{0.f, 0.f, framebuffer.x, framebuffer.y, 0.f, 1.f};

        mContext->IASetInputLayout(mInputLayout.Get());
        mContext->IASetVertexBuffers(0, 1, mVertices.buffer.GetAddressOf(), &stride, &offset);
        mContext->IASetIndexBuffer(mIndices.buffer.Get(), DXGI_FORMAT_R32_UINT, 0);
        mContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        mContext->VSSetShader(mVertexShader.Get(), nullptr, 0);
        mContext->VSSetConstantBuffers(0, 1, mConstants.buffer.GetAddressOf());
        mContext->PSSetSamplers(0, 1, mSampler.GetAddressOf());
        mContext->RSSetState(mRasterizerState.Get());
        mContext->RSSetViewports(1, &viewport);
        mContext->OMSetBlendState(mBlendState.Get(), nullptr, 0xFFFFFFFF);
        mContext->OMSetDepthStencilState(mDepthState.Get(), 0);
        mContext->OMSetRenderTargets(1, &target, nullptr);
    }

    Result<void> D3d11Renderer::Impl::Render(const DrawData& drawData, ID3D11RenderTargetView* target)
    {
        const Vec2 framebuffer{details::get_framebuffer_size(drawData)};
        if (drawData.commands.empty() || framebuffer.x < 1.f || framebuffer.y < 1.f)
            return {};

        if (mFontVersion != drawData.fontTexture.version)
        {
            const auto& font{drawData.fontTexture};
            auto        view{Upload(font.pixels, font.width, font.height, DXGI_FORMAT_R8_UNORM, 1)};
            if (!view)
                return std::unexpected(std::move(view.error()));
            mFontTexture = std::move(*view);
            mFontVersion = font.version;
        }

        // Constant buffers have to be a multiple of 16 bytes.
        const std::array constants{drawData.displaySize.x, drawData.displaySize.y, 0.f, 0.f};
        const auto       written{
            Write(mConstants, constants.data(), sizeof(constants), D3D11_BIND_CONSTANT_BUFFER)
            .and_then([&]
            {
                return Write(mVertices, drawData.vertices.data(), drawData.vertices.size() * sizeof(DrawVertex), D3D11_BIND_VERTEX_BUFFER);
            })
            .and_then([&]
            {
                return Write(mIndices, drawData.indices.data(), drawData.indices.size() * sizeof(uint32_t), D3D11_BIND_INDEX_BUFFER);
            })
        };
        if (!written)
            return written;

        ComPtr<ID3DDeviceContextState> hostState;
        mContext->SwapDeviceContextState(mState.Get(), &hostState);
        BindPipeline(target, framebuffer);
        for (const auto& command : drawData.commands)
        {
            const auto scissor{details::get_scissor(command, drawData.scale, framebuffer)};
            if (!scissor)
                continue;

            const bool isFont{command.texture == TextureId::FontAtlas};
            auto*      view{mFontTexture.Get()};
            if (!isFont)
            {
                const auto found{mTextures.find(command.texture)};
                if (found == mTextures.end())
                    continue;
                view = found->second.Get();
            }

            mContext->RSSetScissorRects(1, &*scissor);
            mContext->PSSetShader(isFont ? mCoverageShader.Get() : mColorShader.Get(), nullptr, 0);
            mContext->PSSetShaderResources(0, 1, &view);
            mContext->DrawIndexed(command.indexCount, command.indexOffset, 0);
        }
        // Otherwise this state would keep the render target alive, and the host could not resize its swapchain.
        mContext->ClearState();
        mContext->SwapDeviceContextState(hostState.Get(), nullptr);
        return {};
    }

    Result<void> D3d11Renderer::Impl::RenderToBoundTarget(const DrawData& drawData)
    {
        ComPtr<ID3D11RenderTargetView> target;
        mContext->OMGetRenderTargets(1, &target, nullptr);
        if (!target)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "No render target is bound"});
        return Render(drawData, target.Get());
    }

    Result<void> D3d11Renderer::Impl::RenderOutput(Output& output, const Viewport& viewport, HWND window)
    {
        const auto& [id, kind, rect, background, drawData]{viewport};
        const Vec2 size{details::get_framebuffer_size(drawData)};
        if (size.x < 1.f || size.y < 1.f)
            return {};

        if (!output.swapchain)
        {
            auto swapchain{details::create_swapchain(mFactory.Get(), mDevice.Get(), window, size)};
            if (!swapchain)
                return std::unexpected(std::move(swapchain.error()));
            output.swapchain = std::move(*swapchain);
            output.size = size;
        }
        else if (output.size != size)
        {
            const HRESULT resized{
                output.swapchain->ResizeBuffers(0, static_cast<UINT>(size.x), static_cast<UINT>(size.y), DXGI_FORMAT_UNKNOWN, 0)
            };
            if (auto result{details::check(resized, "ResizeBuffers")}; !result)
                return result;
            output.size = size;
        }

        ComPtr<ID3D11Texture2D>        buffer;
        ComPtr<ID3D11RenderTargetView> target;
        return details::check(output.swapchain->GetBuffer(0, IID_PPV_ARGS(&buffer)), "IDXGISwapChain::GetBuffer")
            .and_then([&]
            {
                return details::check(mDevice->CreateRenderTargetView(buffer.Get(), nullptr, &target), "CreateRenderTargetView");
            })
            .and_then([&]
            {
                const auto       channel{[](uint8_t value) { return static_cast<float>(value) / 255.f; }};
                const std::array color{channel(background.r), channel(background.g), channel(background.b), 1.f};
                mContext->ClearRenderTargetView(target.Get(), color.data());
                return Render(drawData, target.Get());
            })
            // The main window already paces the application, so this one does not wait for the display.
            .and_then([&] { return details::check(output.swapchain->Present(0, 0), "Present"); })
            .transform([&] { output.version = drawData.version; });
    }

    Result<void> D3d11Renderer::Impl::RenderViewports(std::span<const Viewport> viewports)
    {
        if (!mInfo.getWindow)
            return {};

        const auto closed{
            std::erase_if(mOutputs, [viewports](const auto& entry)
            {
                return !std::ranges::contains(viewports, entry.first, &Viewport::id);
            })
        };
        // Direct3D 11 delays the destruction of swapchains, but their windows are about to go away.
        if (closed > 0)
            mContext->Flush();
        if (viewports.empty())
            return {};
        if (auto result{CreateViewportFactory()}; !result)
            return result;

        for (const auto& viewport : viewports)
        {
            auto* window{static_cast<HWND>(mInfo.getWindow(viewport.id))};
            if (!window)
                continue;

            auto& output{mOutputs[viewport.id]};
            if (output.version == viewport.drawData.version)
                continue;
            if (auto result{RenderOutput(output, viewport, window)}; !result)
                return result;
        }
        return {};
    }

    D3d11Renderer::D3d11Renderer(std::unique_ptr<Impl> impl) : mImpl(std::move(impl))
    {
    }

    D3d11Renderer::~D3d11Renderer() = default;

    Result<std::unique_ptr<D3d11Renderer>> D3d11Renderer::create(const D3d11RendererInfo& info)
    {
        if (!info.device)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "D3d11RendererInfo::device is not set"});

        auto impl{std::make_unique<Impl>(info)};
        if (auto result{impl->Initialize()}; !result)
            return std::unexpected(std::move(result.error()));
        KXUI_LOG(Info, "renderer", "Direct3D 11 is ready");
        return std::unique_ptr<D3d11Renderer>{new D3d11Renderer(std::move(impl))};
    }

    Result<TextureId> D3d11Renderer::CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height)
    {
        return mImpl->CreateTexture(pixels, width, height);
    }

    Result<TextureId> D3d11Renderer::AddTexture(ID3D11ShaderResourceView* view)
    {
        return mImpl->AddTexture(view);
    }

    Result<void> D3d11Renderer::RemoveTexture(TextureId texture)
    {
        return mImpl->RemoveTexture(texture);
    }

    Result<void> D3d11Renderer::RenderDrawData(const DrawData& drawData)
    {
        return mImpl->RenderToBoundTarget(drawData);
    }

    Result<void> D3d11Renderer::RenderViewports(std::span<const Viewport> viewports)
    {
        return mImpl->RenderViewports(viewports);
    }
}
