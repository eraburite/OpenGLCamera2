/**
 * CameraRenderContext.h —— 渲染编排上下文
 *
 * 只负责生命周期分发、帧投递与算法切换：具体绘制由 IRenderBackend 实现，
 * 特效由 IFrameAlgorithm 策略实现。两者均通过工厂创建，便于后续接入 Vulkan。
 */
#ifndef OPENGLCAMERA2_CORE_CAMERA_RENDER_CONTEXT_H
#define OPENGLCAMERA2_CORE_CAMERA_RENDER_CONTEXT_H

#include <cstdint>
#include <memory>
#include <vec2.hpp>
#include "FrameTypes.h"
#include "RenderBackend.h"
#include "IFrameAlgorithm.h"

#define PARAM_SET_SHADER_INDEX   201
#define PARAM_SET_ALGORITHM      202
#define PARAM_SET_EXAMPLE        PARAM_SET_ALGORITHM

class CameraRenderContext
{
public:
    explicit CameraRenderContext(int renderType = RENDER_BACKEND_GLES);
    ~CameraRenderContext();

    int  Init(int initType);
    int  UnInit();

    void SetNativeWindow(void *pWindow);
    void OnSurfaceDestroyed();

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
    void SelectAlgorithm(int algorithmId);
    static void ReleaseAlgorithm(std::unique_ptr<IFrameAlgorithm> &algorithm);

    std::unique_ptr<IRenderBackend>    m_renderBackend;
    std::unique_ptr<IFrameAlgorithm>   m_currentAlgorithm;
    std::unique_ptr<IFrameAlgorithm>   m_previousAlgorithm;
    volatile bool                      m_inAlgorithmMode;

    glm::vec2        m_viewport;
    TransformMatrix  m_transform;
};

#endif // OPENGLCAMERA2_CORE_CAMERA_RENDER_CONTEXT_H
