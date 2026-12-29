#include "VulkanContext.h"

#include <algorithm>
#include <cstdio>
#include <format>
#include <print>
#include <vector>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "Window.h"

namespace vulkan_demo
{
    namespace details
    {
#ifdef NDEBUG
        constexpr bool kEnableValidation{false};
#else
        constexpr bool kEnableValidation{true};
#endif
        constexpr auto kValidationLayer{"VK_LAYER_KHRONOS_validation"};
        constexpr auto kPortabilitySubset{"VK_KHR_portability_subset"};

        VKAPI_ATTR vk::Bool32 VKAPI_CALL debug_callback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
                                                        vk::DebugUtilsMessageTypeFlagsEXT type,
                                                        const vk::DebugUtilsMessengerCallbackDataEXT* callbackData,
                                                        void* userData)
        {
            std::println(stderr, "[vulkan {}] {}", vk::to_string(severity), callbackData->pMessage);
            return vk::False;
        }

        bool has_extension(const std::vector<vk::ExtensionProperties>& available, std::string_view name)
        {
            return std::ranges::any_of(available, [name](const auto& extension)
            {
                return std::string_view{extension.extensionName} == name;
            });
        }

        std::vector<vk::ExtensionProperties> get_device_extensions(const vk::raii::PhysicalDevice& device)
        {
            return device.enumerateDeviceExtensionProperties().value_or(std::vector<vk::ExtensionProperties>{});
        }
    }

    std::unexpected<kxui::Error> make_error(std::string_view operation, vk::Result result)
    {
        return std::unexpected(kxui::Error{
            kxui::ErrorCode::RendererFailure, std::format("{} failed: {}", operation, vk::to_string(result))
        });
    }

    kxui::Result<std::unique_ptr<VulkanContext>> VulkanContext::create(const Window& window)
    {
        std::unique_ptr<VulkanContext> context{new VulkanContext()};

        return context->CreateInstance()
            .and_then([&] { return context->CreateSurface(window); })
            .and_then([&] { return context->PickPhysicalDevice(); })
            .and_then([&] { return context->CreateLogicalDevice(); })
            .transform([&] { return std::move(context); });
    }

    const vk::raii::Instance& VulkanContext::GetInstance() const
    {
        return mInstance;
    }

    const vk::raii::PhysicalDevice& VulkanContext::GetPhysicalDevice() const
    {
        return mPhysicalDevice;
    }

    const vk::raii::Device& VulkanContext::GetDevice() const
    {
        return mDevice;
    }

    const vk::raii::SurfaceKHR& VulkanContext::GetSurface() const
    {
        return mSurface;
    }

    const vk::raii::Queue& VulkanContext::GetQueue() const
    {
        return mQueue;
    }

    uint32_t VulkanContext::GetQueueFamily() const
    {
        return mQueueFamily;
    }

    kxui::Result<void> VulkanContext::CreateInstance()
    {
        uint32_t     glfwExtensionCount{};
        const char** glfwExtensions{glfwGetRequiredInstanceExtensions(&glfwExtensionCount)};
        if (!glfwExtensions)
            return std::unexpected(kxui::Error{kxui::ErrorCode::PlatformFailure, "GLFW found no Vulkan support"});

        std::vector<const char*> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
        std::vector<const char*> layers;
        vk::InstanceCreateFlags  flags;

        const auto availableLayers{
            mContext.enumerateInstanceLayerProperties().value_or(std::vector<vk::LayerProperties>{})
        };
        const auto availableExtensions{
            mContext.enumerateInstanceExtensionProperties().value_or(std::vector<vk::ExtensionProperties>{})
        };

        const bool hasValidation{
            std::ranges::any_of(availableLayers, [](const auto& layer)
            {
                return std::string_view{layer.layerName} == details::kValidationLayer;
            })
        };
        const bool useDebugMessenger{
            details::kEnableValidation && hasValidation &&
            details::has_extension(availableExtensions, vk::EXTDebugUtilsExtensionName)
        };
        if (useDebugMessenger)
        {
            layers.push_back(details::kValidationLayer);
            extensions.push_back(vk::EXTDebugUtilsExtensionName);
        }
        else if (details::kEnableValidation)
            std::println(stderr, "Vulkan validation layers are not available");

        // MoltenVK is only listed when portability drivers are requested.
        if (details::has_extension(availableExtensions, vk::KHRPortabilityEnumerationExtensionName))
        {
            extensions.push_back(vk::KHRPortabilityEnumerationExtensionName);
            flags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
        }

        constexpr vk::ApplicationInfo appInfo{"kxui demo", 1, "kxui", 1, vk::ApiVersion13};
        auto instance{mContext.createInstance({flags, &appInfo, layers, extensions})};
        if (!instance)
            return make_error("createInstance", instance.error());
        mInstance = std::move(*instance);

        if (useDebugMessenger)
        {
            using Severity = vk::DebugUtilsMessageSeverityFlagBitsEXT;
            using Type = vk::DebugUtilsMessageTypeFlagBitsEXT;
            auto messenger{
                mInstance.createDebugUtilsMessengerEXT({
                    {}, Severity::eWarning | Severity::eError, Type::eGeneral | Type::ePerformance | Type::eValidation,
                    &details::debug_callback
                })
            };
            if (!messenger)
                return make_error("createDebugUtilsMessengerEXT", messenger.error());
            mDebugMessenger = std::move(*messenger);
        }
        return {};
    }

    kxui::Result<void> VulkanContext::CreateSurface(const Window& window)
    {
        VkSurfaceKHR surface{};
        const auto   result{glfwCreateWindowSurface(*mInstance, window.GetGlfwWindow(), nullptr, &surface)};
        if (result != VK_SUCCESS)
            return make_error("glfwCreateWindowSurface", static_cast<vk::Result>(result));

        mSurface = vk::raii::SurfaceKHR{mInstance, surface};
        return {};
    }

    kxui::Result<void> VulkanContext::PickPhysicalDevice()
    {
        auto devices{mInstance.enumeratePhysicalDevices()};
        if (!devices)
            return make_error("enumeratePhysicalDevices", devices.error());

        std::erase_if(*devices, [this](const auto& device)
        {
            return !is_device_suitable(device) || !find_queue_family(device, mSurface);
        });
        const auto best{std::ranges::max_element(*devices, {}, score_device)};
        if (best == devices->end())
            return std::unexpected(kxui::Error{kxui::ErrorCode::RendererFailure, "No suitable Vulkan 1.3 GPU found"});

        mPhysicalDevice = std::move(*best);
        mQueueFamily = *find_queue_family(mPhysicalDevice, mSurface);
        return {};
    }

    kxui::Result<void> VulkanContext::CreateLogicalDevice()
    {
        std::vector<const char*> extensions{vk::KHRSwapchainExtensionName};
        // The specification requires enabling it whenever the driver lists it.
        if (details::has_extension(details::get_device_extensions(mPhysicalDevice), details::kPortabilitySubset))
            extensions.push_back(details::kPortabilitySubset);

        vk::PhysicalDeviceVulkan13Features features;
        features.dynamicRendering = vk::True;
        features.synchronization2 = vk::True;

        constexpr float                 queuePriority{1.f};
        const vk::DeviceQueueCreateInfo queueInfo{{}, mQueueFamily, 1, &queuePriority};
        auto device{mPhysicalDevice.createDevice({{}, queueInfo, {}, extensions, nullptr, &features})};
        if (!device)
            return make_error("createDevice", device.error());

        mDevice = std::move(*device);
        mQueue = mDevice.getQueue(mQueueFamily, 0);
        return {};
    }

    bool VulkanContext::is_device_suitable(const vk::raii::PhysicalDevice& device)
    {
        return device.getProperties().apiVersion >= vk::ApiVersion13 &&
               details::has_extension(details::get_device_extensions(device), vk::KHRSwapchainExtensionName);
    }

    uint32_t VulkanContext::score_device(const vk::raii::PhysicalDevice& device)
    {
        switch (device.getProperties().deviceType)
        {
            case vk::PhysicalDeviceType::eDiscreteGpu: return 3;
            case vk::PhysicalDeviceType::eIntegratedGpu: return 2;
            case vk::PhysicalDeviceType::eVirtualGpu: return 1;
            default: return 0;
        }
    }

    std::optional<uint32_t> VulkanContext::find_queue_family(const vk::raii::PhysicalDevice& device,
                                                             const vk::raii::SurfaceKHR& surface)
    {
        const auto families{device.getQueueFamilyProperties()};
        for (uint32_t i{}; i < families.size(); ++i)
            if ((families[i].queueFlags & vk::QueueFlagBits::eGraphics) &&
                device.getSurfaceSupportKHR(i, surface).value_or(vk::False))
                return i;
        return std::nullopt;
    }
}
