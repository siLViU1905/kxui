#pragma once

#include <format>
#include <string_view>

#include <vulkan/vulkan.h>

#include "VulkanHandle.h"
#include "kxui/Core.h"

namespace kxui::details
{
    inline Result<void> check(VkResult result, std::string_view operation)
    {
        if (result == VK_SUCCESS)
            return {};
        return std::unexpected(Error{
            ErrorCode::RendererFailure, std::format("{} failed with VkResult {}", operation, static_cast<int>(result))
        });
    }

    // Wraps a vkCreate function: create_handle(info, vkCreateSampler, createInfo, sampler, "vkCreateSampler").
    template<typename Info, typename CreateFunction, typename CreateInfo, typename T,
             void (VKAPI_PTR* Destroy)(VkDevice, T, const VkAllocationCallbacks*)>
    Result<void> create_handle(const Info& info, CreateFunction create, const CreateInfo& createInfo,
                               VulkanHandle<Destroy>& target, std::string_view operation)
    {
        T handle{VK_NULL_HANDLE};
        return check(create(info.device, &createInfo, info.allocator, &handle), operation)
            .transform([&] { target = {info.device, handle, info.allocator}; });
    }
}
