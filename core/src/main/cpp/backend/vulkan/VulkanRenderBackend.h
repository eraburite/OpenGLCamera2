/**
 * VulkanRenderBackend.h —— Vulkan 后端预留实现
 *
 * 当前仅提供与 IRenderBackend 对齐的空实现，保证工厂可创建且不会因
 * Vulkan SDK 缺失影响默认构建。后续只需要在此文件所在目录填充真正的
 * Instance/Device/Pipeline/Swapchain 逻辑。
 */
#ifndef OPENGLCAMERA2_CORE_VULKAN_RENDER_BACKEND_H
#define OPENGLCAMERA2_CORE_VULKAN_RENDER_BACKEND_H

#include "IRenderBackend.h"

class VulkanRenderBackend : public IRenderBackend
{
public:
    VulkanRenderBackend() = default;
    ~VulkanRenderBackend() override = default;

    int  Init(int initType) override;
    int  UnInit() override;

    void UpdateFrame(NativeImage *pImage) override;
    void LoadLut(int index, NativeImage *pImage) override;
    void SetAlgorithmMode(bool enabled) override;
    void UpdateAlgorithmImage(NativeImage *pImage) override;
    void LoadShader(int shaderIndex, char *pShaderStr, int strLen) override;
    void SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                      int degree, int mirror) override;

    void SetShaderIndex(int shaderIndex) override;
    int  GetShaderIndex() override;

    void OnSurfaceCreated() override;
    void OnSurfaceChanged(int width, int height) override;
    void OnDrawFrame() override;
};

#endif // OPENGLCAMERA2_CORE_VULKAN_RENDER_BACKEND_H
