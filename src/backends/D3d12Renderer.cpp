#include "kxui/backends/D3d12Renderer.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "../Log.h"
#include "Direct3d.h"

#include <d3d12.h>

namespace kxui
{
    namespace details
    {
        // What a pipeline renders into.
        struct D3d12Target
        {
            DXGI_FORMAT colorFormat{kViewportFormat};
            DXGI_FORMAT depthFormat{DXGI_FORMAT_UNKNOWN};
            UINT        sampleCount{1};
            UINT        sampleQuality{};
        };

        constexpr D3D12_HEAP_PROPERTIES get_heap_properties(D3D12_HEAP_TYPE type)
        {
            D3D12_HEAP_PROPERTIES properties{};
            properties.Type = type;
            properties.CreationNodeMask = 1;
            properties.VisibleNodeMask = 1;
            return properties;
        }

        constexpr D3D12_RESOURCE_DESC get_buffer_description(UINT64 size)
        {
            D3D12_RESOURCE_DESC description{};
            description.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            description.Width = size;
            description.Height = 1;
            description.DepthOrArraySize = 1;
            description.MipLevels = 1;
            description.SampleDesc.Count = 1;
            description.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            return description;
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

    class D3d12Renderer::Impl
    {
    public:
        explicit Impl(const D3d12RendererInfo& info) : mInfo(info),
                                                       mFenceValue(0),
                                                       mDescriptorSize(0),
                                                       mFontVersion(0),
                                                       mNextTexture(1),
                                                       mFrames(info.framesInFlight),
                                                       mFrameIndex(0)
        {
        }

        ~Impl();

        Result<void> Initialize();

        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        Result<TextureId> AddTexture(ID3D12Resource* resource, DXGI_FORMAT format);
        Result<void>      RemoveTexture(TextureId texture);

        Result<void> Render(const DrawData& drawData, ID3D12GraphicsCommandList* commandList);
        Result<void> RenderViewports(std::span<const Viewport> viewports);

    private:
        template<typename T>
        using ComPtr = details::ComPtr<T>;

        // Stays mapped, which upload heaps allow.
        struct Buffer
        {
            ComPtr<ID3D12Resource> resource;
            void*                  mapped{};
            size_t                 size{};
        };

        struct Frame
        {
            Buffer vertices;
            Buffer indices;
        };

        struct TextureSlot
        {
            ComPtr<ID3D12Resource> resource;
            UINT                   descriptor{};
        };

        struct Output
        {
            struct BackBuffer
            {
                ComPtr<ID3D12Resource>         resource;
                ComPtr<ID3D12CommandAllocator> allocator;
                Frame                          frame;
                // Reached once the GPU has finished the last frame of this buffer.
                UINT64                         fenceValue{};
            };

            ComPtr<IDXGISwapChain3>           swapchain;
            ComPtr<ID3D12DescriptorHeap>      targets;
            ComPtr<ID3D12GraphicsCommandList> commandList;
            Vec2                              size;
            // The version of the content that the window shows.
            uint64_t                          version{};

            std::array<BackBuffer, details::kViewportBuffers> buffers;
        };

        Result<void> CreateUploadObjects();
        Result<void> CreateRootSignature();
        Result<ComPtr<ID3D12PipelineState>> CreatePipeline(const details::D3d12Target& target) const;
        Result<void> CreateDescriptorHeap();
        Result<void> PrepareViewports();

        Result<void> Signal();
        Result<void> WaitFor(UINT64 fenceValue);
        Result<void> WaitIdle();

        Result<ComPtr<ID3D12Resource>> CreateUploadBuffer(UINT64 size) const;
        Result<ComPtr<ID3D12Resource>> Upload(std::span<const uint8_t> pixels, uint32_t width, uint32_t height, DXGI_FORMAT format,
                                              uint32_t bytesPerPixel);
        Result<void> UpdateFontTexture(const FontTexture& font);
        Result<void> Write(Buffer& target, const void* data, size_t size) const;
        Result<void> Record(const DrawData& drawData, ID3D12GraphicsCommandList* commandList, Frame& frame,
                            ID3D12PipelineState* pipeline);

        Result<void> CreateOutput(Output& output, HWND window, Vec2 size);
        Result<void> CreateTargets(Output& output);
        Result<void> ResizeOutput(Output& output, Vec2 size);
        Result<void> RenderOutput(Output& output, const Viewport& viewport, HWND window);

        D3D12_CPU_DESCRIPTOR_HANDLE GetCpuDescriptor(UINT index) const;
        D3D12_GPU_DESCRIPTOR_HANDLE GetGpuDescriptor(UINT index) const;

        D3d12RendererInfo mInfo;

        ComPtr<ID3D12Device>              mDevice;
        ComPtr<ID3D12CommandQueue>        mQueue;
        ComPtr<ID3D12Fence>               mFence;
        UINT64                            mFenceValue;
        ComPtr<ID3D12CommandAllocator>    mUploadAllocator;
        ComPtr<ID3D12GraphicsCommandList> mUploadList;
        ComPtr<ID3D12RootSignature>       mRootSignature;
        ComPtr<ID3DBlob>                  mVertexShader;
        ComPtr<ID3DBlob>                  mPixelShader;
        ComPtr<ID3D12PipelineState>       mPipeline;
        // Only created when a viewport opens.
        ComPtr<ID3D12PipelineState>       mViewportPipeline;
        ComPtr<IDXGIFactory2>             mFactory;

        // The first descriptor belongs to the font atlas.
        ComPtr<ID3D12DescriptorHeap> mDescriptors;
        UINT                         mDescriptorSize;
        std::vector<UINT>            mFreeDescriptors;
        ComPtr<ID3D12Resource>       mFontTexture;
        uint64_t                     mFontVersion;
        uint64_t                     mNextTexture;

        std::vector<Frame> mFrames;
        size_t             mFrameIndex;

        std::unordered_map<TextureId, TextureSlot> mTextures;
        std::unordered_map<ViewportId, Output>     mOutputs;
    };

    D3d12Renderer::Impl::~Impl()
    {
        // The GPU may still be drawing. Nothing can be done about a failure here.
        if (mFence)
            (void)WaitIdle();
    }

    Result<void> D3d12Renderer::Impl::Initialize()
    {
        mDevice = mInfo.device;
        mQueue = mInfo.queue;

        auto vertexShader{details::compile_shader("vertex_main", "vs_5_0")};
        if (!vertexShader)
            return std::unexpected(std::move(vertexShader.error()));
        auto pixelShader{details::compile_shader("color_main", "ps_5_0")};
        if (!pixelShader)
            return std::unexpected(std::move(pixelShader.error()));
        mVertexShader = std::move(*vertexShader);
        mPixelShader = std::move(*pixelShader);

        return CreateUploadObjects()
            .and_then([this] { return CreateRootSignature(); })
            .and_then([this] { return CreateDescriptorHeap(); })
            .and_then([this]
            {
                return CreatePipeline({mInfo.colorFormat, mInfo.depthFormat, mInfo.sampleCount, mInfo.sampleQuality});
            })
            .transform([this](const auto& pipeline) { mPipeline = pipeline; });
    }

    Result<void> D3d12Renderer::Impl::CreateUploadObjects()
    {
        constexpr auto kType{D3D12_COMMAND_LIST_TYPE_DIRECT};

        return details::check(mDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&mFence)), "CreateFence")
            .and_then([&]
            {
                return details::check(mDevice->CreateCommandAllocator(kType, IID_PPV_ARGS(&mUploadAllocator)), "CreateCommandAllocator");
            })
            .and_then([&]
            {
                return details::check(mDevice->CreateCommandList(0, kType, mUploadAllocator.Get(), nullptr, IID_PPV_ARGS(&mUploadList)),
                                      "CreateCommandList");
            })
            // Lists start out recording, but every upload begins with a reset.
            .and_then([&] { return details::check(mUploadList->Close(), "Closing a command list"); });
    }

    Result<void> D3d12Renderer::Impl::CreateRootSignature()
    {
        D3D12_DESCRIPTOR_RANGE range{};
        range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        range.NumDescriptors = 1;

        std::array<D3D12_ROOT_PARAMETER, 2> parameters{};
        parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[0].Constants.Num32BitValues = 2;
        parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[1].DescriptorTable.NumDescriptorRanges = 1;
        parameters[1].DescriptorTable.pDescriptorRanges = &range;
        parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_STATIC_SAMPLER_DESC sampler{};
        sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sampler.MaxAnisotropy = 1;
        sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
        sampler.BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
        sampler.MaxLOD = D3D12_FLOAT32_MAX;
        sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC description{};
        description.NumParameters = static_cast<UINT>(parameters.size());
        description.pParameters = parameters.data();
        description.NumStaticSamplers = 1;
        description.pStaticSamplers = &sampler;
        description.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        ComPtr<ID3DBlob> code;
        ComPtr<ID3DBlob> messages;
        return details::check(D3D12SerializeRootSignature(&description, D3D_ROOT_SIGNATURE_VERSION_1, &code, &messages),
                              "D3D12SerializeRootSignature")
            .and_then([&]
            {
                return details::check(mDevice->CreateRootSignature(0, code->GetBufferPointer(), code->GetBufferSize(),
                                                                   IID_PPV_ARGS(&mRootSignature)), "CreateRootSignature");
            });
    }

    Result<details::ComPtr<ID3D12PipelineState>> D3d12Renderer::Impl::CreatePipeline(const details::D3d12Target& target) const
    {
        constexpr std::array inputs{
            D3D12_INPUT_ELEMENT_DESC{
                "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(DrawVertex, position), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
            },
            D3D12_INPUT_ELEMENT_DESC{
                "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(DrawVertex, uv), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
            },
            D3D12_INPUT_ELEMENT_DESC{
                "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(DrawVertex, color), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
            }
        };

        D3D12_GRAPHICS_PIPELINE_STATE_DESC description{};
        description.pRootSignature = mRootSignature.Get();
        description.VS = {mVertexShader->GetBufferPointer(), mVertexShader->GetBufferSize()};
        description.PS = {mPixelShader->GetBufferPointer(), mPixelShader->GetBufferSize()};
        description.InputLayout = {inputs.data(), static_cast<UINT>(inputs.size())};
        description.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        description.SampleMask = 0xFFFFFFFF;
        description.NumRenderTargets = 1;
        description.RTVFormats[0] = target.colorFormat;
        description.DSVFormat = target.depthFormat;
        description.SampleDesc = {target.sampleCount, target.sampleQuality};

        auto& blend{description.BlendState.RenderTarget[0]};
        blend.BlendEnable = TRUE;
        blend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
        blend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        blend.BlendOp = D3D12_BLEND_OP_ADD;
        blend.SrcBlendAlpha = D3D12_BLEND_ONE;
        blend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
        blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        blend.LogicOp = D3D12_LOGIC_OP_NOOP;
        blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

        description.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        description.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        description.RasterizerState.DepthClipEnable = TRUE;

        // Valid values are required even though both tests are off.
        constexpr D3D12_DEPTH_STENCILOP_DESC stencil{
            D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_COMPARISON_FUNC_ALWAYS
        };
        auto& depth{description.DepthStencilState};
        depth.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
        depth.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        depth.FrontFace = stencil;
        depth.BackFace = stencil;

        ComPtr<ID3D12PipelineState> pipeline;
        return details::check(mDevice->CreateGraphicsPipelineState(&description, IID_PPV_ARGS(&pipeline)), "CreateGraphicsPipelineState")
            .transform([&] { return std::move(pipeline); });
    }

    Result<void> D3d12Renderer::Impl::CreateDescriptorHeap()
    {
        D3D12_DESCRIPTOR_HEAP_DESC description{};
        description.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        description.NumDescriptors = mInfo.maxTextures + 1;
        description.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

        mDescriptorSize = mDevice->GetDescriptorHandleIncrementSize(description.Type);
        // Taken from the back, so the lowest ones are used first.
        for (UINT index{mInfo.maxTextures}; index > 0; --index)
            mFreeDescriptors.push_back(index);
        return details::check(mDevice->CreateDescriptorHeap(&description, IID_PPV_ARGS(&mDescriptors)), "CreateDescriptorHeap");
    }

    D3D12_CPU_DESCRIPTOR_HANDLE D3d12Renderer::Impl::GetCpuDescriptor(UINT index) const
    {
        auto handle{mDescriptors->GetCPUDescriptorHandleForHeapStart()};
        handle.ptr += SIZE_T{index} * mDescriptorSize;
        return handle;
    }

    D3D12_GPU_DESCRIPTOR_HANDLE D3d12Renderer::Impl::GetGpuDescriptor(UINT index) const
    {
        auto handle{mDescriptors->GetGPUDescriptorHandleForHeapStart()};
        handle.ptr += UINT64{index} * mDescriptorSize;
        return handle;
    }

    Result<void> D3d12Renderer::Impl::Signal()
    {
        return details::check(mQueue->Signal(mFence.Get(), ++mFenceValue), "Signaling a fence");
    }

    Result<void> D3d12Renderer::Impl::WaitFor(UINT64 fenceValue)
    {
        if (mFence->GetCompletedValue() >= fenceValue)
            return {};
        // Without an event, this blocks until the value is reached.
        return details::check(mFence->SetEventOnCompletion(fenceValue, nullptr), "Waiting for a fence");
    }

    Result<void> D3d12Renderer::Impl::WaitIdle()
    {
        return Signal().and_then([this] { return WaitFor(mFenceValue); });
    }

    Result<details::ComPtr<ID3D12Resource>> D3d12Renderer::Impl::CreateUploadBuffer(UINT64 size) const
    {
        constexpr auto heap{details::get_heap_properties(D3D12_HEAP_TYPE_UPLOAD)};
        const auto     description{details::get_buffer_description(size)};

        ComPtr<ID3D12Resource> buffer;
        return details::check(mDevice->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description,
                                                               D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer)),
                              "Creating an upload buffer")
            .transform([&] { return std::move(buffer); });
    }

    Result<details::ComPtr<ID3D12Resource>> D3d12Renderer::Impl::Upload(std::span<const uint8_t> pixels, uint32_t width,
                                                                        uint32_t height, DXGI_FORMAT format, uint32_t bytesPerPixel)
    {
        D3D12_RESOURCE_DESC description{};
        description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        description.Width = width;
        description.Height = height;
        description.DepthOrArraySize = 1;
        description.MipLevels = 1;
        description.Format = format;
        description.SampleDesc.Count = 1;

        D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
        UINT64                             bufferSize{};
        mDevice->GetCopyableFootprints(&description, 0, 1, 0, &footprint, nullptr, nullptr, &bufferSize);
        const auto buffer{CreateUploadBuffer(bufferSize)};
        if (!buffer)
            return std::unexpected(buffer.error());

        constexpr auto         heap{details::get_heap_properties(D3D12_HEAP_TYPE_DEFAULT)};
        ComPtr<ID3D12Resource> texture;
        uint8_t*               mapped{};
        return details::check(mDevice->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_COPY_DEST,
                                                               nullptr, IID_PPV_ARGS(&texture)), "Creating a texture")
            .and_then([&] { return details::check((*buffer)->Map(0, nullptr, reinterpret_cast<void**>(&mapped)), "Mapping a buffer"); })
            .and_then([&]
            {
                // Rows in the buffer are aligned, so they are longer than those of the pixels.
                const size_t rowSize{size_t{width} * bytesPerPixel};
                for (size_t row{}; row < height; ++row)
                    std::memcpy(mapped + footprint.Offset + row * footprint.Footprint.RowPitch, pixels.data() + row * rowSize, rowSize);
                (*buffer)->Unmap(0, nullptr);
                return details::check(mUploadAllocator->Reset(), "Resetting a command allocator");
            })
            .and_then([&] { return details::check(mUploadList->Reset(mUploadAllocator.Get(), nullptr), "Resetting a command list"); })
            .and_then([&]
            {
                D3D12_TEXTURE_COPY_LOCATION source{};
                source.pResource = buffer->Get();
                source.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
                source.PlacedFootprint = footprint;
                D3D12_TEXTURE_COPY_LOCATION destination{};
                destination.pResource = texture.Get();
                destination.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;

                mUploadList->CopyTextureRegion(&destination, 0, 0, 0, &source, nullptr);
                details::transition(mUploadList.Get(), texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
                                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                return details::check(mUploadList->Close(), "Closing a command list");
            })
            .and_then([&]
            {
                ID3D12CommandList* const commandList{mUploadList.Get()};
                mQueue->ExecuteCommandLists(1, &commandList);
                return WaitIdle();
            })
            .transform([&] { return std::move(texture); });
    }

    Result<void> D3d12Renderer::Impl::UpdateFontTexture(const FontTexture& font)
    {
        if (mFontVersion == font.version)
            return {};

        // Waits for the queue, so the GPU no longer uses the previous texture and its descriptor.
        auto texture{Upload(font.pixels, font.width, font.height, DXGI_FORMAT_R8_UNORM, 1)};
        if (!texture)
            return std::unexpected(std::move(texture.error()));

        // Coverage reads as white with alpha, so the shader treats both kinds of texture the same.
        D3D12_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format = DXGI_FORMAT_R8_UNORM;
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Shader4ComponentMapping = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(
            D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1, D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1,
            D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1, D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0);
        view.Texture2D.MipLevels = 1;
        mDevice->CreateShaderResourceView(texture->Get(), &view, GetCpuDescriptor(0));
        mFontTexture = std::move(*texture);
        mFontVersion = font.version;
        return {};
    }

    Result<TextureId> D3d12Renderer::Impl::CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height)
    {
        if (!width || !height || pixels.size() != size_t{width} * height * 4)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Texture pixels do not match width x height x 4"});

        return Upload(pixels, width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 4).and_then([this](const auto& texture)
        {
            return AddTexture(texture.Get(), DXGI_FORMAT_UNKNOWN);
        });
    }

    Result<TextureId> D3d12Renderer::Impl::AddTexture(ID3D12Resource* resource, DXGI_FORMAT format)
    {
        if (!resource)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The texture resource is null"});
        if (mFreeDescriptors.empty())
            return std::unexpected(Error{ErrorCode::RendererFailure, "Too many textures, see D3d12RendererInfo::maxTextures"});

        const UINT descriptor{mFreeDescriptors.back()};
        mFreeDescriptors.pop_back();

        D3D12_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format = format;
        view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        // All of them.
        view.Texture2D.MipLevels = static_cast<UINT>(-1);
        mDevice->CreateShaderResourceView(resource, format == DXGI_FORMAT_UNKNOWN ? nullptr : &view, GetCpuDescriptor(descriptor));

        const TextureId id{mNextTexture++};
        mTextures.emplace(id, TextureSlot{resource, descriptor});
        return id;
    }

    Result<void> D3d12Renderer::Impl::RemoveTexture(TextureId texture)
    {
        const auto found{mTextures.find(texture)};
        if (found == mTextures.end())
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Unknown texture"});

        return WaitIdle().transform([&]
        {
            mFreeDescriptors.push_back(found->second.descriptor);
            mTextures.erase(found);
        });
    }

    Result<void> D3d12Renderer::Impl::Write(Buffer& target, const void* data, size_t size) const
    {
        constexpr size_t kMinSize{16 * 1024};

        if (target.size < size)
        {
            // Grows by more than needed, so that an animation does not create a buffer every frame.
            const size_t capacity{std::max(kMinSize, size + size / 2)};
            auto         resource{CreateUploadBuffer(capacity)};
            if (!resource)
                return std::unexpected(std::move(resource.error()));

            void* mapped{};
            if (auto result{details::check((*resource)->Map(0, nullptr, &mapped), "Mapping a buffer")}; !result)
                return result;
            target = {std::move(*resource), mapped, capacity};
        }
        std::memcpy(target.mapped, data, size);
        return {};
    }

    Result<void> D3d12Renderer::Impl::Record(const DrawData& drawData, ID3D12GraphicsCommandList* commandList, Frame& frame,
                                             ID3D12PipelineState* pipeline)
    {
        const Vec2 framebuffer{details::get_framebuffer_size(drawData)};
        if (drawData.commands.empty() || framebuffer.x < 1.f || framebuffer.y < 1.f)
            return {};

        const size_t vertexBytes{drawData.vertices.size() * sizeof(DrawVertex)};
        const size_t indexBytes{drawData.indices.size() * sizeof(uint32_t)};
        const auto   prepared{
            UpdateFontTexture(drawData.fontTexture)
            .and_then([&] { return Write(frame.vertices, drawData.vertices.data(), vertexBytes); })
            .and_then([&] { return Write(frame.indices, drawData.indices.data(), indexBytes); })
        };
        if (!prepared)
            return prepared;

        const D3D12_VERTEX_BUFFER_VIEW vertices{
            frame.vertices.resource->GetGPUVirtualAddress(), static_cast<UINT>(vertexBytes), sizeof(DrawVertex)
        };
        const D3D12_INDEX_BUFFER_VIEW indices{
            frame.indices.resource->GetGPUVirtualAddress(), static_cast<UINT>(indexBytes), DXGI_FORMAT_R32_UINT
        };
        const D3D12_VIEWPORT        viewport{0.f, 0.f, framebuffer.x, framebuffer.y, 0.f, 1.f};
        const std::array            constants{drawData.displaySize.x, drawData.displaySize.y};
        ID3D12DescriptorHeap* const heap{mDescriptors.Get()};

        commandList->SetDescriptorHeaps(1, &heap);
        commandList->SetGraphicsRootSignature(mRootSignature.Get());
        commandList->SetPipelineState(pipeline);
        commandList->SetGraphicsRoot32BitConstants(0, static_cast<UINT>(constants.size()), constants.data(), 0);
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commandList->IASetVertexBuffers(0, 1, &vertices);
        commandList->IASetIndexBuffer(&indices);
        commandList->RSSetViewports(1, &viewport);

        for (const auto& command : drawData.commands)
        {
            const auto scissor{details::get_scissor(command, drawData.scale, framebuffer)};
            if (!scissor)
                continue;

            UINT descriptor{};
            if (command.texture != TextureId::FontAtlas)
            {
                const auto found{mTextures.find(command.texture)};
                if (found == mTextures.end())
                    continue;
                descriptor = found->second.descriptor;
            }

            commandList->RSSetScissorRects(1, &*scissor);
            commandList->SetGraphicsRootDescriptorTable(1, GetGpuDescriptor(descriptor));
            commandList->DrawIndexedInstanced(command.indexCount, 1, command.indexOffset, 0, 0);
        }
        return {};
    }

    Result<void> D3d12Renderer::Impl::Render(const DrawData& drawData, ID3D12GraphicsCommandList* commandList)
    {
        if (!commandList)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The command list is null"});

        auto& frame{mFrames[mFrameIndex]};
        mFrameIndex = (mFrameIndex + 1) % mFrames.size();
        return Record(drawData, commandList, frame, mPipeline.Get());
    }

    Result<void> D3d12Renderer::Impl::PrepareViewports()
    {
        if (mViewportPipeline)
            return {};

        return details::check(CreateDXGIFactory1(IID_PPV_ARGS(&mFactory)), "CreateDXGIFactory1")
            .and_then([this] { return CreatePipeline({}); })
            .transform([this](const auto& pipeline) { mViewportPipeline = pipeline; });
    }

    Result<void> D3d12Renderer::Impl::CreateOutput(Output& output, HWND window, Vec2 size)
    {
        constexpr auto kType{D3D12_COMMAND_LIST_TYPE_DIRECT};

        // Only stored when everything succeeded, so that a failure can be tried again.
        Output created;
        created.size = size;
        for (auto& buffer : created.buffers)
        {
            const HRESULT result{mDevice->CreateCommandAllocator(kType, IID_PPV_ARGS(&buffer.allocator))};
            if (auto checked{details::check(result, "CreateCommandAllocator")}; !checked)
                return checked;
        }

        D3D12_DESCRIPTOR_HEAP_DESC targets{};
        targets.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        targets.NumDescriptors = details::kViewportBuffers;
        return details::create_swapchain(mFactory.Get(), mQueue.Get(), window, size)
            .and_then([&](const auto& swapchain) { return details::check(swapchain.As(&created.swapchain), "Querying IDXGISwapChain3"); })
            .and_then([&]
            {
                return details::check(mDevice->CreateDescriptorHeap(&targets, IID_PPV_ARGS(&created.targets)), "CreateDescriptorHeap");
            })
            .and_then([&]
            {
                return details::check(mDevice->CreateCommandList(0, kType, created.buffers.front().allocator.Get(), nullptr,
                                                                 IID_PPV_ARGS(&created.commandList)), "CreateCommandList");
            })
            .and_then([&] { return details::check(created.commandList->Close(), "Closing a command list"); })
            .and_then([&] { return CreateTargets(created); })
            .transform([&] { output = std::move(created); });
    }

    Result<void> D3d12Renderer::Impl::CreateTargets(Output& output)
    {
        const UINT step{mDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV)};
        auto       target{output.targets->GetCPUDescriptorHandleForHeapStart()};
        for (UINT index{}; index < output.buffers.size(); ++index)
        {
            auto&         resource{output.buffers[index].resource};
            const HRESULT result{output.swapchain->GetBuffer(index, IID_PPV_ARGS(&resource))};
            if (auto checked{details::check(result, "IDXGISwapChain::GetBuffer")}; !checked)
                return checked;
            mDevice->CreateRenderTargetView(resource.Get(), nullptr, target);
            target.ptr += step;
        }
        return {};
    }

    Result<void> D3d12Renderer::Impl::ResizeOutput(Output& output, Vec2 size)
    {
        if (output.size == size)
            return {};

        return WaitIdle()
            .and_then([&]
            {
                // All references have to be gone before the buffers can change their size.
                for (auto& buffer : output.buffers)
                    buffer.resource.Reset();
                return details::check(output.swapchain->ResizeBuffers(0, static_cast<UINT>(size.x), static_cast<UINT>(size.y),
                                                                      DXGI_FORMAT_UNKNOWN, 0), "ResizeBuffers");
            })
            .and_then([&] { return CreateTargets(output); })
            .transform([&] { output.size = size; });
    }

    Result<void> D3d12Renderer::Impl::RenderOutput(Output& output, const Viewport& viewport, HWND window)
    {
        const Vec2 size{details::get_framebuffer_size(viewport.drawData)};
        if (size.x < 1.f || size.y < 1.f)
            return {};
        if (auto ready{output.swapchain ? ResizeOutput(output, size) : CreateOutput(output, window, size)}; !ready)
            return ready;

        const UINT index{output.swapchain->GetCurrentBackBufferIndex()};
        auto&      buffer{output.buffers[index]};
        auto*      commandList{output.commandList.Get()};
        return WaitFor(buffer.fenceValue)
            .and_then([&] { return details::check(buffer.allocator->Reset(), "Resetting a command allocator"); })
            .and_then([&] { return details::check(commandList->Reset(buffer.allocator.Get(), nullptr), "Resetting a command list"); })
            .and_then([&]
            {
                auto target{output.targets->GetCPUDescriptorHandleForHeapStart()};
                target.ptr += SIZE_T{index} * mDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
                const auto       channel{[](uint8_t value) { return static_cast<float>(value) / 255.f; }};
                const auto&      background{viewport.background};
                const std::array color{channel(background.r), channel(background.g), channel(background.b), 1.f};

                details::transition(commandList, buffer.resource.Get(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
                commandList->OMSetRenderTargets(1, &target, FALSE, nullptr);
                commandList->ClearRenderTargetView(target, color.data(), 0, nullptr);
                const auto recorded{Record(viewport.drawData, commandList, buffer.frame, mViewportPipeline.Get())};
                details::transition(commandList, buffer.resource.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
                // Closed even after a failure, because an open list cannot be reset.
                const auto closed{details::check(commandList->Close(), "Closing a command list")};
                return recorded ? closed : recorded;
            })
            .and_then([&]
            {
                ID3D12CommandList* const submitted{commandList};
                mQueue->ExecuteCommandLists(1, &submitted);
                // The main window already paces the application, so this one does not wait for the display.
                const auto presented{details::check(output.swapchain->Present(0, 0), "Present")};
                const auto signaled{Signal()};
                buffer.fenceValue = mFenceValue;
                return presented ? signaled : presented;
            })
            .transform([&] { output.version = viewport.drawData.version; });
    }

    Result<void> D3d12Renderer::Impl::RenderViewports(std::span<const Viewport> viewports)
    {
        if (!mInfo.getWindow)
            return {};

        const auto isClosed{[viewports](const auto& entry)
        {
            return !std::ranges::contains(viewports, entry.first, &Viewport::id);
        }};
        if (std::ranges::any_of(mOutputs, isClosed))
        {
            if (auto result{WaitIdle()}; !result)
                return result;
            std::erase_if(mOutputs, isClosed);
        }
        if (viewports.empty())
            return {};
        if (auto result{PrepareViewports()}; !result)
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

    D3d12Renderer::D3d12Renderer(std::unique_ptr<Impl> impl) : mImpl(std::move(impl))
    {
    }

    D3d12Renderer::~D3d12Renderer() = default;

    Result<std::unique_ptr<D3d12Renderer>> D3d12Renderer::create(const D3d12RendererInfo& info)
    {
        if (!info.device || !info.queue || !info.framesInFlight)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "D3d12RendererInfo needs a device, a queue and framesInFlight"});

        auto impl{std::make_unique<Impl>(info)};
        if (auto result{impl->Initialize()}; !result)
            return std::unexpected(std::move(result.error()));
        KXUI_LOG(Info, "renderer", "Direct3D 12 is ready");
        return std::unique_ptr<D3d12Renderer>{new D3d12Renderer(std::move(impl))};
    }

    Result<TextureId> D3d12Renderer::CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height)
    {
        return mImpl->CreateTexture(pixels, width, height);
    }

    Result<TextureId> D3d12Renderer::AddTexture(ID3D12Resource* resource, DXGI_FORMAT format)
    {
        return mImpl->AddTexture(resource, format);
    }

    Result<void> D3d12Renderer::RemoveTexture(TextureId texture)
    {
        return mImpl->RemoveTexture(texture);
    }

    Result<void> D3d12Renderer::RenderDrawData(const DrawData& drawData, ID3D12GraphicsCommandList* commandList)
    {
        return mImpl->Render(drawData, commandList);
    }

    Result<void> D3d12Renderer::RenderViewports(std::span<const Viewport> viewports)
    {
        return mImpl->RenderViewports(viewports);
    }
}
