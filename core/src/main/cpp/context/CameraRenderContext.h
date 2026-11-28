/**
 * CameraRenderContext.h —— 原生渲染上下文
 *
 * 持有 GlesCameraRenderer 与可选特效样例；生命周期由 SWIG 门面 CameraRenderer 管理。
 */
#ifndef OPENGLCAMERA2_CORE_CAMERA_RENDER_CONTEXT_H
#define OPENGLCAMERA2_CORE_CAMERA_RENDER_CONTEXT_H

#include <cstdint>
#include <GlesRenderer.h>
#include <vec2.hpp>
#include "GLExampleBase.h"

#define GL_RENDER_TYPE   0
#define CL_RENDER_TYPE   1

#define PARAM_SET_SHADER_INDEX   201
#define PARAM_SET_EXAMPLE        202

using namespace glm;

class CameraRenderContext
{
public:
    explicit CameraRenderContext(int renderType = GL_RENDER_TYPE);
    ~CameraRenderContext();

    int  Init(int initType);
    int  UnInit();

    void UpdateFrame(int format, uint8_t *pBuffer, int width, int height);
    void LoadLut(int index, int format, int width, int height, uint8_t *pData);
    void LoadShader(int shaderIndex, char *pShaderStr, int strLen);
    void SetTransform(float translateX, float translateY, float scaleX, float scaleY, int degree, int mirror);
    void SetParam(int paramType, int param);
    int  GetParam(int paramType);

    void OnSurfaceCreated();
    void OnSurfaceChanged(int width, int height);
    void OnDrawFrame();

private:
    void CreateExample(int exampleIndex);

    GlesRenderer *m_pRenderer;
    GLExampleBase  *m_currentExample;
    GLExampleBase  *m_previousExample;
    volatile bool   m_inExampleMode;

    vec2            m_viewport;
    TransformMatrix m_transform;
};

#endif // OPENGLCAMERA2_CORE_CAMERA_RENDER_CONTEXT_H
