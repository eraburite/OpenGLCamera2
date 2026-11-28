/**
 * CameraRenderer.h —— SWIG 对外门面
 *
 * 使用 RAII 持有 CameraRenderContext：Java 代理通过 new/delete 管理生命周期，
 * 不再需要手动传递 jlong 原生句柄。本头文件是 SWIG 唯一暴露的类型，
 * 渲染引擎、GLM 与 OpenCV 都保持在 :core 内部。
 */
#ifndef OPENGLCAMERA2_CORE_CAMERA_RENDERER_H
#define OPENGLCAMERA2_CORE_CAMERA_RENDERER_H

#include <cstdint>

class CameraRenderContext;

class CameraRenderer
{
public:
    /* renderType: RENDER_BACKEND_GLES / RENDER_BACKEND_VULKAN */
    CameraRenderer();
    explicit CameraRenderer(int renderType);
    ~CameraRenderer();

    CameraRenderer(const CameraRenderer &) = delete;
    CameraRenderer &operator=(const CameraRenderer &) = delete;

    /* 生命周期 */
    int  Init(int initType = 0);
    int  UnInit();

    /* Vulkan 后端需要绑定原生 Surface；GLES 后端忽略该调用。 */
    void AttachSurface(void *pSurface);
    void DetachSurface();

    /* 帧输入与资源加载 */
    void UpdateFrame(int format, uint8_t *pBuffer, int width, int height);
    void LoadLut(int index, int format, int width, int height, uint8_t *pData);
    void LoadShader(int shaderIndex, char *pShaderStr, int strLen);
    void SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                      int degree, int mirror);

    /* 参数读写：paramType 见 RenderConstants / CameraRenderContext.h */
    void SetParamInt(int paramType, int value);
    int  GetParamInt(int paramType);

    /* GLSurfaceView 生命周期转发 */
    void OnSurfaceCreated();
    void OnSurfaceChanged(int width, int height);
    void OnDrawFrame();

private:
    CameraRenderContext *m_pContext;
};

#endif // OPENGLCAMERA2_CORE_CAMERA_RENDERER_H
