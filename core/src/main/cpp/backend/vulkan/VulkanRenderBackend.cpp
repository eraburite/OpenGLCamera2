/** VulkanRenderBackend.cpp —— YUV/LUT 滤镜与算法 RGBA 直绘的 Vulkan 后端实现。 */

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
constexpr int kMaxFrameNum = 30;
constexpr int kSkipFrameNum = 5;
constexpr int kColorShiftShaderIndex = 14;
constexpr int kAntiWhiteShaderIndex = 15;
constexpr int kScaleCircleShaderIndex = 16;
constexpr int kRotateCircleShaderIndex = 17;
constexpr int kDynamicGlitchShaderIndex = 18;
constexpr int kLutAShaderIndex = 19;
constexpr int kLutDShaderIndex = 22;
constexpr int kDouyinShaderIndex = 23;
constexpr int kGhostShaderIndex = 26;
constexpr int kAsciiShaderIndex = 29;
constexpr int kMatteBlurShaderIndex = 30;
constexpr int kPolarMosaicShaderIndex = 31;
constexpr int kFireworksShaderIndex = 32;
constexpr int kShakeShaderIndex = 33;
constexpr int kDefaultShaderIndex = 0;

const float kDriftSeq[9] = {0.0f, 0.03f, 0.032f, 0.035f, 0.03f, 0.032f, 0.031f, 0.029f, 0.025f};
const float kJitterSeq[9] = {0.0f, 0.03f, 0.01f, 0.02f, 0.05f, 0.055f, 0.03f, 0.02f, 0.025f};
const float kThresholdSeq[9] = {1.0f, 0.965f, 0.9f, 0.9f, 0.9f, 0.6f, 0.8f, 0.5f, 0.5f};

struct Vertex {
    float position[2];
    float texCoord[2];
};

#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
struct FragmentUniformData {
    float texSize[2];
    float u_offset;
    float u_time;
    float u_ScanLineJitter[2];
    float u_ColorDrift;
    float pad0;
    float asciiTexSize[2];
    float blurSamplerScale;
    float factor;
    float center[2];
    float pixelSize[2];
    int samplerRadius;
    int front;
    float pad1[2];
};
static_assert(sizeof(FragmentUniformData) == 80, "FragmentUniformData must match the std140 layout");

struct VulkanTexture {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    uint32_t width = 0;
    uint32_t height = 0;
};

int NormalizeShaderIndex(int shaderIndex)
{
    if (shaderIndex >= kLutAShaderIndex && shaderIndex <= kLutDShaderIndex)
    {
        return kLutAShaderIndex; // A/B/C/D 共用同一 LUT 滤镜，纹理在 LoadLut 时替换。
    }
    for (size_t i = 0; i < kVulkanFilterShaderCount; ++i)
    {
        if (kVulkanFilterShaders[i].shaderIndex == shaderIndex)
        {
            return shaderIndex;
        }
    }
    return kDefaultShaderIndex;
}

const VulkanShaderSpv *FindFilterShader(int shaderIndex)
{
    int normalized = NormalizeShaderIndex(shaderIndex);
    for (size_t i = 0; i < kVulkanFilterShaderCount; ++i)
    {
        if (kVulkanFilterShaders[i].shaderIndex == normalized)
        {
            return &kVulkanFilterShaders[i];
        }
    }
    return &kVulkanFilterShaders[0];
}
#endif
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
    VkBuffer uniformBuffer = VK_NULL_HANDLE;
    VkDeviceMemory uniformBufferMemory = VK_NULL_HANDLE;
    FragmentUniformData uniformData{};

    VkSampler textureSampler = VK_NULL_HANDLE;
    VulkanTexture yTexture;
    VulkanTexture uTexture;
    VulkanTexture vTexture;
    VulkanTexture lutTexture;
    VulkanTexture algorithmTexture;
    VulkanTexture dummyTexture;

    VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
    VkSemaphore renderFinishedSemaphore = VK_NULL_HANDLE;
    VkFence inFlightFence = VK_NULL_HANDLE;

    TransformMatrix transform;
    size_t viewportWidth = 0;
    size_t viewportHeight = 0;

    NativeImage frameImage;
    NativeImage lutImage;
    NativeImage algorithmImage;
    std::mutex frameMutex;
    std::mutex lutMutex;
    std::mutex algorithmMutex;

    bool frameDirty = false;
    bool lutDirty = false;
    bool algorithmDirty = false;
    bool swapchainDirty = false;
    bool pipelineDirty = true;
    bool algorithmMode = false;
    bool vulkanReady = false;

    int shaderIndex = kDefaultShaderIndex;
    int frameIndex = 0;
    int periodicFrameIndex = 0;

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

    bool CreateImageView(VkImage image, VkFormat format, VkImageView &view)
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
        return CheckResult(vkCreateImageView(device, &viewInfo, nullptr, &view),
                           "vkCreateImageView");
    }

    static size_t BytesPerPixel(VkFormat format)
    {
        return format == VK_FORMAT_R8_UNORM ? 1 : 4;
    }

    void TransitionLayout(VulkanTexture &texture, VkImageLayout oldLayout, VkImageLayout newLayout)
    {
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout = oldLayout;
        barrier.newLayout = newLayout;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.image = texture.image;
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
        texture.layout = newLayout;
    }

    void CopyStagingToImage(VulkanTexture &texture, uint32_t width, uint32_t height)
    {
        VkCommandBufferAllocateInfo allocateInfo{};
        allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocateInfo.commandPool = commandPool;
        allocateInfo.commandBufferCount = 1;
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        if (!CheckResult(vkAllocateCommandBuffers(device, &allocateInfo, &commandBuffer),
                         "vkAllocateCommandBuffers(copy)"))
        {
            return;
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
        vkCmdCopyBufferToImage(commandBuffer, texture.stagingBuffer, texture.image,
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
            return;
        }
        vkQueueWaitIdle(graphicsQueue);
        vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
    }

    void DestroyTexture(VulkanTexture &texture)
    {
        if (texture.view != VK_NULL_HANDLE)
        {
            vkDestroyImageView(device, texture.view, nullptr);
            texture.view = VK_NULL_HANDLE;
        }
        if (texture.image != VK_NULL_HANDLE)
        {
            vkDestroyImage(device, texture.image, nullptr);
            texture.image = VK_NULL_HANDLE;
        }
        if (texture.memory != VK_NULL_HANDLE)
        {
            vkFreeMemory(device, texture.memory, nullptr);
            texture.memory = VK_NULL_HANDLE;
        }
        if (texture.stagingBuffer != VK_NULL_HANDLE)
        {
            vkDestroyBuffer(device, texture.stagingBuffer, nullptr);
            texture.stagingBuffer = VK_NULL_HANDLE;
        }
        if (texture.stagingMemory != VK_NULL_HANDLE)
        {
            vkFreeMemory(device, texture.stagingMemory, nullptr);
            texture.stagingMemory = VK_NULL_HANDLE;
        }
        texture.format = VK_FORMAT_UNDEFINED;
        texture.layout = VK_IMAGE_LAYOUT_UNDEFINED;
        texture.width = 0;
        texture.height = 0;
    }

    bool CreateTexture(VulkanTexture &texture, uint32_t width, uint32_t height,
                       VkFormat format, const uint8_t *pixels)
    {
        if (width == 0 || height == 0 || pixels == nullptr) return false;
        DestroyTexture(texture);

        VkDeviceSize imageSize = static_cast<VkDeviceSize>(width) * height * BytesPerPixel(format);
        if (!CreateBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          texture.stagingBuffer, texture.stagingMemory))
        {
            DestroyTexture(texture);
            return false;
        }
        if (!CreateImage(width, height, format,
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                         texture.image, texture.memory))
        {
            DestroyTexture(texture);
            return false;
        }

        void *mapped = nullptr;
        if (!CheckResult(vkMapMemory(device, texture.stagingMemory, 0, imageSize, 0, &mapped),
                         "vkMapMemory(texture)"))
        {
            DestroyTexture(texture);
            return false;
        }
        memcpy(mapped, pixels, static_cast<size_t>(imageSize));
        vkUnmapMemory(device, texture.stagingMemory);

        TransitionLayout(texture, VK_IMAGE_LAYOUT_UNDEFINED,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        CopyStagingToImage(texture, width, height);
        TransitionLayout(texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                         VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (!CreateImageView(texture.image, format, texture.view))
        {
            DestroyTexture(texture);
            return false;
        }
        texture.format = format;
        texture.width = width;
        texture.height = height;
        return true;
    }

    bool UpdateTexture(VulkanTexture &texture, uint32_t width, uint32_t height,
                       VkFormat format, const uint8_t *pixels)
    {
        if (width == 0 || height == 0 || pixels == nullptr) return false;
        if (texture.image == VK_NULL_HANDLE || texture.width != width ||
            texture.height != height || texture.format != format)
        {
            if (!CreateTexture(texture, width, height, format, pixels)) return false;
            UpdateDescriptorSet();
            return true;
        }

        VkDeviceSize imageSize = static_cast<VkDeviceSize>(width) * height * BytesPerPixel(format);
        void *mapped = nullptr;
        if (!CheckResult(vkMapMemory(device, texture.stagingMemory, 0, imageSize, 0, &mapped),
                         "vkMapMemory(texture update)"))
        {
            return false;
        }
        memcpy(mapped, pixels, static_cast<size_t>(imageSize));
        vkUnmapMemory(device, texture.stagingMemory);

        TransitionLayout(texture, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        CopyStagingToImage(texture, width, height);
        TransitionLayout(texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                         VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        return true;
    }

    bool EnsureFrameTextures()
    {
        std::lock_guard<std::mutex> lock(frameMutex);
        if (!frameDirty || frameImage.ppPlane[0] == nullptr) return false;
        if (frameImage.format != IMAGE_FORMAT_I420) return false;

        uint32_t width = static_cast<uint32_t>(frameImage.width);
        uint32_t height = static_cast<uint32_t>(frameImage.height);
        uint32_t chromaWidth = width / 2;
        uint32_t chromaHeight = height / 2;
        if (!UpdateTexture(yTexture, width, height, VK_FORMAT_R8_UNORM, frameImage.ppPlane[0]))
        {
            return false;
        }
        if (!UpdateTexture(uTexture, chromaWidth, chromaHeight, VK_FORMAT_R8_UNORM,
                           frameImage.ppPlane[1]))
        {
            return false;
        }
        if (!UpdateTexture(vTexture, chromaWidth, chromaHeight, VK_FORMAT_R8_UNORM,
                           frameImage.ppPlane[2]))
        {
            return false;
        }
        frameDirty = false;
        return true;
    }

    bool EnsureLutTexture()
    {
        std::lock_guard<std::mutex> lock(lutMutex);
        if (!lutDirty || lutImage.ppPlane[0] == nullptr) return false;
        bool ok = UpdateTexture(lutTexture, static_cast<uint32_t>(lutImage.width),
                                static_cast<uint32_t>(lutImage.height),
                                VK_FORMAT_R8G8B8A8_UNORM, lutImage.ppPlane[0]);
        lutDirty = !ok;
        return ok;
    }

    bool EnsureAlgorithmTexture()
    {
        std::lock_guard<std::mutex> lock(algorithmMutex);
        if (!algorithmDirty || algorithmImage.ppPlane[0] == nullptr) return false;
        bool ok = UpdateTexture(algorithmTexture, static_cast<uint32_t>(algorithmImage.width),
                                static_cast<uint32_t>(algorithmImage.height),
                                VK_FORMAT_R8G8B8A8_UNORM, algorithmImage.ppPlane[0]);
        algorithmDirty = !ok;
        return ok;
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
        for (VkImageView view : swapchainImageViews)
        {
            vkDestroyImageView(device, view, nullptr);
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
        VkDescriptorSetLayoutBinding bindings[6]{};
        for (uint32_t i = 0; i < 5; ++i)
        {
            bindings[i].binding = i;
            bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[i].descriptorCount = 1;
            bindings[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        }
        bindings[5].binding = 5;
        bindings[5].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        bindings[5].descriptorCount = 1;
        bindings[5].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

        VkDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = 6;
        layoutInfo.pBindings = bindings;
        if (!CheckResult(vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr,
                                                     &descriptorSetLayout),
                         "vkCreateDescriptorSetLayout"))
        {
            return false;
        }

        VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
        pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.setLayoutCount = 1;
        pipelineLayoutInfo.pSetLayouts = &descriptorSetLayout;
        if (!CheckResult(vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr,
                                                &pipelineLayout),
                         "vkCreatePipelineLayout"))
        {
            return false;
        }

        VkDescriptorPoolSize poolSizes[2]{};
        poolSizes[0].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        poolSizes[0].descriptorCount = 5;
        poolSizes[1].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        poolSizes[1].descriptorCount = 1;
        VkDescriptorPoolCreateInfo poolInfo{};
        poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        poolInfo.maxSets = 1;
        poolInfo.poolSizeCount = 2;
        poolInfo.pPoolSizes = poolSizes;
        return CheckResult(vkCreateDescriptorPool(device, &poolInfo, nullptr, &descriptorPool),
                           "vkCreateDescriptorPool");
    }

    void DestroyDescriptorResources()
    {
        if (pipelineLayout != VK_NULL_HANDLE)
        {
            vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
            pipelineLayout = VK_NULL_HANDLE;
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
        descriptorSet = VK_NULL_HANDLE;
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
        if (descriptorSet == VK_NULL_HANDLE || dummyTexture.view == VK_NULL_HANDLE) return;

        VkDescriptorImageInfo imageInfos[5]{};
        VulkanTexture *textures[5] = {&yTexture, &uTexture, &vTexture, &lutTexture,
                                      &algorithmTexture};
        for (uint32_t i = 0; i < 5; ++i)
        {
            imageInfos[i].sampler = textureSampler;
            imageInfos[i].imageView = textures[i]->view != VK_NULL_HANDLE
                                              ? textures[i]->view
                                              : dummyTexture.view;
            imageInfos[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }

        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffer;
        bufferInfo.offset = 0;
        bufferInfo.range = sizeof(FragmentUniformData);

        VkWriteDescriptorSet writes[6]{};
        for (uint32_t i = 0; i < 5; ++i)
        {
            writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet = descriptorSet;
            writes[i].dstBinding = i;
            writes[i].dstArrayElement = 0;
            writes[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[i].descriptorCount = 1;
            writes[i].pImageInfo = &imageInfos[i];
        }
        writes[5].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[5].dstSet = descriptorSet;
        writes[5].dstBinding = 5;
        writes[5].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[5].descriptorCount = 1;
        writes[5].pBufferInfo = &bufferInfo;
        vkUpdateDescriptorSets(device, 6, writes, 0, nullptr);
    }

    bool CreateUniformBuffer()
    {
        if (!CreateBuffer(sizeof(FragmentUniformData), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          uniformBuffer, uniformBufferMemory))
        {
            return false;
        }
        memset(&uniformData, 0, sizeof(uniformData));
        return true;
    }

    bool CreatePipeline()
    {
        const VulkanShaderSpv *fragmentShader = algorithmMode
                                                        ? nullptr
                                                        : FindFilterShader(shaderIndex);
        const uint32_t *fragmentCode = algorithmMode ? kVulkanAlgorithmFragmentSpv
                                                     : fragmentShader->code;
        size_t fragmentWords = algorithmMode ? kVulkanAlgorithmFragmentSpvCount
                                             : fragmentShader->wordCount;

        VkShaderModule vertexModule = VK_NULL_HANDLE;
        VkShaderModule fragmentModule = VK_NULL_HANDLE;
        VkShaderModuleCreateInfo moduleInfo{};
        moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        moduleInfo.codeSize = kVulkanVertexSpvCount * sizeof(uint32_t);
        moduleInfo.pCode = kVulkanVertexSpv;
        if (!CheckResult(vkCreateShaderModule(device, &moduleInfo, nullptr, &vertexModule),
                         "vkCreateShaderModule(vertex)"))
        {
            return false;
        }
        moduleInfo.codeSize = fragmentWords * sizeof(uint32_t);
        moduleInfo.pCode = fragmentCode;
        if (!CheckResult(vkCreateShaderModule(device, &moduleInfo, nullptr, &fragmentModule),
                         "vkCreateShaderModule(fragment)"))
        {
            vkDestroyShaderModule(device, vertexModule, nullptr);
            return false;
        }

        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = vertexModule;
        stages[0].pName = "main";
        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fragmentModule;
        stages[1].pName = "main";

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

        VkPipeline newPipeline = VK_NULL_HANDLE;
        VkResult result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo,
                                                    nullptr, &newPipeline);
        vkDestroyShaderModule(device, vertexModule, nullptr);
        vkDestroyShaderModule(device, fragmentModule, nullptr);
        if (!CheckResult(result, "vkCreateGraphicsPipelines")) return false;
        if (pipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, pipeline, nullptr);
        pipeline = newPipeline;
        pipelineDirty = false;
        return true;
    }

    void DestroyPipeline()
    {
        if (pipeline != VK_NULL_HANDLE)
        {
            vkDestroyPipeline(device, pipeline, nullptr);
            pipeline = VK_NULL_HANDLE;
        }
        if (renderPass != VK_NULL_HANDLE)
        {
            vkDestroyRenderPass(device, renderPass, nullptr);
            renderPass = VK_NULL_HANDLE;
        }
    }

    void UpdateVertexBuffer(const TransformMatrix &matrix)
    {
        if (vertexBuffer == VK_NULL_HANDLE) return;

        float radians = kPi * matrix.degree / 180.0f;
        if (matrix.mirror == 0)
        {
            if (matrix.degree == 270) radians = kPi * 0.5f;
            else if (matrix.degree == 180) radians = kPi;
            else if (matrix.degree == 90) radians = kPi * 1.5f;
        } else if (matrix.mirror == 1)
        {
            if (matrix.degree == 90) radians = kPi * 0.5f;
            else if (matrix.degree == 180) radians = kPi;
            else if (matrix.degree == 270) radians = kPi * 1.5f;
        }

        float factorX = (matrix.mirror == 1 ? -1.0f : 1.0f) * matrix.scaleX;
        float factorY = (matrix.mirror == 2 ? -1.0f : 1.0f) * matrix.scaleY;
        float cosine = cosf(radians);
        float sine = sinf(radians);

        const float positions[4][2] = {{-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
        const float uvs[4][2] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
        Vertex vertices[4]{};
        for (int i = 0; i < 4; ++i)
        {
            float x = positions[i][0] * factorX;
            float y = positions[i][1] * factorY;
            vertices[i].position[0] = x * cosine - y * sine + matrix.translateX;
            vertices[i].position[1] = x * sine + y * cosine + matrix.translateY;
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
        UpdateVertexBuffer(transform);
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
        if (pipeline == VK_NULL_HANDLE) return;
        for (size_t i = 0; i < commandBuffers.size(); ++i)
        {
            CheckResult(vkResetCommandBuffer(commandBuffers[i], 0), "vkResetCommandBuffer");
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

        if (!CreateSyncObjects() || !CreateDescriptorResources() || !CreateUniformBuffer() ||
            !CreateSwapchain() || !CreateRenderPass() || !CreateSampler() || !CreateVertexBuffer())
        {
            return false;
        }

        const uint8_t blackPixel[4] = {0, 0, 0, 255};
        if (!CreateTexture(dummyTexture, 1, 1, VK_FORMAT_R8G8B8A8_UNORM, blackPixel) ||
            !AllocateDescriptorSet())
        {
            return false;
        }
        UpdateDescriptorSet();

        if (!CreatePipeline() || !CreateFramebuffers() || !CreateCommandBuffers())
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
        DestroyTexture(yTexture);
        DestroyTexture(uTexture);
        DestroyTexture(vTexture);
        DestroyTexture(lutTexture);
        DestroyTexture(algorithmTexture);
        DestroyTexture(dummyTexture);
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
        if (uniformBuffer != VK_NULL_HANDLE)
        {
            vkDestroyBuffer(device, uniformBuffer, nullptr);
            uniformBuffer = VK_NULL_HANDLE;
        }
        if (uniformBufferMemory != VK_NULL_HANDLE)
        {
            vkFreeMemory(device, uniformBufferMemory, nullptr);
            uniformBufferMemory = VK_NULL_HANDLE;
        }
        if (textureSampler != VK_NULL_HANDLE)
        {
            vkDestroySampler(device, textureSampler, nullptr);
            textureSampler = VK_NULL_HANDLE;
        }
        DestroyDescriptorResources();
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
        pipelineDirty = false;
        return true;
    }

    bool RecreatePipelineIfNeeded()
    {
        if (!pipelineDirty || pipeline == VK_NULL_HANDLE) return true;
        vkDeviceWaitIdle(device);
        if (!CreatePipeline()) return false;
        RecordCommandBuffers();
        return true;
    }

    void UpdateUniformValues(TransformMatrix &renderTransform)
    {
        memset(&uniformData, 0, sizeof(uniformData));
        renderTransform = transform;

        int sourceWidth = 0;
        int sourceHeight = 0;
        if (algorithmMode)
        {
            std::lock_guard<std::mutex> lock(algorithmMutex);
            sourceWidth = algorithmImage.width;
            sourceHeight = algorithmImage.height;
        } else
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            sourceWidth = frameImage.width;
            sourceHeight = frameImage.height;
        }
        uniformData.texSize[0] = static_cast<float>(sourceWidth > 0 ? sourceWidth : viewportWidth);
        uniformData.texSize[1] = static_cast<float>(sourceHeight > 0 ? sourceHeight : viewportHeight);
        uniformData.u_time = frameIndex / 10.0f;

        if (!algorithmMode)
        {
            int index = NormalizeShaderIndex(shaderIndex);
            periodicFrameIndex++;
            if (periodicFrameIndex > kMaxFrameNum + kSkipFrameNum) periodicFrameIndex = 0;
            float progress = std::min(1.0f, periodicFrameIndex * 1.0f / kMaxFrameNum);

            switch (index)
            {
                case kColorShiftShaderIndex:
                    uniformData.u_offset = 0.01f * progress;
                    renderTransform.scaleX = renderTransform.scaleY = 1.0f + 0.2f * progress;
                    break;
                case kAntiWhiteShaderIndex:
                case kScaleCircleShaderIndex:
                    uniformData.u_offset = progress < 0.5f ? progress : (1.0f - progress);
                    break;
                case kGhostShaderIndex:
                    uniformData.u_offset = progress;
                    break;
                case kRotateCircleShaderIndex:
                    uniformData.u_offset = progress * 2.0f * kPi;
                    break;
                case kDynamicGlitchShaderIndex:
                {
                    int sequenceIndex = periodicFrameIndex % 9;
                    uniformData.u_ScanLineJitter[0] = kJitterSeq[sequenceIndex];
                    uniformData.u_ScanLineJitter[1] = kThresholdSeq[sequenceIndex];
                    uniformData.u_ColorDrift = kDriftSeq[sequenceIndex];
                    break;
                }
                case kDouyinShaderIndex:
                    uniformData.u_offset = (sinf(frameIndex * kPi / 40.0f) + 1.0f) / 2.0f;
                    break;
                case kAsciiShaderIndex:
                    uniformData.u_offset = (sinf(frameIndex * kPi / 80.0f) + 1.0f) / 2.0f;
                    {
                        std::lock_guard<std::mutex> lock(lutMutex);
                        uniformData.asciiTexSize[0] = static_cast<float>(lutImage.width);
                        uniformData.asciiTexSize[1] = static_cast<float>(lutImage.height);
                    }
                    break;
                case kMatteBlurShaderIndex:
                    uniformData.blurSamplerScale = 4.0f;
                    uniformData.factor = 0.1f;
                    uniformData.samplerRadius = 2;
                    break;
                case kPolarMosaicShaderIndex:
                    uniformData.center[0] = uniformData.center[1] = 0.5f;
                    uniformData.pixelSize[0] = uniformData.pixelSize[1] = 0.05f;
                    break;
                case kFireworksShaderIndex:
                    uniformData.u_offset = static_cast<float>(frameIndex);
                    uniformData.front = renderTransform.mirror;
                    break;
                case kShakeShaderIndex:
                    uniformData.u_offset = static_cast<float>(frameIndex);
                    break;
                default:
                    break;
            }
        }
        frameIndex++;

        void *mapped = nullptr;
        if (CheckResult(vkMapMemory(device, uniformBufferMemory, 0, sizeof(uniformData), 0,
                                    &mapped),
                        "vkMapMemory(uniform)"))
        {
            memcpy(mapped, &uniformData, sizeof(uniformData));
            vkUnmapMemory(device, uniformBufferMemory);
        }
    }

    bool Draw()
    {
        if (!vulkanReady || swapchain == VK_NULL_HANDLE || pipeline == VK_NULL_HANDLE) return false;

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
        if (imageIndex >= commandBuffers.size()) return false;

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

    void FreeImages()
    {
        NativeImageUtil::FreeNativeImage(&frameImage);
        NativeImageUtil::FreeNativeImage(&lutImage);
        NativeImageUtil::FreeNativeImage(&algorithmImage);
        frameDirty = false;
        lutDirty = false;
        algorithmDirty = false;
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
    m_pImpl->FreeImages();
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
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    if (pImage == nullptr || pImage->ppPlane[0] == nullptr) return;
    int width = pImage->width;
    int height = pImage->height;
    if (width <= 0 || height <= 0) return;

    std::lock_guard<std::mutex> lock(m_pImpl->frameMutex);
    NativeImage &target = m_pImpl->frameImage;
    if (target.width != width || target.height != height || target.format != IMAGE_FORMAT_I420)
    {
        NativeImageUtil::FreeNativeImage(&target);
        target.width = width;
        target.height = height;
        target.format = IMAGE_FORMAT_I420;
        NativeImageUtil::AllocNativeImage(&target);
    }
    if (target.ppPlane[0] == nullptr) return;

    if (pImage->format == IMAGE_FORMAT_I420)
    {
        NativeImageUtil::CopyNativeImage(pImage, &target);
    } else if (pImage->format == IMAGE_FORMAT_NV12 || pImage->format == IMAGE_FORMAT_NV21)
    {
        if (pImage->ppPlane[1] == nullptr) return;
        int chromaWidth = width / 2;
        int chromaHeight = height / 2;
        const uint8_t *interleaved = pImage->ppPlane[1];
        bool nv21 = pImage->format == IMAGE_FORMAT_NV21;
        for (int y = 0; y < chromaHeight; ++y)
        {
            for (int x = 0; x < chromaWidth; ++x)
            {
                size_t sourceIndex = static_cast<size_t>(y * chromaWidth + x) * 2;
                size_t targetIndex = static_cast<size_t>(y * chromaWidth + x);
                target.ppPlane[1][targetIndex] = interleaved[sourceIndex + (nv21 ? 1 : 0)];
                target.ppPlane[2][targetIndex] = interleaved[sourceIndex + (nv21 ? 0 : 1)];
            }
        }
        memcpy(target.ppPlane[0], pImage->ppPlane[0], static_cast<size_t>(width * height));
    } else
    {
        LOGCATE("VulkanRenderBackend: unsupported camera frame format %d", pImage->format);
        return;
    }
    m_pImpl->frameDirty = true;
#else
    (void) pImage;
#endif
}

void VulkanRenderBackend::LoadLut(int index, NativeImage *pImage)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    (void) index;
    if (pImage == nullptr || pImage->ppPlane[0] == nullptr) return;
    if (pImage->format != IMAGE_FORMAT_RGBA)
    {
        LOGCATE("VulkanRenderBackend: LUT/mapping texture must be RGBA, got %d", pImage->format);
        return;
    }

    std::lock_guard<std::mutex> lock(m_pImpl->lutMutex);
    NativeImage &target = m_pImpl->lutImage;
    if (target.width != pImage->width || target.height != pImage->height ||
        target.format != IMAGE_FORMAT_RGBA)
    {
        NativeImageUtil::FreeNativeImage(&target);
        target.width = pImage->width;
        target.height = pImage->height;
        target.format = IMAGE_FORMAT_RGBA;
        NativeImageUtil::AllocNativeImage(&target);
    }
    NativeImageUtil::CopyNativeImage(pImage, &target);
    m_pImpl->lutDirty = true;
#else
    (void) index;
    (void) pImage;
#endif
}

void VulkanRenderBackend::SetAlgorithmMode(bool enabled)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    LOGCATE("VulkanRenderBackend::SetAlgorithmMode enabled=%d", enabled);
    if (m_pImpl->algorithmMode == enabled) return;
    m_pImpl->algorithmMode = enabled;
    m_pImpl->pipelineDirty = true;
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
        NativeImageUtil::AllocNativeImage(&target);
    }
    NativeImageUtil::CopyNativeImage(pImage, &target);
    m_pImpl->algorithmDirty = true;
#else
    (void) pImage;
#endif
}

void VulkanRenderBackend::LoadShader(int shaderIndex, char *pShaderStr, int strLen)
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    (void) pShaderStr;
    (void) strLen;
    // GLSL ES 源码由 assets 提供；Vulkan 使用 tools/generate_vulkan_shaders.py
    // 预生成的 SPIR-V 变体，索引与 assets/shaders/fshader_<index>.glsl 一一对应。
    int normalized = NormalizeShaderIndex(shaderIndex);
    if (m_pImpl->shaderIndex != normalized)
    {
        m_pImpl->shaderIndex = normalized;
        m_pImpl->pipelineDirty = true;
    }
#else
    (void) shaderIndex;
    (void) pShaderStr;
    (void) strLen;
#endif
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
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    int normalized = NormalizeShaderIndex(shaderIndex);
    if (m_pImpl->shaderIndex != normalized)
    {
        m_pImpl->shaderIndex = normalized;
        m_pImpl->pipelineDirty = true;
    }
#else
    (void) shaderIndex;
#endif
}

int VulkanRenderBackend::GetShaderIndex()
{
#if defined(OPENGLCAMERA2_ENABLE_VULKAN)
    return m_pImpl->shaderIndex;
#else
    return kDefaultShaderIndex;
#endif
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
    if (m_pImpl->swapchainDirty && !m_pImpl->RecreateSwapchain()) return;
    if (!m_pImpl->RecreatePipelineIfNeeded()) return;

    if (m_pImpl->algorithmMode)
    {
        m_pImpl->EnsureAlgorithmTexture();
    } else
    {
        m_pImpl->EnsureFrameTextures();
        m_pImpl->EnsureLutTexture();
    }

    TransformMatrix renderTransform;
    m_pImpl->UpdateUniformValues(renderTransform);
    m_pImpl->UpdateVertexBuffer(renderTransform);
    if (!m_pImpl->Draw())
    {
        LOGCATE("VulkanRenderBackend::OnDrawFrame draw failed");
    }
#endif
}
