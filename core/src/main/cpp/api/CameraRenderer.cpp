/**
 * CameraRenderer.cpp —— 轻量 RAII 适配器
 *
 * 仅持有 CameraRenderContext 并转发调用；本文件不出现任何 JNI 类型，
 * JNI 边界完全由 SWIG 生成。
 */
#include "CameraRenderer.h"
#include "CameraRenderContext.h"
#include "FrameTypes.h"

CameraRenderer::CameraRenderer()
    : CameraRenderer(RENDER_BACKEND_GLES)
{
}

CameraRenderer::CameraRenderer(int renderType)
    : m_pContext(new CameraRenderContext(renderType))
{
}

CameraRenderer::~CameraRenderer()
{
    delete m_pContext;
    m_pContext = nullptr;
}

int CameraRenderer::Init(int initType)
{
    return m_pContext ? m_pContext->Init(initType) : -1;
}

int CameraRenderer::UnInit()
{
    return m_pContext ? m_pContext->UnInit() : 0;
}

void CameraRenderer::AttachSurface(void *pSurface)
{
    if (m_pContext) m_pContext->SetNativeWindow(pSurface);
}

void CameraRenderer::DetachSurface()
{
    if (m_pContext) m_pContext->OnSurfaceDestroyed();
}

void CameraRenderer::UpdateFrame(int format, uint8_t *pBuffer, int width, int height)
{
    if (m_pContext) m_pContext->UpdateFrame(format, pBuffer, width, height);
}

void CameraRenderer::LoadLut(int index, int format, int width, int height, uint8_t *pData)
{
    if (m_pContext) m_pContext->LoadLut(index, format, width, height, pData);
}

void CameraRenderer::LoadShader(int shaderIndex, char *pShaderStr, int strLen)
{
    if (m_pContext) m_pContext->LoadShader(shaderIndex, pShaderStr, strLen);
}

void CameraRenderer::SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                                    int degree, int mirror)
{
    if (m_pContext) m_pContext->SetTransform(translateX, translateY, scaleX, scaleY, degree, mirror);
}

void CameraRenderer::SetParamInt(int paramType, int value)
{
    if (m_pContext) m_pContext->SetParam(paramType, value);
}

int CameraRenderer::GetParamInt(int paramType)
{
    return m_pContext ? m_pContext->GetParam(paramType) : -1;
}

void CameraRenderer::OnSurfaceCreated()
{
    if (m_pContext) m_pContext->OnSurfaceCreated();
}

void CameraRenderer::OnSurfaceChanged(int width, int height)
{
    if (m_pContext) m_pContext->OnSurfaceChanged(width, height);
}

void CameraRenderer::OnDrawFrame()
{
    if (m_pContext) m_pContext->OnDrawFrame();
}
