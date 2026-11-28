/** RenderBackendFactory.cpp —— 按类型创建具体渲染后端（工厂模式）。 */

#include "RenderBackend.h"
#include "GlesCameraRenderer.h"
#include "VulkanRenderBackend.h"

std::unique_ptr<IRenderBackend> RenderBackendFactory::Create(int renderType)
{
    return Create(static_cast<RenderBackendType>(renderType));
}

std::unique_ptr<IRenderBackend> RenderBackendFactory::Create(RenderBackendType type)
{
    switch (type)
    {
        case RenderBackendType::Vulkan:
            return std::unique_ptr<IRenderBackend>(new VulkanRenderBackend());
        case RenderBackendType::Gles:
        default:
            return std::unique_ptr<IRenderBackend>(new GlesCameraRenderer());
    }
}
