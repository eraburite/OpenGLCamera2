/**
 * ByteFlowRenderContext.h
 *
 * Owns the native render engine (GLByteFlowRender) and the optional
 * example-mode filter. JNI bookkeeping has been removed: context lifetime is
 * now managed by the SWIG-facing ByteFlowRenderer RAII class in ../api.
 *
 * Upstream: https://github.com/githubhaohao/OpenGLCamera2
 */
#ifndef OPENGLCAMERA2_BYTEFLOWRENDERCONTEXT_H
#define OPENGLCAMERA2_BYTEFLOWRENDERCONTEXT_H

#include <cstdint>
#include <ByteFlowRender.h>
#include <vec2.hpp>
#include "GLExampleBase.h"

#define GL_RENDER_TYPE   0
#define CL_RENDER_TYPE   1

#define PARAM_TYPE_SET_SHADER_INDEX   201
#define PARAM_TYPE_SET_EXAMPLE        202

using namespace glm;

class ByteFlowRenderContext
{
public:
    explicit ByteFlowRenderContext(int renderType = GL_RENDER_TYPE);
    ~ByteFlowRenderContext();

    int  Init(int initType);
    int  UnInit();

    void UpdateFrame(int format, uint8_t *pBuffer, int width, int height);
    void LoadLutImageData(int index, int format, int width, int height, uint8_t *pData);
    void LoadFragShaderScript(int shaderIndex, char *pShaderStr, int strLen);
    void SetTransformMatrix(float translateX, float translateY, float scaleX, float scaleY, int degree, int mirror);
    void SetParamsInt(int paramType, int param);
    int  GetParamsInt(int paramType);

    void OnSurfaceCreated();
    void OnSurfaceChanged(int width, int height);
    void OnDrawFrame();

private:
    void CreateExample(int exampleIndex);

    ByteFlowRender *m_pByteFlowRender;
    GLExampleBase  *m_pCurGlFilter;
    GLExampleBase  *m_pBeforeGlFilter;
    volatile bool   m_bIsExampleMode;

    vec2            m_ViewPort;
    TransformMatrix m_TransformMatrix;
};

#endif // OPENGLCAMERA2_BYTEFLOWRENDERCONTEXT_H
