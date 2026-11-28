/**
 * CameraRenderContext.cpp —— 渲染编排上下文实现
 *
 * 负责生命周期分发、帧数据投递、LUT/着色器加载与算法策略切换。
 */

#include "CameraRenderContext.h"
#include "AlgorithmFactory.h"
#include "LogUtil.h"

CameraRenderContext::CameraRenderContext(int renderType)
    : m_renderBackend(RenderBackendFactory::Create(renderType)),
      m_currentAlgorithm(nullptr),
      m_previousAlgorithm(nullptr),
      m_inAlgorithmMode(false),
      m_viewport(0, 0)
{
}

CameraRenderContext::~CameraRenderContext()
{
    UnInit();
}

int CameraRenderContext::Init(int initType)
{
    return m_renderBackend ? m_renderBackend->Init(initType) : RENDER_ERROR;
}

int CameraRenderContext::UnInit()
{
    ReleaseAlgorithm(m_currentAlgorithm);
    ReleaseAlgorithm(m_previousAlgorithm);
    m_inAlgorithmMode = false;
    if (m_renderBackend) m_renderBackend->SetAlgorithmMode(false);
    return m_renderBackend ? m_renderBackend->UnInit() : RENDER_OK;
}

void CameraRenderContext::SetNativeWindow(void *pWindow)
{
    if (m_renderBackend) m_renderBackend->SetNativeWindow(pWindow);
}

void CameraRenderContext::OnSurfaceDestroyed()
{
    if (m_renderBackend) m_renderBackend->OnSurfaceDestroyed();
}

void CameraRenderContext::UpdateFrame(int format, uint8_t *pBuffer, int width, int height)
{
    LOGCATE("CameraRenderContext::UpdateFrame format=%d, width=%d, height=%d, pData=%p",
            format, width, height, pBuffer);

    NativeImage nativeImage;
    nativeImage.format = format;
    nativeImage.width = width;
    nativeImage.height = height;
    nativeImage.ppPlane[0] = pBuffer;

    switch (format)
    {
        case IMAGE_FORMAT_NV12:
        case IMAGE_FORMAT_NV21:
            nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
            break;
        case IMAGE_FORMAT_I420:
            nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
            nativeImage.ppPlane[2] = nativeImage.ppPlane[1] + width * height / 4;
            break;
        default:
            break;
    }

    // 原始帧始终投递给后端，保证从算法切回滤镜时不会用到过期帧。
    if (m_renderBackend)
    {
        m_renderBackend->UpdateFrame(&nativeImage);
    }
    if (m_inAlgorithmMode && m_currentAlgorithm)
    {
        m_currentAlgorithm->LoadImage(&nativeImage);
    }
}

void CameraRenderContext::LoadLut(int index, int format, int width, int height, uint8_t *pData)
{
    LOGCATE("CameraRenderContext::LoadLut index=%d, format=%d, width=%d, height=%d, pData=%p",
            index, format, width, height, pData);

    NativeImage nativeImage;
    nativeImage.format = format;
    nativeImage.width = width;
    nativeImage.height = height;
    nativeImage.ppPlane[0] = pData;

    switch (format)
    {
        case IMAGE_FORMAT_NV12:
        case IMAGE_FORMAT_NV21:
            nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
            break;
        case IMAGE_FORMAT_I420:
            nativeImage.ppPlane[1] = nativeImage.ppPlane[0] + width * height;
            nativeImage.ppPlane[2] = nativeImage.ppPlane[1] + width * height / 4;
            break;
        default:
            break;
    }

    if (m_renderBackend)
    {
        m_renderBackend->LoadLut(index, &nativeImage);
    }
}

void CameraRenderContext::LoadShader(int shaderIndex, char *pShaderStr, int strLen)
{
    LOGCATE("CameraRenderContext::LoadShader shaderIndex = %d, pShaderStr = %s, strLen = %d",
            shaderIndex, pShaderStr, strLen);

    ReleaseAlgorithm(m_currentAlgorithm);
    ReleaseAlgorithm(m_previousAlgorithm);
    m_inAlgorithmMode = false;

    if (m_renderBackend)
    {
        m_renderBackend->SetAlgorithmMode(false);
        m_renderBackend->LoadShader(shaderIndex, pShaderStr, strLen);
    }
}

void CameraRenderContext::SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                                       int degree, int mirror)
{
    if (m_renderBackend)
    {
        m_renderBackend->SetTransform(translateX, translateY, scaleX, scaleY, degree, mirror);
    }

    m_transform.translateX = translateX;
    m_transform.translateY = translateY;
    m_transform.scaleX = scaleX;
    m_transform.scaleY = scaleY;
    m_transform.degree = degree;
    m_transform.mirror = mirror;
}

void CameraRenderContext::SetParam(int paramType, int param)
{
    LOGCATE("CameraRenderContext::SetParam paramType = %d, param = %d", paramType, param);
    if (paramType == PARAM_SET_ALGORITHM)
    {
        SelectAlgorithm(param);
    }
}

int CameraRenderContext::GetParam(int paramType)
{
    LOGCATE("CameraRenderContext::GetParam paramType = %d", paramType);
    if (paramType == PARAM_SET_SHADER_INDEX && m_renderBackend)
    {
        return m_renderBackend->GetShaderIndex();
    }
    return -1;
}

void CameraRenderContext::OnSurfaceCreated()
{
    if (m_renderBackend)
    {
        m_renderBackend->OnSurfaceCreated();
    }
}

void CameraRenderContext::OnSurfaceChanged(int width, int height)
{
    m_viewport = glm::vec2(width, height);
    if (m_renderBackend)
    {
        m_renderBackend->OnSurfaceChanged(width, height);
    }
}

void CameraRenderContext::OnDrawFrame()
{
    ReleaseAlgorithm(m_previousAlgorithm);

    if (!m_renderBackend)
    {
        return;
    }

    if (m_inAlgorithmMode && m_currentAlgorithm)
    {
        // 算法只产出 RGBA NativeImage；上传纹理和绘制统一交给后端。
        NativeImage *output = m_currentAlgorithm->Process();
        if (output != nullptr)
        {
            m_renderBackend->UpdateAlgorithmImage(output);
        }
    }
    m_renderBackend->OnDrawFrame();
}

void CameraRenderContext::SelectAlgorithm(int algorithmId)
{
    LOGCATE("CameraRenderContext::SelectAlgorithm algorithmId=%d", algorithmId);
    ReleaseAlgorithm(m_previousAlgorithm);
    m_previousAlgorithm = std::move(m_currentAlgorithm);
    m_currentAlgorithm = AlgorithmFactory::Create(algorithmId);
    m_inAlgorithmMode = static_cast<bool>(m_currentAlgorithm);

    if (m_renderBackend)
    {
        m_renderBackend->SetAlgorithmMode(m_inAlgorithmMode);
    }

    if (!m_currentAlgorithm)
    {
        ReleaseAlgorithm(m_previousAlgorithm);
    }
}

void CameraRenderContext::ReleaseAlgorithm(std::unique_ptr<IFrameAlgorithm> &algorithm)
{
    if (!algorithm)
    {
        return;
    }
    algorithm->Destroy();
    algorithm.reset();
}
