/**
 * ByteFlowRenderer.h
 *
 * SWIG-facing C++ wrapper around ByteFlowRenderContext.
 *
 * Design notes
 * ------------
 * The previous JNI layer was a set of free C functions taking an opaque
 * jlong handle that Java had to carry and free by hand.  This class instead
 * owns the context via RAII: SWIG generates a Java proxy with a swigCPtr and
 * a delete() method, so the handle is managed by the proxy, not by app code.
 *
 * Only this header is exposed to SWIG (see GLESRender.i); the render engine,
 * glm and OpenCV remain native implementation details.
 */
#ifndef OPENGLCAMERA2_BYTEFLOW_RENDERER_H
#define OPENGLCAMERA2_BYTEFLOW_RENDERER_H

#include <cstdint>

class ByteFlowRenderContext;

class ByteFlowRenderer
{
public:
    ByteFlowRenderer();
    ~ByteFlowRenderer();

    /* Non-copyable: owns a single native context. */
    ByteFlowRenderer(const ByteFlowRenderer &) = delete;
    ByteFlowRenderer &operator=(const ByteFlowRenderer &) = delete;

    /* ---------- lifecycle ---------- */
    int  Init(int initType = 0);
    int  UnInit();

    /* ---------- rendering ---------- */
    void UpdateFrame(int format, uint8_t *pBuffer, int width, int height);
    void LoadLut(int index, int format, int width, int height, uint8_t *pData);
    void LoadShader(int shaderIndex, char *pShaderStr, int strLen);
    void SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                      int degree, int mirror);

    /* ---------- parameters ---------- */
    void SetParamInt(int paramType, int value);
    int  GetParamInt(int paramType);

    /* ---------- GLSurfaceView.Callback forwarding ---------- */
    void OnSurfaceCreated();
    void OnSurfaceChanged(int width, int height);
    void OnDrawFrame();

private:
    ByteFlowRenderContext *m_pContext;
};

#endif // OPENGLCAMERA2_BYTEFLOW_RENDERER_H
