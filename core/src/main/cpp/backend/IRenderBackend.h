/**
 * IRenderBackend.h —— 后端无关的渲染契约
 *
 * CameraRenderContext 只依赖该接口。GLES、Vulkan 或后续其它图形 API
 * 均在各自目录中实现，纹理/管线等实现细节不进入公共契约。
 */
#ifndef OPENGLCAMERA2_CORE_IRENDER_BACKEND_H
#define OPENGLCAMERA2_CORE_IRENDER_BACKEND_H

#include <cstring>
#include "FrameTypes.h"
#include "ImageDef.h"

class IRenderBackend
{
public:
    IRenderBackend()
        : m_isProgramChanged(false),
          m_viewportWidth(0),
          m_viewportHeight(0),
          m_isTextureDirty(false)
    {
        std::memset(&m_renderFrame, 0, sizeof(NativeImage));
    }

    virtual ~IRenderBackend() = default;

    virtual int  Init(int initType) = 0;
    virtual int  UnInit() = 0;

    /* Vulkan 等基于窗口系统的后端需要原生窗口；GLES 后端为空实现。 */
    virtual void SetNativeWindow(void *pWindow) = 0;
    virtual void OnSurfaceDestroyed() = 0;

    virtual void UpdateFrame(NativeImage *pImage) = 0;
    virtual void LoadLut(int index, NativeImage *pImage) = 0;

    /* 算法结果统一走这条入口：后端负责把 RGBA 上传为纹理并绘制。 */
    virtual void SetAlgorithmMode(bool enabled) = 0;
    virtual void UpdateAlgorithmImage(NativeImage *pImage) = 0;
    /* 后端相关：GLES 重建着色器程序，Vulkan 后续可映射为 pipeline 变体。 */
    virtual void LoadShader(int shaderIndex, char *pShaderStr, int strLen) = 0;
    virtual void SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                              int degree, int mirror) = 0;

    virtual void SetShaderIndex(int shaderIndex) = 0;
    virtual int  GetShaderIndex() = 0;

    virtual void OnSurfaceCreated() = 0;
    virtual void OnSurfaceChanged(int width, int height) = 0;
    virtual void OnDrawFrame() = 0;

protected:
    volatile bool   m_isProgramChanged;
    size_t          m_viewportWidth;
    size_t          m_viewportHeight;
    NativeImage     m_renderFrame;
    TransformMatrix m_transform;
    volatile bool   m_isTextureDirty;
};

#endif // OPENGLCAMERA2_CORE_IRENDER_BACKEND_H
