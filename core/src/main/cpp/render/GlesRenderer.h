/**
 * GlesRenderer.h —— OpenGL ES 渲染器抽象
 *
 * 只定义渲染上下文需要使用的公共契约；纹理创建/更新等实现细节由
 * GlesCameraRenderer 自行管理，不再污染抽象接口。
 */
#ifndef OPENGLCAMERA2_CORE_GLES_RENDERER_H
#define OPENGLCAMERA2_CORE_GLES_RENDERER_H

#include <cstring>
#include "CameraFrameDef.h"
#include "ImageDef.h"

class GlesRenderer
{
public:
    GlesRenderer()
        : m_isProgramChanged(false),
          m_viewportWidth(0),
          m_viewportHeight(0),
          m_isTextureDirty(false)
    {
        std::memset(&m_renderFrame, 0, sizeof(NativeImage));
    }

    virtual ~GlesRenderer() = default;

    virtual int  Init(int initType) = 0;
    virtual int  UnInit() = 0;

    virtual void UpdateFrame(NativeImage *pImage) = 0;
    virtual void LoadLut(int index, NativeImage *pImage) = 0;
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

#endif // OPENGLCAMERA2_CORE_GLES_RENDERER_H
