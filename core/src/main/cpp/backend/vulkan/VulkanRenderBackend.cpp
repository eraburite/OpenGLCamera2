/** VulkanRenderBackend.cpp —— 消费算法 RGBA 输出的 Vulkan 后端实现。 */

#include "VulkanRenderBackend.h"
#include "LogUtil.h"
#include "ImageDef.h"

#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
#include <android/native_window.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <vector>

#include "VulkanShaders.h"
#endif

namespace {
constexpr float kPi = 3.14159265358979323846f;

struct Vertex {
    float position[2];
    float texCoord[2];
};
}

struct VulkanRenderBackend::Impl
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    ANativeWindow *window = nullptr;

    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    uint32_t queueFamilyIndex = 0;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    VkQueue presentQueue = VK_NULL_HANDLE;

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkFormat swapchainImageFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D swapchainExtent = {0, 0};
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;
    std::vector<VkFramebuffer> framebuffers;

    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;

    VkCommandPool commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers;

    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory vertexBufferMemory = VK_NULL_HANDLE;
    bool vertexBufferDirty = true;

    VkSampler textureSampler = VK_NULL_HANDLE;
    VkImage textureImage = VK_NULL_HANDLE;
    VkDeviceMemory textureImageMemory = VK_NULL_HANDLE;
    VkImageView textureImageView = VK_NULL_HANDLE;
    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingBufferMemory = VK_NULL_HANDLE;
    VkImageLayout textureLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    uint32_t textureWidth = 0;
    uint32_t textureHeight = 0;

    VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
    VkSemaphore renderFinishedSemaphore = VK_NULL_HANDLE;
    VkFence inFlightFence = VK_NULL_HANDLE;

    // Impl 是独立嵌套类，不能直接访问 IRenderBackend 的 protected 成员。
    TransformMatrix transform;
    size_t viewportWidth = 0;
    size_t viewportHeight = 0;

    NativeImage algorithmImage;
    std::mutex algorithmMutex;
    bool algorithmMode = false;
    bool algorithmDirty = false;
    bool swapchainDirty = false;
    bool vulkanReady = false;

    bool CheckResult(VkResult result, const char *operation)
    {
        if (result == VK_SUCCESS) return true;
        LOGCATE("VulkanRenderBackend: %s failed, VkResult=%d", operation, result);
        return false;
    }

    uint32_t FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties)
    {
        VkPhysicalDeviceMemoryProperties memoryProperties;
        vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);
        for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i)
        {
            if ((typeFilter & (1u << i)) != 0 &&
                (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties)
            {
                return i;
            }
        }
        return UINT32_MAX;
    }

    bool CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags properties, VkBuffer &buffer,
                      VkDeviceMemory &memory)
    {
        VkBufferCreateInfo bufferInfo{};
        bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufferInfo.size = size;
        bufferInfo.usage = usage;
        bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (!CheckResult(vkCreateBuffer(device, &bufferInfo, nullptr, &buffer), "vkCreateBuffer"))
        {
            return false;
        }

        VkMemoryRequirements requirements;
        vkGetBufferMemoryRequirements(device, buffer, &requirements);
        uint32_t memoryType = FindMemoryType(requirements.memoryTypeBits, properties);
        if (memoryType == UINT32_MAX)
        {
            LOGCATE("VulkanRenderBackend: no compatible memory type for buffer");
            return false;
        }

        VkMemoryAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocateInfo.allocationSize = requirements.size;
        allocateInfo.memoryTypeIndex = memoryType;
        if (!CheckResult(vkAllocateMemory(device, &allocateInfo, nullptr, &memory),
                         "vkAllocateMemory(buffer)"))
        {
            return false;
        }
        return CheckResult(vkBindBufferMemory(device, buffer, memory, 0), "vkBindBufferMemory");
    }

    bool CreateImage(uint32_t width, uint32_t height, VkFormat format,
                     VkImageUsageFlags usage, VkImage &image, VkDeviceMemory &memory)
    {
        VkImageCreateInfo imageInfo{};
        imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        imageInfo.imageType = VK_IMAGE_TYPE_2D;
        imageInfo.format = format;
        imageInfo.extent = {width, height, 1};
        imageInfo.mipLevels = 1;
        imageInfo.arrayLayers = 1;
        imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
        imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
        imageInfo.usage = usage;
        imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        if (!CheckResult(vkCreateImage(device, &imageInfo, nullptr, &image), "vkCreateImage"))
        {
            return false;
        }

        VkMemoryRequirements requirements;
        vkGetImageMemoryRequirements(device, image, &requirements);
        uint32_t memoryType = FindMemoryType(requirements.memoryTypeBits,
                                             VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (memoryType == UINT32_MAX)
        {
            LOGCATE("VulkanRenderBackend: no device-local memory type for image");
            return false;
        }

        VkMemoryAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocateInfo.allocationSize = requirements.size;
        allocateInfo.memoryTypeIndex = memoryType;
        if (!CheckResult(vkAllocateMemory(device, &allocateInfo, nullptr, &memory),
                         "vkAllocateMemory(image)"))
        {
            return false;
        }
        return CheckResult(vkBindImageMemory(device, image, memory, 0), "vkBindImageMemory");
    }

    bool CreateImageView(VkImage image, VkFormat format, VkImageView &imageView)
    {
        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = format;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.baseArrayLayer = 0;
        viewInfo.subresourceRange.layerCount = 1;
        return CheckResult(vkCreateImageView(device, &viewInfo, nullptr, &imageView),
                           "vkCreateImageView");
    }

    void TransitionImageLayout(VkImageLayout oldLayout, VkImageLayout newLayout)
    {
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = oldLayout;
        barrier.newLayout = newLayout;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = textureImage;
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        barrier.subresourceRange.baseMipLevel = 0;
        barrier.subresourceRange.levelCount = 1;
        barrier.subresourceRange.baseArrayLayer = 0;
        barrier.subresourceRange.layerCount = 1;

        VkPipelineStageFlags sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        VkPipelineStageFlags destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
            newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        {
            barrier.srcAccessMask = 0;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        } else if (oldLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL &&
                   newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        {
            sourceStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
                   newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        {
            sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        } else
        {
            LOGCATE("VulkanRenderBackend: unsupported image layout transition %d -> %d",
                    oldLayout, newLayout);
            return;
        }

        VkCommandBufferAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocateInfo.commandPool = commandPool;
        allocateInfo.commandBufferCount = 1;

        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        if (!CheckResult(vkAllocateCommandBuffers(device, &allocateInfo, &commandBuffer),
                         "vkAllocateCommandBuffers(transition)"))
        {
            return;
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(commandBuffer, &beginInfo);
        vkCmdPipelineBarrier(commandBuffer, sourceStage, destinationStage, 0, 0, nullptr, 0,
                             nullptr, 1, &barrier);
        vkEndCommandBuffer(commandBuffer);

        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        vkQueueSubmit(graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
        vkQueueWaitIdle(graphicsQueue);
        vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
        textureLayout = newLayout;
    }

    bool CreateTexture(uint32_t width, uint32_t height, const uint8_t *pixels)
    {
        if (width == 0 || height == 0 || pixels == nullptr) return false;

        VkDeviceSize imageSize = static_cast<VkDeviceSize>(width) * height * 4;
        if (!CreateBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          stagingBuffer, stagingBufferMemory))
        {
            return false;
        }

        if (!CreateImage(width, height, VK_FORMAT_R8G8B8A8_UNORM,
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                         textureImage, textureImageMemory))
        {
            return false;
        }
        textureLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        void *mapped = nullptr;
        if (!CheckResult(vkMapMemory(device, stagingBufferMemory, 0, imageSize, 0, &mapped),
                         "vkMapMemory"))
        {
            return false;
        }
        memcpy(mapped, pixels, static_cast<size_t>(imageSize));
        vkUnmapMemory(device, stagingBufferMemory);

        TransitionImageLayout(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        VkCommandBufferAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocateInfo.commandPool = commandPool;
        allocateInfo.commandBufferCount = 1;
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        if (!CheckResult(vkAllocateCommandBuffers(device, &allocateInfo, &commandBuffer),
                         "vkAllocateCommandBuffers(copy)"))
        {
            return false;
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(commandBuffer, &beginInfo);
        VkBufferImageCopy copyRegion{};
        copyRegion.bufferOffset = 0;
        copyRegion.bufferRowLength = 0;
        copyRegion.bufferImageHeight = 0;
        copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        copyRegion.imageSubresource.mipLevel = 0;
        copyRegion.imageSubresource.baseArrayLayer = 0;
        copyRegion.imageSubresource.layerCount = 1;
        copyRegion.imageExtent = {width, height, 1};
        vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, textureImage,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegion);
        vkEndCommandBuffer(commandBuffer);

        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        if (!CheckResult(vkQueueSubmit(graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE),
                         "vkQueueSubmit(copy)"))
        {
            vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
            return false;
        }
        vkQueueWaitIdle(graphicsQueue);
        vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);

        TransitionImageLayout(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (!CreateImageView(textureImage, VK_FORMAT_R8G8B8A8_UNORM, textureImageView))
        {
            return false;
        }
        textureWidth = width;
        textureHeight = height;
        return true;
    }

    void DestroyTexture()
    {
        if (textureImageView != VK_NULL_HANDLE)
        {
            vkDestroyImageView(device, textureImageView, nullptr);
            textureImageView = VK_NULL_HANDLE;
        }
        if (textureImage != VK_NULL_HANDLE)
        {
            vkDestroyImage(device, textureImage, nullptr);
            textureImage = VK_NULL_HANDLE;
        }
        if (textureImageMemory != VK_NULL_HANDLE)
        {
            vkFreeMemory(device, textureImageMemory, nullptr);
            textureImageMemory = VK_NULL_HANDLE;
        }
        if (stagingBuffer != VK_NULL_HANDLE)
        {
            vkDestroyBuffer(device, stagingBuffer, nullptr);
            stagingBuffer = VK_NULL_HANDLE;
        }
        if (stagingBufferMemory != VK_NULL_HANDLE)
        {
            vkFreeMemory(device, stagingBufferMemory, nullptr);
            stagingBufferMemory = VK_NULL_HANDLE;
        }
        textureLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        textureWidth = 0;
        textureHeight = 0;
    }

    bool EnsureAlgorithmTexture()
    {
        NativeImage *source = nullptr;
        {
            std::lock_guard<std::mutex> lock(algorithmMutex);
            if (!algorithmDirty || algorithmImage.ppPlane[0] == nullptr) return false;
            source = &algorithmImage;
        }

        if (source->format != IMAGE_FORMAT_RGBA)
        {
            LOGCATE("VulkanRenderBackend: algorithm output must be RGBA, got %d", source->format);
            return false;
        }

        if (source->width != static_cast<int>(textureWidth) ||
            source->height != static_cast<int>(textureHeight))
        {
            DestroyTexture();
            if (!CreateTexture(static_cast<uint32_t>(source->width),
                               static_cast<uint32_t>(source->height),
                               source->ppPlane[0]))
            {
                return false;
            }
            UpdateDescriptorSet();
        } else
        {
            VkDeviceSize imageSize = static_cast<VkDeviceSize>(source->width) * source->height * 4;
            void *mapped = nullptr;
            if (!CheckResult(vkMapMemory(device, stagingBufferMemory, 0, imageSize, 0, &mapped),
                             "vkMapMemory(update)"))
            {
                return false;
            }
            memcpy(mapped, source->ppPlane[0], static_cast<size_t>(imageSize));
            vkUnmapMemory(device, stagingBufferMemory);
            TransitionImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                  VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

            VkCommandBufferAllocateInfo allocateInfo{};
            allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocateInfo.commandPool = commandPool;
            allocateInfo.commandBufferCount = 1;
            VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
            if (!CheckResult(vkAllocateCommandBuffers(device, &allocateInfo, &commandBuffer),
                             "vkAllocateCommandBuffers(update)"))
            {
                return false;
            }
            VkCommandBufferBeginInfo beginInfo{};
            beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            vkBeginCommandBuffer(commandBuffer, &beginInfo);
            VkBufferImageCopy copyRegion{};
            copyRegion.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            copyRegion.imageSubresource.layerCount = 1;
            copyRegion.imageExtent = {textureWidth, textureHeight, 1};
            vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, textureImage,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegion);
            vkEndCommandBuffer(commandBuffer);
            VkSubmitInfo submitInfo{};
            submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &commandBuffer;
            vkQueueSubmit(graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
            vkQueueWaitIdle(graphicsQueue);
            vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
            TransitionImageLayout(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }

        {
            std::lock_guard<std::mutex> lock(algorithmMutex);
            algorithmDirty = false;
        }
        return true;
    }

    bool CreateInstance()
    {
        const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME,
                                    VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
        VkApplicationInfo applicationInfo{};
        applicationInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        applicationInfo.pApplicationName = "OpenGLCamera2";
        applicationInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        applicationInfo.pEngineName = "OpenGLCamera2Core";
        applicationInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        applicationInfo.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        createInfo.pApplicationInfo = &applicationInfo;
        createInfo.enabledExtensionCount = 2;
        createInfo.ppEnabledExtensionNames = extensions;
        return CheckResult(vkCreateInstance(&createInfo, nullptr, &instance), "vkCreateInstance");
    }

    bool CreateSurface()
    {
        PFN_vkCreateAndroidSurfaceKHR createAndroidSurface =
                reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
                        vkGetInstanceProcAddr(instance, "vkCreateAndroidSurfaceKHR"));
        if (createAndroidSurface == nullptr)
        {
            LOGCATE("VulkanRenderBackend: vkCreateAndroidSurfaceKHR unavailable");
            return false;
        }
        VkAndroidSurfaceCreateInfoKHR surfaceInfo{};
        surfaceInfo.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        surfaceInfo.window = window;
        return CheckResult(createAndroidSurface(instance, &surfaceInfo, nullptr, &surface),
                           "vkCreateAndroidSurfaceKHR");
    }

    bool SelectPhysicalDevice()
    {
        uint32_t deviceCount = 0;
        vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
        if (deviceCount == 0) return false;

        std::vector<VkPhysicalDevice> devices(deviceCount);
        vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());
        for (VkPhysicalDevice candidate : devices)
        {
            uint32_t familyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
            std::vector<VkQueueFamilyProperties> families(familyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
            for (uint32_t i = 0; i < familyCount; ++i)
            {
                VkBool32 supportsPresent = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &supportsPresent);
                if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 &&
                    supportsPresent == VK_TRUE)
                {
                    physicalDevice = candidate;
                    queueFamilyIndex = i;
                    return true;
                }
            }
        }
        LOGCATE("VulkanRenderBackend: no physical device with graphics+present queue");
        return false;
    }

    bool CreateDevice()
    {
        uint32_t extensionCount = 0;
        vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount, nullptr);
        std::vector<VkExtensionProperties> extensions(extensionCount);
        vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount,
                                             extensions.data());
        bool hasSwapchain = false;
        for (const VkExtensionProperties &extension : extensions)
        {
            if (strcmp(extension.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0)
            {
                hasSwapchain = true;
                break;
            }
        }
        if (!hasSwapchain)
        {
            LOGCATE("VulkanRenderBackend: VK_KHR_swapchain not supported");
            return false;
        }

        float queuePriority = 1.0f;
        VkDeviceQueueCreateInfo queueInfo{};
        queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueInfo.queueFamilyIndex = queueFamilyIndex;
        queueInfo.queueCount = 1;
        queueInfo.pQueuePriorities = &queuePriority;

        const char *deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        VkDeviceCreateInfo deviceInfo{};
        deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        deviceInfo.queueCreateInfoCount = 1;
        deviceInfo.pQueueCreateInfos = &queueInfo;
        deviceInfo.enabledExtensionCount = 1;
        deviceInfo.ppEnabledExtensionNames = deviceExtensions;

        if (!CheckResult(vkCreateDevice(physicalDevice, &deviceInfo, nullptr, &device),
                         "vkCreateDevice"))
        {
            return false;
        }
        vkGetDeviceQueue(device, queueFamilyIndex, 0, &graphicsQueue);
        presentQueue = graphicsQueue;
        return true;
    }

    bool QuerySwapchainSupport(VkSurfaceCapabilitiesKHR &capabilities,
                               std::vector<VkSurfaceFormatKHR> &formats,
                               std::vector<VkPresentModeKHR> &presentModes)
    {
        if (!CheckResult(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface,
                                                                   &capabilities),
                         "vkGetPhysicalDeviceSurfaceCapabilitiesKHR"))
        {
            return false;
        }

        uint32_t formatCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
        formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());

        uint32_t modeCount = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount, nullptr);
        presentModes.resize(modeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &modeCount,
                                                  presentModes.data());
        return !formats.empty() && !presentModes.empty();
    }

    VkSurfaceFormatKHR ChooseSurfaceFormat(const std::vector<VkSurfaceFormatKHR> &formats)
    {
        for (const VkSurfaceFormatKHR &format : formats)
        {
            if ((format.format == VK_FORMAT_R8G8B8A8_UNORM ||
                 format.format == VK_FORMAT_B8G8R8A8_UNORM) &&
                format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            {
                return format;
            }
        }
        return formats.front();
    }

    VkPresentModeKHR ChoosePresentMode(const std::vector<VkPresentModeKHR> &modes)
    {
        for (VkPresentModeKHR mode : modes)
        {
            if (mode == VK_PRESENT_MODE_FIFO_KHR) return mode;
        }
        return modes.front();
    }

    VkExtent2D ChooseExtent(const VkSurfaceCapabilitiesKHR &capabilities)
    {
        if (capabilities.currentExtent.width != UINT32_MAX) return capabilities.currentExtent;
        VkExtent2D extent = {static_cast<uint32_t>(viewportWidth),
                             static_cast<uint32_t>(viewportHeight)};
        extent.width = std::max(capabilities.minImageExtent.width,
                                std::min(capabilities.maxImageExtent.width, extent.width));
        extent.height = std::max(capabilities.minImageExtent.height,
                                 std::min(capabilities.maxImageExtent.height, extent.height));
        return extent;
    }

    bool CreateSwapchain()
    {
        VkSurfaceCapabilitiesKHR capabilities{};
        std::vector<VkSurfaceFormatKHR> formats;
        std::vector<VkPresentModeKHR> presentModes;
        if (!QuerySwapchainSupport(capabilities, formats, presentModes)) return false;

        VkSurfaceFormatKHR surfaceFormat = ChooseSurfaceFormat(formats);
        VkPresentModeKHR presentMode = ChoosePresentMode(presentModes);
        VkExtent2D extent = ChooseExtent(capabilities);
        uint32_t imageCount = std::max(capabilities.minImageCount, 2u);
        if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount)
        {
            imageCount = capabilities.maxImageCount;
        }

        VkSwapchainCreateInfoKHR createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = surface;
        createInfo.minImageCount = imageCount;
        createInfo.imageFormat = surfaceFormat.format;
        createInfo.imageColorSpace = surfaceFormat.colorSpace;
        createInfo.imageExtent = extent;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.preTransform = (capabilities.supportedTransforms &
                                   VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)
                                          ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
                                          : capabilities.currentTransform;
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        createInfo.presentMode = presentMode;
        createInfo.clipped = VK_TRUE;

        if (!CheckResult(vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapchain),
                         "vkCreateSwapchainKHR"))
        {
            return false;
        }

        swapchainImageFormat = surfaceFormat.format;
        swapchainExtent = extent;
        uint32_t actualCount = 0;
        vkGetSwapchainImagesKHR(device, swapchain, &actualCount, nullptr);
        swapchainImages.resize(actualCount);
        vkGetSwapchainImagesKHR(device, swapchain, &actualCount, swapchainImages.data());
        swapchainImageViews.resize(actualCount);
        for (uint32_t i = 0; i < actualCount; ++i)
        {
            if (!CreateImageView(swapchainImages[i], swapchainImageFormat, swapchainImageViews[i]))
            {
                return false;
            }
        }
        return true;
    }

    void DestroySwapchain()
    {
        if (!commandBuffers.empty())
        {
            vkFreeCommandBuffers(device, commandPool,
                                 static_cast<uint32_t>(commandBuffers.size()),
                                 commandBuffers.data());
            commandBuffers.clear();
        }
        for (VkFramebuffer framebuffer : framebuffers)
        {
            vkDestroyFramebuffer(device, framebuffer, nullptr);
        }
        framebuffers.clear();
        for (VkImageView imageView : swapchainImageViews)
        {
            vkDestroyImageView(device, imageView, nullptr);
        }
        swapchainImageViews.clear();
        if (swapchain != VK_NULL_HANDLE)
        {
            vkDestroySwapchainKHR(device, swapchain, nullptr);
            swapchain = VK_NULL_HANDLE;
        }
        swapchainImages.clear();
    }

    bool CreateRenderPass()
    {
        VkAttachmentDescription attachment{};
        attachment.format = swapchainImageFormat;
        attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentReference colorReference{};
        colorReference.attachment = 0;
        colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &colorReference;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.srcAccessMask = 0;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo renderPassInfo{};
        renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        renderPassInfo.attachmentCount = 1;
        renderPassInfo.pAttachments = &attachment;
        renderPassInfo.subpassCount = 1;
        renderPassInfo.pSubpasses = &subpass;
        renderPassInfo.dependencyCount = 1;
        renderPassInfo.pDependencies = &dependency;
        return CheckResult(vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass),
                           "vkCreateRenderPass");
    }

    bool CreateDescriptorResources()
    {
        VkDescriptorSetLayoutBinding binding{};
        binding.binding = 0;
        binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        binding.descriptorCount = 1;
        binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        VkDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = 1;
        layoutInfo.pBindings = &binding;
        if (!CheckResult(vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr,
                                                     &descriptorSetLayout),
                         "vkCreateDescriptorSetLayout"))
        {
            return false;
        }

        VkDescriptorPoolSize poolSize{};
        poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        poolSize.descriptorCount = 1;
        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;
        return CheckResult(vkCreateDescriptorPool(device, &poolInfo, nullptr, &descriptorPool),
                           "vkCreateDescriptorPool");
    }

    bool AllocateDescriptorSet()
    {
        VkDescriptorSetAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocateInfo.descriptorPool = descriptorPool;
        allocateInfo.descriptorSetCount = 1;
        allocateInfo.pSetLayouts = &descriptorSetLayout;
        return CheckResult(vkAllocateDescriptorSets(device, &allocateInfo, &descriptorSet),
                           "vkAllocateDescriptorSets");
    }

    void UpdateDescriptorSet()
    {
        if (descriptorSet == VK_NULL_HANDLE || textureImageView == VK_NULL_HANDLE) return;
        VkDescriptorImageInfo imageInfo{};
        imageInfo.sampler = textureSampler;
        imageInfo.imageView = textureImageView;
        imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = descriptorSet;
        write.dstBinding = 0;
        write.dstArrayElement = 0;
        write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        write.descriptorCount = 1;
        write.pImageInfo = &imageInfo;
        vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
    }

    bool CreatePipeline()
    {
        VkShaderModule vertexModule = VK_NULL_HANDLE;
        VkShaderModule fragmentModule = VK_NULL_HANDLE;
        VkShaderModuleCreateInfo vertexModuleInfo{};
        vertexModuleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        vertexModuleInfo.codeSize = kVulkanRgbVertexSpvSize * sizeof(uint32_t);
        vertexModuleInfo.pCode = kVulkanRgbVertexSpv;
        if (!CheckResult(vkCreateShaderModule(device, &vertexModuleInfo, nullptr, &vertexModule),
                         "vkCreateShaderModule(vertex)"))
        {
            return false;
        }

        VkShaderModuleCreateInfo fragmentModuleInfo{};
        fragmentModuleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        fragmentModuleInfo.codeSize = kVulkanRgbFragmentSpvSize * sizeof(uint32_t);
        fragmentModuleInfo.pCode = kVulkanRgbFragmentSpv;
        if (!CheckResult(vkCreateShaderModule(device, &fragmentModuleInfo, nullptr, &fragmentModule),
                         "vkCreateShaderModule(fragment)"))
        {
            vkDestroyShaderModule(device, vertexModule, nullptr);
            return false;
        }

        VkPipelineShaderStageCreateInfo vertexStage{};
        vertexStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vertexStage.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vertexStage.module = vertexModule;
        vertexStage.pName = "main";
        VkPipelineShaderStageCreateInfo fragmentStage{};
        fragmentStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragmentStage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragmentStage.module = fragmentModule;
        fragmentStage.pName = "main";
        VkPipelineShaderStageCreateInfo stages[] = {vertexStage, fragmentStage};

        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        VkVertexInputAttributeDescription attributes[2]{};
        attributes[0].binding = 0;
        attributes[0].location = 0;
        attributes[0].format = VK_FORMAT_R32G32_SFLOAT;
        attributes[0].offset = offsetof(Vertex, position);
        attributes[1].binding = 0;
        attributes[1].location = 1;
        attributes[1].format = VK_FORMAT_R32G32_SFLOAT;
        attributes[1].offset = offsetof(Vertex, texCoord);

        VkPipelineVertexInputStateCreateInfo vertexInput{};
        vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = 2;
        vertexInput.pVertexAttributeDescriptions = attributes;

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
        inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;

        VkPipelineViewportStateCreateInfo viewportState{};
        viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicState{};
        dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamicState.dynamicStateCount = 2;
        dynamicState.pDynamicStates = dynamicStates;

        VkPipelineRasterizationStateCreateInfo rasterization{};
        rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterization.polygonMode = VK_POLYGON_MODE_FILL;
        rasterization.cullMode = VK_CULL_MODE_NONE;
        rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rasterization.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisample{};
        multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.blendEnable = VK_FALSE;
        blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo colorBlend{};
        colorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        colorBlend.attachmentCount = 1;
        colorBlend.pAttachments = &blendAttachment;

        VkPipelineLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layoutInfo.setLayoutCount = 1;
        layoutInfo.pSetLayouts = &descriptorSetLayout;
        if (!CheckResult(vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout),
                         "vkCreatePipelineLayout"))
        {
            vkDestroyShaderModule(device, vertexModule, nullptr);
            vkDestroyShaderModule(device, fragmentModule, nullptr);
            return false;
        }

        VkGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = stages;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterization;
        pipelineInfo.pMultisampleState = &multisample;
        pipelineInfo.pColorBlendState = &colorBlend;
        pipelineInfo.pDynamicState = &dynamicState;
        pipelineInfo.layout = pipelineLayout;
        pipelineInfo.renderPass = renderPass;
        pipelineInfo.subpass = 0;

        VkResult result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo,
                                                    nullptr, &pipeline);
        vkDestroyShaderModule(device, vertexModule, nullptr);
        vkDestroyShaderModule(device, fragmentModule, nullptr);
        return CheckResult(result, "vkCreateGraphicsPipelines");
    }

    void DestroyPipeline()
    {
        if (pipeline != VK_NULL_HANDLE)
        {
            vkDestroyPipeline(device, pipeline, nullptr);
            pipeline = VK_NULL_HANDLE;
        }
        if (pipelineLayout != VK_NULL_HANDLE)
        {
            vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
            pipelineLayout = VK_NULL_HANDLE;
        }
        if (renderPass != VK_NULL_HANDLE)
        {
            vkDestroyRenderPass(device, renderPass, nullptr);
            renderPass = VK_NULL_HANDLE;
        }
    }

    void UpdateVertexBuffer()
    {
        if (vertexBuffer == VK_NULL_HANDLE) return;

        float radians = kPi * transform.degree / 180.0f;
        if (transform.mirror == 0)
        {
            if (transform.degree == 270) radians = kPi * 0.5f;
            else if (transform.degree == 180) radians = kPi;
            else if (transform.degree == 90) radians = kPi * 1.5f;
        } else if (transform.mirror == 1)
        {
            if (transform.degree == 90) radians = kPi * 0.5f;
            else if (transform.degree == 180) radians = kPi;
            else if (transform.degree == 270) radians = kPi * 1.5f;
        }

        float factorX = (transform.mirror == 1 ? -1.0f : 1.0f) * transform.scaleX;
        float factorY = (transform.mirror == 2 ? -1.0f : 1.0f) * transform.scaleY;
        float cosine = cosf(radians);
        float sine = sinf(radians);

        const float positions[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
        const float uvs[4][2] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
        Vertex vertices[4]{};
        for (int i = 0; i < 4; ++i)
        {
            float x = positions[i][0] * factorX;
            float y = positions[i][1] * factorY;
            vertices[i].position[0] = x * cosine - y * sine + transform.translateX;
            vertices[i].position[1] = x * sine + y * cosine + transform.translateY;
            vertices[i].texCoord[0] = uvs[i][0];
            vertices[i].texCoord[1] = uvs[i][1];
        }

        void *mapped = nullptr;
        if (CheckResult(vkMapMemory(device, vertexBufferMemory, 0, sizeof(vertices), 0, &mapped),
                        "vkMapMemory(vertex)"))
        {
            memcpy(mapped, vertices, sizeof(vertices));
            vkUnmapMemory(device, vertexBufferMemory);
            vertexBufferDirty = false;
        }
    }

    bool CreateVertexBuffer()
    {
        if (!CreateBuffer(sizeof(Vertex) * 4, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          vertexBuffer, vertexBufferMemory))
        {
            return false;
        }
        vertexBufferDirty = true;
        UpdateVertexBuffer();
        return true;
    }

    bool CreateSampler()
    {
        VkSamplerCreateInfo samplerInfo{};
        samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = VK_FILTER_LINEAR;
        samplerInfo.minFilter = VK_FILTER_LINEAR;
        samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
        samplerInfo.unnormalizedCoordinates = VK_FALSE;
        samplerInfo.compareEnable = VK_FALSE;
        samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        samplerInfo.maxLod = 1.0f;
        return CheckResult(vkCreateSampler(device, &samplerInfo, nullptr, &textureSampler),
                           "vkCreateSampler");
    }

    bool CreateFramebuffers()
    {
        framebuffers.resize(swapchainImageViews.size());
        for (size_t i = 0; i < swapchainImageViews.size(); ++i)
        {
            VkImageView attachments[] = {swapchainImageViews[i]};
            VkFramebufferCreateInfo framebufferInfo{};
            framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebufferInfo.renderPass = renderPass;
            framebufferInfo.attachmentCount = 1;
            framebufferInfo.pAttachments = attachments;
            framebufferInfo.width = swapchainExtent.width;
            framebufferInfo.height = swapchainExtent.height;
            framebufferInfo.layers = 1;
            if (!CheckResult(vkCreateFramebuffer(device, &framebufferInfo, nullptr,
                                                 &framebuffers[i]),
                             "vkCreateFramebuffer"))
            {
                return false;
            }
        }
        return true;
    }

    bool CreateCommandBuffers()
    {
        VkCommandBufferAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocateInfo.commandPool = commandPool;
        allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocateInfo.commandBufferCount = static_cast<uint32_t>(framebuffers.size());
        commandBuffers.resize(framebuffers.size());
        return CheckResult(vkAllocateCommandBuffers(device, &allocateInfo, commandBuffers.data()),
                           "vkAllocateCommandBuffers(render)");
    }

    void RecordCommandBuffers()
    {
        for (size_t i = 0; i < commandBuffers.size(); ++i)
        {
            VkCommandBufferBeginInfo beginInfo{};
            beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            if (!CheckResult(vkBeginCommandBuffer(commandBuffers[i], &beginInfo),
                             "vkBeginCommandBuffer"))
            {
                return;
            }

            VkClearValue clearColor{};
            clearColor.color.float32[0] = 0.0f;
            clearColor.color.float32[1] = 0.0f;
            clearColor.color.float32[2] = 0.0f;
            clearColor.color.float32[3] = 1.0f;
            VkRenderPassBeginInfo renderPassInfo{};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            renderPassInfo.renderPass = renderPass;
            renderPassInfo.framebuffer = framebuffers[i];
            renderPassInfo.renderArea.offset = {0, 0};
            renderPassInfo.renderArea.extent = swapchainExtent;
            renderPassInfo.clearValueCount = 1;
            renderPassInfo.pClearValues = &clearColor;
            vkCmdBeginRenderPass(commandBuffers[i], &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(commandBuffers[i], VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

            VkViewport viewport{};
            viewport.width = static_cast<float>(swapchainExtent.width);
            viewport.height = static_cast<float>(swapchainExtent.height);
            viewport.maxDepth = 1.0f;
            VkRect2D scissor{};
            scissor.extent = swapchainExtent;
            vkCmdSetViewport(commandBuffers[i], 0, 1, &viewport);
            vkCmdSetScissor(commandBuffers[i], 0, 1, &scissor);

            VkDeviceSize offset = 0;
            vkCmdBindVertexBuffers(commandBuffers[i], 0, 1, &vertexBuffer, &offset);
            vkCmdBindDescriptorSets(commandBuffers[i], VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    pipelineLayout, 0, 1, &descriptorSet, 0, nullptr);
            vkCmdDraw(commandBuffers[i], 4, 1, 0, 0);
            vkCmdEndRenderPass(commandBuffers[i]);
            CheckResult(vkEndCommandBuffer(commandBuffers[i]), "vkEndCommandBuffer");
        }
    }

    bool CreateSyncObjects()
    {
        VkSemaphoreCreateInfo semaphoreInfo{};
        semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        if (!CheckResult(vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                                           &imageAvailableSemaphore),
                         "vkCreateSemaphore(imageAvailable)"))
        {
            return false;
        }
        if (!CheckResult(vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                                           &renderFinishedSemaphore),
                         "vkCreateSemaphore(renderFinished)"))
        {
            return false;
        }
        VkFenceCreateInfo fenceInfo{};
        fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        return CheckResult(vkCreateFence(device, &fenceInfo, nullptr, &inFlightFence),
                           "vkCreateFence");
    }

    bool CreateVulkan()
    {
        if (window == nullptr)
        {
            LOGCATE("VulkanRenderBackend: native window is required");
            return false;
        }
        if (!CreateInstance() || !CreateSurface() || !SelectPhysicalDevice() || !CreateDevice())
        {
            return false;
        }

        VkCommandPoolCreateInfo commandPoolInfo{};
        commandPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        commandPoolInfo.queueFamilyIndex = queueFamilyIndex;
        commandPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        if (!CheckResult(vkCreateCommandPool(device, &commandPoolInfo, nullptr, &commandPool),
                         "vkCreateCommandPool"))
        {
            return false;
        }

        if (!CreateSyncObjects() || !CreateDescriptorResources() || !CreateSwapchain() ||
            !CreateRenderPass() || !CreatePipeline() || !CreateVertexBuffer() ||
            !CreateSampler())
        {
            return false;
        }

        const uint8_t blackPixel[4] = {0, 0, 0, 255};
        if (!CreateTexture(1, 1, blackPixel) || !AllocateDescriptorSet())
        {
            return false;
        }
        UpdateDescriptorSet();
        if (!CreateFramebuffers() || !CreateCommandBuffers())
        {
            return false;
        }
        RecordCommandBuffers();
        vulkanReady = true;
        return true;
    }

    void DestroyVulkan()
    {
        vulkanReady = false;
        if (device == VK_NULL_HANDLE)
        {
            if (surface != VK_NULL_HANDLE && instance != VK_NULL_HANDLE)
            {
                vkDestroySurfaceKHR(instance, surface, nullptr);
                surface = VK_NULL_HANDLE;
            }
            if (instance != VK_NULL_HANDLE)
            {
                vkDestroyInstance(instance, nullptr);
                instance = VK_NULL_HANDLE;
            }
            return;
        }

        vkDeviceWaitIdle(device);
        if (imageAvailableSemaphore != VK_NULL_HANDLE)
        {
            vkDestroySemaphore(device, imageAvailableSemaphore, nullptr);
            imageAvailableSemaphore = VK_NULL_HANDLE;
        }
        if (renderFinishedSemaphore != VK_NULL_HANDLE)
        {
            vkDestroySemaphore(device, renderFinishedSemaphore, nullptr);
            renderFinishedSemaphore = VK_NULL_HANDLE;
        }
        if (inFlightFence != VK_NULL_HANDLE)
        {
            vkDestroyFence(device, inFlightFence, nullptr);
            inFlightFence = VK_NULL_HANDLE;
        }
        DestroySwapchain();
        DestroyPipeline();
        DestroyTexture();
        if (vertexBuffer != VK_NULL_HANDLE)
        {
            vkDestroyBuffer(device, vertexBuffer, nullptr);
            vertexBuffer = VK_NULL_HANDLE;
        }
        if (vertexBufferMemory != VK_NULL_HANDLE)
        {
            vkFreeMemory(device, vertexBufferMemory, nullptr);
            vertexBufferMemory = VK_NULL_HANDLE;
        }
        if (textureSampler != VK_NULL_HANDLE)
        {
            vkDestroySampler(device, textureSampler, nullptr);
            textureSampler = VK_NULL_HANDLE;
        }
        if (descriptorPool != VK_NULL_HANDLE)
        {
            vkDestroyDescriptorPool(device, descriptorPool, nullptr);
            descriptorPool = VK_NULL_HANDLE;
        }
        if (descriptorSetLayout != VK_NULL_HANDLE)
        {
            vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);
            descriptorSetLayout = VK_NULL_HANDLE;
        }
        if (commandPool != VK_NULL_HANDLE)
        {
            vkDestroyCommandPool(device, commandPool, nullptr);
            commandPool = VK_NULL_HANDLE;
        }
        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
        if (surface != VK_NULL_HANDLE)
        {
            vkDestroySurfaceKHR(instance, surface, nullptr);
            surface = VK_NULL_HANDLE;
        }
        if (instance != VK_NULL_HANDLE)
        {
            vkDestroyInstance(instance, nullptr);
            instance = VK_NULL_HANDLE;
        }
        physicalDevice = VK_NULL_HANDLE;
        graphicsQueue = VK_NULL_HANDLE;
        presentQueue = VK_NULL_HANDLE;
    }

    bool RecreateSwapchain()
    {
        if (device == VK_NULL_HANDLE) return false;
        vkDeviceWaitIdle(device);
        DestroySwapchain();
        DestroyPipeline();
        if (!CreateSwapchain() || !CreateRenderPass() || !CreatePipeline() ||
            !CreateFramebuffers() || !CreateCommandBuffers())
        {
            return false;
        }
        RecordCommandBuffers();
        swapchainDirty = false;
        return true;
    }

    bool Draw()
    {
        if (!vulkanReady || swapchain == VK_NULL_HANDLE) return false;
        if (vertexBufferDirty) UpdateVertexBuffer();

        CheckResult(vkWaitForFences(device, 1, &inFlightFence, VK_TRUE, UINT64_MAX),
                    "vkWaitForFences");
        CheckResult(vkResetFences(device, 1, &inFlightFence), "vkResetFences");

        uint32_t imageIndex = 0;
        VkResult acquireResult = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX,
                                                       imageAvailableSemaphore, VK_NULL_HANDLE,
                                                       &imageIndex);
        if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR || acquireResult == VK_SUBOPTIMAL_KHR)
        {
            if (!RecreateSwapchain()) return false;
            acquireResult = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX,
                                                  imageAvailableSemaphore, VK_NULL_HANDLE,
                                                  &imageIndex);
        }
        if (!CheckResult(acquireResult, "vkAcquireNextImageKHR")) return false;

        VkSemaphore waitSemaphores[] = {imageAvailableSemaphore};
        VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
        VkSemaphore signalSemaphores[] = {renderFinishedSemaphore};
        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = waitSemaphores;
        submitInfo.pWaitDstStageMask = waitStages;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffers[imageIndex];
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = signalSemaphores;
        if (!CheckResult(vkQueueSubmit(graphicsQueue, 1, &submitInfo, inFlightFence),
                         "vkQueueSubmit(render)"))
        {
            return false;
        }

        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = signalSemaphores;
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchain;
        presentInfo.pImageIndices = &imageIndex;
        VkResult presentResult = vkQueuePresentKHR(presentQueue, &presentInfo);
        if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR)
        {
            swapchainDirty = true;
        } else
        {
            CheckResult(presentResult, "vkQueuePresentKHR");
        }
        return true;
    }
#endif
};

VulkanRenderBackend::VulkanRenderBackend() : m_pImpl(new Impl())
{
}

VulkanRenderBackend::~VulkanRenderBackend()
{
    UnInit();
}

int VulkanRenderBackend::Init(int initType)
{
    (void) initType;
    LOGCATE("VulkanRenderBackend::Init");
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    return RENDER_OK;
#else
    LOGCATE("VulkanRenderBackend: compiled without OPENGLCAMERA2_ENABLE_VULKAN");
    return RENDER_ERROR;
#endif
}

int VulkanRenderBackend::UnInit()
{
    LOGCATE("VulkanRenderBackend::UnInit");
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    m_pImpl->DestroyVulkan();
    if (m_pImpl->window != nullptr)
    {
        ANativeWindow_release(m_pImpl->window);
        m_pImpl->window = nullptr;
    }
    NativeImageUtil::FreeNativeImage(&m_pImpl->algorithmImage);
#endif
    return RENDER_OK;
}

void VulkanRenderBackend::SetNativeWindow(void *pWindow)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    ANativeWindow *newWindow = static_cast<ANativeWindow *>(pWindow);
    if (newWindow == m_pImpl->window) return;
    m_pImpl->DestroyVulkan();
    if (m_pImpl->window != nullptr)
    {
        ANativeWindow_release(m_pImpl->window);
        m_pImpl->window = nullptr;
    }
    m_pImpl->window = newWindow;
    if (newWindow != nullptr) ANativeWindow_acquire(newWindow);
#else
    (void) pWindow;
#endif
}

void VulkanRenderBackend::OnSurfaceDestroyed()
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    m_pImpl->DestroyVulkan();
    if (m_pImpl->window != nullptr)
    {
        ANativeWindow_release(m_pImpl->window);
        m_pImpl->window = nullptr;
    }
#endif
}

void VulkanRenderBackend::UpdateFrame(NativeImage *pImage)
{
    (void) pImage;
    // Vulkan 后端首版只呈现算法 RGBA；滤镜链的 YUV 上传仍由 GLES 后端负责。
}

void VulkanRenderBackend::LoadLut(int index, NativeImage *pImage)
{
    (void) index;
    (void) pImage;
}

void VulkanRenderBackend::SetAlgorithmMode(bool enabled)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    LOGCATE("VulkanRenderBackend::SetAlgorithmMode enabled=%d", enabled);
    m_pImpl->algorithmMode = enabled;
#else
    (void) enabled;
#endif
}

void VulkanRenderBackend::UpdateAlgorithmImage(NativeImage *pImage)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    if (pImage == nullptr || pImage->ppPlane[0] == nullptr) return;
    std::lock_guard<std::mutex> lock(m_pImpl->algorithmMutex);
    NativeImage &target = m_pImpl->algorithmImage;
    if (target.width != pImage->width || target.height != pImage->height ||
        target.format != pImage->format)
    {
        NativeImageUtil::FreeNativeImage(&target);
        target.width = pImage->width;
        target.height = pImage->height;
        target.format = pImage->format;
    }
    NativeImageUtil::CopyNativeImage(pImage, &target);
    m_pImpl->algorithmDirty = true;
#else
    (void) pImage;
#endif
}

void VulkanRenderBackend::LoadShader(int shaderIndex, char *pShaderStr, int strLen)
{
    (void) shaderIndex;
    (void) pShaderStr;
    (void) strLen;
    // Vulkan 首版使用内嵌 SPIR-V 直通着色器，后续可扩展为 pipeline 变体。
}

void VulkanRenderBackend::SetTransform(float translateX, float translateY, float scaleX,
                                       float scaleY, int degree, int mirror)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    LOGCATE("VulkanRenderBackend::SetTransform degree=%d, mirror=%d", degree, mirror);
    m_transform.translateX = m_pImpl->transform.translateX = translateX;
    m_transform.translateY = m_pImpl->transform.translateY = translateY;
    m_transform.scaleX = m_pImpl->transform.scaleX = scaleX;
    m_transform.scaleY = m_pImpl->transform.scaleY = scaleY;
    m_transform.degree = m_pImpl->transform.degree = degree;
    m_transform.mirror = m_pImpl->transform.mirror = mirror;
    m_pImpl->vertexBufferDirty = true;
#else
    (void) translateX;
    (void) translateY;
    (void) scaleX;
    (void) scaleY;
    (void) degree;
    (void) mirror;
#endif
}

void VulkanRenderBackend::SetShaderIndex(int shaderIndex)
{
    (void) shaderIndex;
}

int VulkanRenderBackend::GetShaderIndex()
{
    return 0;
}

void VulkanRenderBackend::OnSurfaceCreated()
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    if (!m_pImpl->vulkanReady && !m_pImpl->CreateVulkan())
    {
        LOGCATE("VulkanRenderBackend::OnSurfaceCreated create Vulkan failed");
        m_pImpl->DestroyVulkan();
    }
#endif
}

void VulkanRenderBackend::OnSurfaceChanged(int width, int height)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    LOGCATE("VulkanRenderBackend::OnSurfaceChanged [%d, %d]", width, height);
    m_viewportWidth = m_pImpl->viewportWidth = static_cast<size_t>(width);
    m_viewportHeight = m_pImpl->viewportHeight = static_cast<size_t>(height);
    if (m_pImpl->vulkanReady) m_pImpl->swapchainDirty = true;
#else
    (void) width;
    (void) height;
#endif
}

void VulkanRenderBackend::OnDrawFrame()
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    if (!m_pImpl->vulkanReady) return;
    if (m_pImpl->swapchainDirty)
    {
        if (!m_pImpl->RecreateSwapchain()) return;
    }

    if (m_pImpl->algorithmMode && m_pImpl->EnsureAlgorithmTexture())
    {
        if (!m_pImpl->Draw())
        {
            LOGCATE("VulkanRenderBackend::OnDrawFrame draw failed");
        }
    }
#endif
}
