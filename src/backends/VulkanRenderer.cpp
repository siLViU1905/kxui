#include "kxui/backends/VulkanRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <cstring>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "../Log.h"
#include "VulkanHandle.h"
#include "VulkanResult.h"
#include "VulkanSwapchain.h"

namespace kxui
{
    namespace details
    {
        constexpr uint32_t kVertexShader[]{
#include "kxui.vert.inc"
        };

        constexpr uint32_t kFragmentShader[]{
#include "kxui.frag.inc"
        };

        constexpr VkDeviceSize kMinBufferSize{16 * 1024};

        // Memory is declared first so that it outlives the object bound to it.
        struct Buffer
        {
            VulkanHandle<vkFreeMemory>    memory;
            VulkanHandle<vkDestroyBuffer> buffer;
            void*                         mapped{};
            VkDeviceSize                  size{};
        };

        struct Texture
        {
            VulkanHandle<vkFreeMemory>       memory;
            VulkanHandle<vkDestroyImage>     image;
            VulkanHandle<vkDestroyImageView> view;
            uint32_t                         width{};
            uint32_t                         height{};
        };

        struct TextureSlot
        {
            // Empty when the image belongs to the host.
            Texture         owned;
            VkDescriptorSet descriptorSet{VK_NULL_HANDLE};
        };

        struct Frame
        {
            Buffer   vertices;
            Buffer   indices;
            uint64_t version{};
        };

        // What a pipeline renders into. Without a render pass it uses dynamic rendering.
        struct PipelineTarget
        {
            VkRenderPass          renderPass{VK_NULL_HANDLE};
            uint32_t              subpass{};
            VkFormat              colorFormat{VK_FORMAT_UNDEFINED};
            VkFormat              depthFormat{VK_FORMAT_UNDEFINED};
            VkFormat              stencilFormat{VK_FORMAT_UNDEFINED};
            VkSampleCountFlagBits sampleCount{VK_SAMPLE_COUNT_1_BIT};
        };

        struct ViewportOutput
        {
            ViewportId                       id{};
            std::unique_ptr<VulkanSwapchain> swapchain;
            std::vector<Frame>               frames;
            uint64_t                         version{};
            bool                             pending{true};
        };
    }

    class VulkanRenderer::Impl
    {
    public:
        explicit Impl(const VulkanRendererInfo& info) : mInfo(info),
                                                       mFontVersion(0),
                                                       mNextTexture(1),
                                                       mFrames(info.framesInFlight),
                                                       mFrameIndex(0)
        {
        }

        Result<void> Initialize();
        Result<void> Render(const DrawData& drawData, VkCommandBuffer commandBuffer);

        Result<TextureId> CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height);
        Result<TextureId> AddTexture(VkImageView view, VkImageLayout layout);
        Result<void>      RemoveTexture(TextureId texture);

        Result<void> RenderViewports(std::span<const Viewport> viewports);
        bool         NeedsViewportRedraw() const;

    private:
        Result<void> CreateDescriptors();
        Result<void> CreatePipelineLayout();
        Result<void> CreatePipeline(const details::PipelineTarget& target, details::VulkanHandle<vkDestroyPipeline>& pipeline) const;
        Result<void> RenderViewport(const Viewport& viewport);
        // Without a limit, the target is assumed to cover the whole display.
        Result<void> Record(const DrawData& drawData, VkCommandBuffer commandBuffer, VkPipeline pipeline,
                            details::Frame& frame, std::optional<VkExtent2D> limit);
        Result<void> CreateUploadObjects();

        // Wraps a vkCreate function: Create(vkCreateSampler, createInfo, mSampler, "vkCreateSampler").
        template<typename CreateFunction, typename CreateInfo, typename T,
                 void (VKAPI_PTR* Destroy)(VkDevice, T, const VkAllocationCallbacks*)>
        Result<void> Create(CreateFunction create, const CreateInfo& createInfo,
                            details::VulkanHandle<Destroy>& target, std::string_view operation) const
        {
            return details::create_handle(mInfo, create, createInfo, target, operation);
        }

        std::optional<uint32_t> FindMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties) const;
        Result<void>            Allocate(const VkMemoryRequirements& requirements, VkMemoryPropertyFlags properties,
                                         details::VulkanHandle<vkFreeMemory>& memory) const;
        Result<details::Buffer>  CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage) const;
        Result<details::Texture> CreateImage(uint32_t width, uint32_t height, VkFormat format) const;
        Result<VkDescriptorSet>  AllocateDescriptorSet() const;
        void                     WriteDescriptorSet(VkDescriptorSet set, VkImageView view, VkImageLayout layout) const;

        Result<void> Upload(details::Buffer& buffer, const void* data, VkDeviceSize size, VkBufferUsageFlags usage) const;
        Result<void> UploadPixels(const details::Texture& texture, std::span<const uint8_t> pixels, bool initialized) const;
        Result<void> UploadFontTexture(const FontTexture& source);
        void         RecordTextureCopy(VkBuffer staging, const details::Texture& texture, bool initialized) const;

        VulkanRendererInfo mInfo;

        details::VulkanHandle<vkDestroySampler>             mSampler;
        details::VulkanHandle<vkDestroyDescriptorSetLayout> mDescriptorSetLayout;
        details::VulkanHandle<vkDestroyDescriptorPool>      mDescriptorPool;
        details::VulkanHandle<vkDestroyPipelineLayout>      mPipelineLayout;
        details::VulkanHandle<vkDestroyPipeline>            mPipeline;
        details::VulkanHandle<vkDestroyCommandPool>         mUploadPool;
        details::VulkanHandle<vkDestroyFence>               mUploadFence;
        VkCommandBuffer                                     mUploadCommands{VK_NULL_HANDLE};

        details::TextureSlot                               mFont;
        uint64_t                                           mFontVersion;
        std::unordered_map<TextureId, details::TextureSlot> mTextures;
        uint64_t                                           mNextTexture;
        std::vector<details::Frame>                        mFrames;
        size_t                                             mFrameIndex;

        std::vector<details::ViewportOutput>                                   mViewports;
        // One for each surface format, which usually means one.
        std::unordered_map<VkFormat, details::VulkanHandle<vkDestroyPipeline>> mViewportPipelines;
    };

    Result<void> VulkanRenderer::Impl::Initialize()
    {
        return CreateDescriptors()
            .and_then([this] { return CreatePipelineLayout(); })
            .and_then([this]
            {
                return CreatePipeline({
                    mInfo.renderPass, mInfo.subpass, mInfo.colorFormat, mInfo.depthFormat, mInfo.stencilFormat, mInfo.sampleCount
                }, mPipeline);
            })
            .and_then([this] { return CreateUploadObjects(); });
    }

    Result<void> VulkanRenderer::Impl::CreateDescriptors()
    {
        VkSamplerCreateInfo samplerInfo{.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        if (auto result{Create(vkCreateSampler, samplerInfo, mSampler, "vkCreateSampler")}; !result)
            return result;

        VkDescriptorSetLayoutBinding binding{};
        binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

        VkDescriptorSetLayoutCreateInfo layoutInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        layoutInfo.bindingCount = 1;
        layoutInfo.pBindings = &binding;
        if (auto result{
            Create(vkCreateDescriptorSetLayout, layoutInfo, mDescriptorSetLayout, "vkCreateDescriptorSetLayout")
        }; !result)
            return result;

        const VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, mInfo.maxTextures + 1};
        VkDescriptorPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        poolInfo.maxSets = mInfo.maxTextures + 1;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;
        if (auto result{Create(vkCreateDescriptorPool, poolInfo, mDescriptorPool, "vkCreateDescriptorPool")}; !result)
            return result;

        return AllocateDescriptorSet().transform([this](VkDescriptorSet set) { mFont.descriptorSet = set; });
    }

    Result<VkDescriptorSet> VulkanRenderer::Impl::AllocateDescriptorSet() const
    {
        const VkDescriptorSetLayout layout{mDescriptorSetLayout.Get()};
        VkDescriptorSetAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocateInfo.descriptorPool = mDescriptorPool.Get();
        allocateInfo.descriptorSetCount = 1;
        allocateInfo.pSetLayouts = &layout;

        VkDescriptorSet set{VK_NULL_HANDLE};
        return details::check(vkAllocateDescriptorSets(mInfo.device, &allocateInfo, &set), "vkAllocateDescriptorSets")
            .transform([&] { return set; });
    }

    void VulkanRenderer::Impl::WriteDescriptorSet(VkDescriptorSet set, VkImageView view, VkImageLayout layout) const
    {
        const VkDescriptorImageInfo imageInfo{mSampler.Get(), view, layout};
        VkWriteDescriptorSet        write{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = set;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.pImageInfo = &imageInfo;
        vkUpdateDescriptorSets(mInfo.device, 1, &write, 0, nullptr);
    }

    Result<void> VulkanRenderer::Impl::CreatePipelineLayout()
    {
        const VkDescriptorSetLayout setLayout{mDescriptorSetLayout.Get()};
        const VkPushConstantRange   pushConstants{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Vec2)};
        VkPipelineLayoutCreateInfo  layoutInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layoutInfo.setLayoutCount = 1;
        layoutInfo.pSetLayouts = &setLayout;
        layoutInfo.pushConstantRangeCount = 1;
        layoutInfo.pPushConstantRanges = &pushConstants;
        return Create(vkCreatePipelineLayout, layoutInfo, mPipelineLayout, "vkCreatePipelineLayout");
    }

    Result<void> VulkanRenderer::Impl::CreatePipeline(const details::PipelineTarget& target,
                                                      details::VulkanHandle<vkDestroyPipeline>& pipeline) const
    {
        details::VulkanHandle<vkDestroyShaderModule> vertexShader;
        details::VulkanHandle<vkDestroyShaderModule> fragmentShader;

        VkShaderModuleCreateInfo shaderInfo{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        shaderInfo.codeSize = sizeof(details::kVertexShader);
        shaderInfo.pCode = details::kVertexShader;
        if (auto result{Create(vkCreateShaderModule, shaderInfo, vertexShader, "vkCreateShaderModule")}; !result)
            return result;

        shaderInfo.codeSize = sizeof(details::kFragmentShader);
        shaderInfo.pCode = details::kFragmentShader;
        if (auto result{Create(vkCreateShaderModule, shaderInfo, fragmentShader, "vkCreateShaderModule")}; !result)
            return result;

        std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertexShader.Get();
        stages[0].pName = "main";
        stages[1] = stages[0];
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragmentShader.Get();

        const VkVertexInputBindingDescription vertexBinding{0, sizeof(DrawVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const std::array                      attributes{
            VkVertexInputAttributeDescription{0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(DrawVertex, position)},
            VkVertexInputAttributeDescription{1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(DrawVertex, uv)},
            VkVertexInputAttributeDescription{2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(DrawVertex, color)}
        };
        VkPipelineVertexInputStateCreateInfo vertexInput{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
        };
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &vertexBinding;
        vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributes.size());
        vertexInput.pVertexAttributeDescriptions = attributes.data();

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO
        };
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkPipelineViewportStateCreateInfo viewport{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = 1;
        viewport.scissorCount = 1;

        VkPipelineRasterizationStateCreateInfo rasterization{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO
        };
        rasterization.polygonMode = VK_POLYGON_MODE_FILL;
        rasterization.cullMode = VK_CULL_MODE_NONE;
        rasterization.lineWidth = 1.f;

        VkPipelineMultisampleStateCreateInfo multisample{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO
        };
        multisample.rasterizationSamples = target.sampleCount;

        // Needed when the host renders with a depth attachment.
        const VkPipelineDepthStencilStateCreateInfo depthStencil{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO
        };

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.blendEnable = VK_TRUE;
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo blend{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blend.attachmentCount = 1;
        blend.pAttachments = &blendAttachment;

        constexpr std::array             dynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicState{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
        dynamicState.pDynamicStates = dynamicStates.data();

        VkPipelineRenderingCreateInfo renderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        renderingInfo.colorAttachmentCount = 1;
        renderingInfo.pColorAttachmentFormats = &target.colorFormat;
        renderingInfo.depthAttachmentFormat = target.depthFormat;
        renderingInfo.stencilAttachmentFormat = target.stencilFormat;

        VkGraphicsPipelineCreateInfo pipelineInfo{.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        pipelineInfo.pNext = target.renderPass == VK_NULL_HANDLE ? &renderingInfo : nullptr;
        pipelineInfo.stageCount = static_cast<uint32_t>(stages.size());
        pipelineInfo.pStages = stages.data();
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewport;
        pipelineInfo.pRasterizationState = &rasterization;
        pipelineInfo.pMultisampleState = &multisample;
        pipelineInfo.pDepthStencilState = &depthStencil;
        pipelineInfo.pColorBlendState = &blend;
        pipelineInfo.pDynamicState = &dynamicState;
        pipelineInfo.layout = mPipelineLayout.Get();
        pipelineInfo.renderPass = target.renderPass;
        pipelineInfo.subpass = target.subpass;

        VkPipeline handle{VK_NULL_HANDLE};
        return details::check(vkCreateGraphicsPipelines(mInfo.device, mInfo.pipelineCache, 1, &pipelineInfo,
                                                        mInfo.allocator, &handle), "vkCreateGraphicsPipelines")
            .transform([&] { pipeline = {mInfo.device, handle, mInfo.allocator}; });
    }

    Result<void> VulkanRenderer::Impl::CreateUploadObjects()
    {
        VkCommandPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        poolInfo.queueFamilyIndex = mInfo.queueFamily;
        if (auto result{Create(vkCreateCommandPool, poolInfo, mUploadPool, "vkCreateCommandPool")}; !result)
            return result;

        const VkFenceCreateInfo fenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        if (auto result{Create(vkCreateFence, fenceInfo, mUploadFence, "vkCreateFence")}; !result)
            return result;

        VkCommandBufferAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocateInfo.commandPool = mUploadPool.Get();
        allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocateInfo.commandBufferCount = 1;
        return details::check(vkAllocateCommandBuffers(mInfo.device, &allocateInfo, &mUploadCommands),
                              "vkAllocateCommandBuffers");
    }

    std::optional<uint32_t> VulkanRenderer::Impl::FindMemoryType(uint32_t typeBits,
                                                                 VkMemoryPropertyFlags properties) const
    {
        VkPhysicalDeviceMemoryProperties memory;
        vkGetPhysicalDeviceMemoryProperties(mInfo.physicalDevice, &memory);

        for (uint32_t i{}; i < memory.memoryTypeCount; ++i)
            if ((typeBits & (1u << i)) && (memory.memoryTypes[i].propertyFlags & properties) == properties)
                return i;
        return std::nullopt;
    }

    Result<void> VulkanRenderer::Impl::Allocate(const VkMemoryRequirements& requirements,
                                                VkMemoryPropertyFlags properties,
                                                details::VulkanHandle<vkFreeMemory>& memory) const
    {
        const auto type{FindMemoryType(requirements.memoryTypeBits, properties)};
        if (!type)
            return std::unexpected(Error{ErrorCode::RendererFailure, "No suitable Vulkan memory type"});

        VkMemoryAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        allocateInfo.allocationSize = requirements.size;
        allocateInfo.memoryTypeIndex = *type;
        return Create(vkAllocateMemory, allocateInfo, memory, "vkAllocateMemory");
    }

    Result<details::Buffer> VulkanRenderer::Impl::CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage) const
    {
        details::Buffer buffer;
        buffer.size = size;

        VkBufferCreateInfo bufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        bufferInfo.size = size;
        bufferInfo.usage = usage;
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (auto result{Create(vkCreateBuffer, bufferInfo, buffer.buffer, "vkCreateBuffer")}; !result)
            return std::unexpected(std::move(result.error()));

        VkMemoryRequirements requirements;
        vkGetBufferMemoryRequirements(mInfo.device, buffer.buffer.Get(), &requirements);

        return Allocate(requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        buffer.memory)
            .and_then([&]
            {
                return details::check(vkBindBufferMemory(mInfo.device, buffer.buffer.Get(), buffer.memory.Get(), 0),
                                      "vkBindBufferMemory");
            })
            .and_then([&]
            {
                return details::check(vkMapMemory(mInfo.device, buffer.memory.Get(), 0, VK_WHOLE_SIZE, 0,
                                                  &buffer.mapped), "vkMapMemory");
            })
            .transform([&] { return std::move(buffer); });
    }

    Result<details::Texture> VulkanRenderer::Impl::CreateImage(uint32_t width, uint32_t height, VkFormat format) const
    {
        details::Texture texture;
        texture.width = width;
        texture.height = height;

        VkImageCreateInfo imageInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        imageInfo.imageType = VK_IMAGE_TYPE_2D;
        imageInfo.format = format;
        imageInfo.extent = {width, height, 1};
        imageInfo.mipLevels = 1;
        imageInfo.arrayLayers = 1;
        imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        if (auto result{Create(vkCreateImage, imageInfo, texture.image, "vkCreateImage")}; !result)
            return std::unexpected(std::move(result.error()));

        VkMemoryRequirements requirements;
        vkGetImageMemoryRequirements(mInfo.device, texture.image.Get(), &requirements);

        return Allocate(requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, texture.memory)
            .and_then([&]
            {
                return details::check(vkBindImageMemory(mInfo.device, texture.image.Get(), texture.memory.Get(), 0),
                                      "vkBindImageMemory");
            })
            .and_then([&]
            {
                VkImageViewCreateInfo viewInfo{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
                viewInfo.image = texture.image.Get();
                viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
                viewInfo.format = format;
                // Coverage reads as white with alpha, so the shader treats both kinds of texture the same.
                if (format == VK_FORMAT_R8_UNORM)
                    viewInfo.components = {
                        VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_ONE, VK_COMPONENT_SWIZZLE_R
                    };
                viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                return Create(vkCreateImageView, viewInfo, texture.view, "vkCreateImageView");
            })
            .transform([&] { return std::move(texture); });
    }

    Result<void> VulkanRenderer::Impl::Upload(details::Buffer& buffer, const void* data, VkDeviceSize size,
                                              VkBufferUsageFlags usage) const
    {
        if (buffer.size < size)
        {
            auto grown{CreateBuffer(std::max({size, buffer.size * 2, details::kMinBufferSize}), usage)};
            if (!grown)
                return std::unexpected(std::move(grown.error()));
            buffer = std::move(*grown);
        }
        std::memcpy(buffer.mapped, data, size);
        return {};
    }

    void VulkanRenderer::Impl::RecordTextureCopy(VkBuffer staging, const details::Texture& texture,
                                                 bool initialized) const
    {
        VkImageMemoryBarrier barrier{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.oldLayout = initialized ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = texture.image.Get();
        barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

        // Earlier frames may still be sampling the texture.
        vkCmdPipelineBarrier(mUploadCommands, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &barrier);

        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageExtent = {texture.width, texture.height, 1};
        vkCmdCopyBufferToImage(mUploadCommands, staging, texture.image.Get(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                               1, &region);

        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vkCmdPipelineBarrier(mUploadCommands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &barrier);
    }

    Result<void> VulkanRenderer::Impl::UploadPixels(const details::Texture& texture, std::span<const uint8_t> pixels,
                                                    bool initialized) const
    {
        auto staging{CreateBuffer(pixels.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT)};
        if (!staging)
            return std::unexpected(std::move(staging.error()));
        std::memcpy(staging->mapped, pixels.data(), pixels.size());

        if (auto result{details::check(vkResetCommandPool(mInfo.device, mUploadPool.Get(), 0), "vkResetCommandPool")};
            !result)
            return result;

        VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if (auto result{details::check(vkBeginCommandBuffer(mUploadCommands, &beginInfo), "vkBeginCommandBuffer")};
            !result)
            return result;

        RecordTextureCopy(staging->buffer.Get(), texture, initialized);

        if (auto result{details::check(vkEndCommandBuffer(mUploadCommands), "vkEndCommandBuffer")}; !result)
            return result;

        VkSubmitInfo submitInfo{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &mUploadCommands;
        if (auto result{
            details::check(vkQueueSubmit(mInfo.queue, 1, &submitInfo, mUploadFence.Get()), "vkQueueSubmit")
        }; !result)
            return result;

        // The fence also covers every earlier submission to this queue, so afterwards no frame in flight
        // uses the old texture or its descriptor.
        const VkFence fence{mUploadFence.Get()};
        return details::check(vkWaitForFences(mInfo.device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences")
            .and_then([&] { return details::check(vkResetFences(mInfo.device, 1, &fence), "vkResetFences"); });
    }

    Result<void> VulkanRenderer::Impl::UploadFontTexture(const FontTexture& source)
    {
        if (mFont.owned.width == source.width && mFont.owned.height == source.height)
            return UploadPixels(mFont.owned, source.pixels, true).transform([&] { mFontVersion = source.version; });

        auto resized{CreateImage(source.width, source.height, VK_FORMAT_R8_UNORM)};
        if (!resized)
            return std::unexpected(std::move(resized.error()));

        // Uploading waits for every earlier submission to the queue, so afterwards no frame in flight uses the
        // old texture or its descriptor.
        return UploadPixels(*resized, source.pixels, false)
            .transform([&]
            {
                mFont.owned = std::move(*resized);
                WriteDescriptorSet(mFont.descriptorSet, mFont.owned.view.Get(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                mFontVersion = source.version;
            });
    }

    Result<TextureId> VulkanRenderer::Impl::CreateTexture(std::span<const uint8_t> pixels, uint32_t width,
                                                          uint32_t height)
    {
        if (!width || !height || pixels.size() != size_t{width} * height * 4)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Texture pixels do not match width x height x 4"});

        auto image{CreateImage(width, height, VK_FORMAT_R8G8B8A8_UNORM)};
        if (!image)
            return std::unexpected(std::move(image.error()));

        return UploadPixels(*image, pixels, false)
            .and_then([&] { return AddTexture(image->view.Get(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL); })
            .transform([&](TextureId id)
            {
                mTextures[id].owned = std::move(*image);
                return id;
            });
    }

    Result<TextureId> VulkanRenderer::Impl::AddTexture(VkImageView view, VkImageLayout layout)
    {
        if (!view)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "The image view is null"});

        return AllocateDescriptorSet().transform([&](VkDescriptorSet set)
        {
            WriteDescriptorSet(set, view, layout);
            const TextureId id{mNextTexture++};
            mTextures[id].descriptorSet = set;
            return id;
        });
    }

    Result<void> VulkanRenderer::Impl::RemoveTexture(TextureId texture)
    {
        const auto found{mTextures.find(texture)};
        if (found == mTextures.end())
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Unknown texture"});

        return details::check(vkQueueWaitIdle(mInfo.queue), "vkQueueWaitIdle")
            .and_then([&]
            {
                return details::check(vkFreeDescriptorSets(mInfo.device, mDescriptorPool.Get(), 1,
                                                           &found->second.descriptorSet), "vkFreeDescriptorSets");
            })
            .transform([&] { mTextures.erase(found); });
    }

    Result<void> VulkanRenderer::Impl::Render(const DrawData& drawData, VkCommandBuffer commandBuffer)
    {
        mFrameIndex = (mFrameIndex + 1) % mFrames.size();
        return Record(drawData, commandBuffer, mPipeline.Get(), mFrames[mFrameIndex], std::nullopt);
    }

    Result<void> VulkanRenderer::Impl::RenderViewports(std::span<const Viewport> viewports)
    {
        if (!mInfo.createSurface || !mInfo.instance)
            return {};

        const auto isClosed{[viewports](const details::ViewportOutput& output)
        {
            return !std::ranges::contains(viewports, output.id, &Viewport::id);
        }};
        if (std::ranges::any_of(mViewports, isClosed))
        {
            if (auto result{details::check(vkQueueWaitIdle(mInfo.queue), "vkQueueWaitIdle")}; !result)
                return result;
            std::erase_if(mViewports, isClosed);
        }

        for (const auto& viewport : viewports)
            if (auto result{RenderViewport(viewport)}; !result)
                return result;
        return {};
    }

    Result<void> VulkanRenderer::Impl::RenderViewport(const Viewport& viewport)
    {
        auto output{std::ranges::find(mViewports, viewport.id, &details::ViewportOutput::id)};
        if (output == mViewports.end())
        {
            auto swapchain{
                mInfo.createSurface(viewport.id).and_then([this](VkSurfaceKHR surface)
                {
                    return details::VulkanSwapchain::create(mInfo, surface);
                })
            };
            if (!swapchain)
                return std::unexpected(std::move(swapchain.error()));

            details::ViewportOutput created;
            created.id = viewport.id;
            created.swapchain = std::move(*swapchain);
            created.frames.resize(mInfo.framesInFlight);
            mViewports.push_back(std::move(created));
            output = std::prev(mViewports.end());
        }

        const auto& drawData{viewport.drawData};
        if (!output->pending && output->version == drawData.version)
            return {};

        auto& pipeline{mViewportPipelines[output->swapchain->GetFormat()]};
        if (!pipeline.Get())
            if (auto result{CreatePipeline({.renderPass = output->swapchain->GetRenderPass()}, pipeline)}; !result)
                return result;

        const Vec2 size{drawData.displaySize * drawData.scale};
        const VkExtent2D extent{static_cast<uint32_t>(std::lround(size.x)), static_cast<uint32_t>(std::lround(size.y))};
        return output->swapchain->Draw(extent, viewport.background, [&](VkCommandBuffer commands, VkExtent2D actual, size_t frame)
        {
            return Record(drawData, commands, pipeline.Get(), output->frames[frame], actual);
        })
        .transform([&](details::VulkanSwapchain::Status status)
        {
            output->pending = status == details::VulkanSwapchain::Status::Retry;
            output->version = drawData.version;
        });
    }

    bool VulkanRenderer::Impl::NeedsViewportRedraw() const
    {
        return std::ranges::any_of(mViewports, &details::ViewportOutput::pending);
    }

    Result<void> VulkanRenderer::Impl::Record(const DrawData& drawData, VkCommandBuffer commandBuffer, VkPipeline pipeline,
                                              details::Frame& frame, std::optional<VkExtent2D> limit)
    {
        if (drawData.commands.empty() || drawData.displaySize.x <= 0.f || drawData.displaySize.y <= 0.f)
            return {};

        if (mFontVersion != drawData.fontTexture.version)
            if (auto result{UploadFontTexture(drawData.fontTexture)}; !result)
                return result;

        if (frame.version != drawData.version)
        {
            auto result{
                Upload(frame.vertices, drawData.vertices.data(), drawData.vertices.size() * sizeof(DrawVertex),
                       VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)
                .and_then([&]
                {
                    return Upload(frame.indices, drawData.indices.data(), drawData.indices.size() * sizeof(uint32_t),
                                  VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
                })
            };
            if (!result)
                return result;
            frame.version = drawData.version;
        }

        const Vec2       framebuffer{drawData.displaySize * drawData.scale};
        const VkViewport viewport{0.f, 0.f, framebuffer.x, framebuffer.y, 0.f, 1.f};
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

        const VkBuffer         vertexBuffer{frame.vertices.buffer.Get()};
        constexpr VkDeviceSize vertexOffset{};
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer, &vertexOffset);
        vkCmdBindIndexBuffer(commandBuffer, frame.indices.buffer.Get(), 0, VK_INDEX_TYPE_UINT32);
        vkCmdPushConstants(commandBuffer, mPipelineLayout.Get(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Vec2),
                           &drawData.displaySize);

        // A window can still have its old size for a moment after it was resized.
        const Vec2 visible{
            limit ? std::min(framebuffer.x, static_cast<float>(limit->width)) : framebuffer.x,
            limit ? std::min(framebuffer.y, static_cast<float>(limit->height)) : framebuffer.y
        };
        VkDescriptorSet boundSet{VK_NULL_HANDLE};
        for (const auto& command : drawData.commands)
        {
            const auto toPixel{[&](float value, float limit)
            {
                return static_cast<int32_t>(std::round(std::clamp(value * drawData.scale, 0.f, limit)));
            }};
            const auto&   clip{command.clipRect};
            const int32_t left{toPixel(clip.x, visible.x)};
            const int32_t top{toPixel(clip.y, visible.y)};
            const int32_t right{toPixel(clip.x + clip.width, visible.x)};
            const int32_t bottom{toPixel(clip.y + clip.height, visible.y)};
            if (right <= left || bottom <= top || !command.indexCount)
                continue;

            VkDescriptorSet descriptorSet{mFont.descriptorSet};
            if (command.texture != TextureId::FontAtlas)
            {
                const auto found{mTextures.find(command.texture)};
                if (found == mTextures.end())
                    continue;
                descriptorSet = found->second.descriptorSet;
            }

            const VkRect2D scissor{
                {left, top}, {static_cast<uint32_t>(right - left), static_cast<uint32_t>(bottom - top)}
            };
            if (descriptorSet != boundSet)
            {
                vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, mPipelineLayout.Get(), 0, 1,
                                        &descriptorSet, 0, nullptr);
                boundSet = descriptorSet;
            }
            vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
            vkCmdDrawIndexed(commandBuffer, command.indexCount, 1, command.indexOffset, 0, 0);
        }
        return {};
    }

    VulkanRenderer::VulkanRenderer(std::unique_ptr<Impl> impl) : mImpl(std::move(impl))
    {
    }

    VulkanRenderer::~VulkanRenderer() = default;

    Result<std::unique_ptr<VulkanRenderer>> VulkanRenderer::create(const VulkanRendererInfo& info)
    {
        if (!info.physicalDevice || !info.device || !info.queue || !info.framesInFlight)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "VulkanRendererInfo is missing a required field"});
        if (info.renderPass == VK_NULL_HANDLE && info.colorFormat == VK_FORMAT_UNDEFINED)
            return std::unexpected(Error{ErrorCode::InvalidArgument, "Set either renderPass or colorFormat"});

        auto impl{std::make_unique<Impl>(info)};
        if (auto result{impl->Initialize()}; !result)
            return std::unexpected(std::move(result.error()));

        KXUI_LOG(Info, "renderer", "Vulkan is ready");
        return std::unique_ptr<VulkanRenderer>{new VulkanRenderer(std::move(impl))};
    }

    Result<void> VulkanRenderer::RenderViewports(std::span<const Viewport> viewports)
    {
        return mImpl->RenderViewports(viewports);
    }

    bool VulkanRenderer::NeedsViewportRedraw() const
    {
        return mImpl->NeedsViewportRedraw();
    }

    Result<TextureId> VulkanRenderer::CreateTexture(std::span<const uint8_t> pixels, uint32_t width, uint32_t height)
    {
        return mImpl->CreateTexture(pixels, width, height);
    }

    Result<TextureId> VulkanRenderer::AddTexture(VkImageView view, VkImageLayout layout)
    {
        return mImpl->AddTexture(view, layout);
    }

    Result<void> VulkanRenderer::RemoveTexture(TextureId texture)
    {
        return mImpl->RemoveTexture(texture);
    }

    Result<void> VulkanRenderer::RenderDrawData(const DrawData& drawData, VkCommandBuffer commandBuffer)
    {
        return mImpl->Render(drawData, commandBuffer);
    }
}
