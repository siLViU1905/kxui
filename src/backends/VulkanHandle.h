#pragma once

#include <utility>

#include <vulkan/vulkan.h>

namespace kxui::details
{
    template<auto Destroy>
    class VulkanHandle;

    template<typename T, void (VKAPI_PTR* Destroy)(VkDevice, T, const VkAllocationCallbacks*)>
    class VulkanHandle<Destroy>
    {
    public:
        VulkanHandle() = default;
        VulkanHandle(VkDevice device, T handle, const VkAllocationCallbacks* allocator) : mDevice(device),
                                                                                         mHandle(handle),
                                                                                         mAllocator(allocator)
        {
        }

        VulkanHandle(const VulkanHandle&) = delete;
        VulkanHandle& operator=(const VulkanHandle&) = delete;

        VulkanHandle(VulkanHandle&& other) noexcept : mDevice(other.mDevice),
                                                      mHandle(std::exchange(other.mHandle, VK_NULL_HANDLE)),
                                                      mAllocator(other.mAllocator)
        {
        }

        VulkanHandle& operator=(VulkanHandle&& other) noexcept
        {
            if (this != &other)
            {
                Reset();
                mDevice = other.mDevice;
                mHandle = std::exchange(other.mHandle, VK_NULL_HANDLE);
                mAllocator = other.mAllocator;
            }
            return *this;
        }

        ~VulkanHandle()
        {
            Reset();
        }

        void Reset()
        {
            if (mHandle != VK_NULL_HANDLE)
                Destroy(mDevice, std::exchange(mHandle, VK_NULL_HANDLE), mAllocator);
        }

        T Get() const { return mHandle; }

    private:
        VkDevice                     mDevice{VK_NULL_HANDLE};
        T                            mHandle{VK_NULL_HANDLE};
        const VkAllocationCallbacks* mAllocator{};
    };
}
