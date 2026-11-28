/**
 * VulkanRenderBackend.h —— Vulkan 渲染后端
 *
 * 与 GLES 后端实现同一份 IRenderBackend 契约：算法只投递 RGBA NativeImage，
 * 本后端负责创建 swapchain、纹理、描述符与图形管线，并把该纹理绘制到窗口。
 * Vulkan 对象全部藏在 Impl 中，避免公共头暴露 NDK/SDK 的 Vulkan 类型。
 */
#ifndef OPENGLCAMERA2_CORE_VULKAN_RENDER_BACKEND_H
#define OPENGLCAMERA2_CORE_VULKAN_RENDER_BACKEND_H

#include <memory>
#include "IRenderBackend.h"

class VulkanRenderBackend : public IRenderBackend
{
public:
    VulkanRenderBackend();
    ~VulkanRenderBackend() override;

    int  Init(int initType) override;
    int  UnInit() override;

    void SetNativeWindow(void *pWindow) override;
    void OnSurfaceDestroyed() override;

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

private:
    struct Impl;
    std::unique_ptr<Impl> m_pImpl;
};

#endif // OPENGLCAMERA2_CORE_VULKAN_RENDER_BACKEND_H
