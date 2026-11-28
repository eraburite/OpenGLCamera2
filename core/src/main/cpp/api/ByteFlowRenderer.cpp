/**
 * ByteFlowRenderer.cpp
 *
 * Thin RAII adapter: owns a ByteFlowRenderContext and forwards every call.
 * No JNI types appear here -- SWIG generates the JNI boundary.
 */
#include "ByteFlowRenderer.h"
#include "RenderContext.h"

ByteFlowRenderer::ByteFlowRenderer()
    : m_pContext(new ByteFlowRenderContext(GL_RENDER_TYPE))
{
}

ByteFlowRenderer::~ByteFlowRenderer()
{
    delete m_pContext;
    m_pContext = nullptr;
}

int ByteFlowRenderer::Init(int initType)
{
    return m_pContext ? m_pContext->Init(initType) : -1;
}

int ByteFlowRenderer::UnInit()
{
    return m_pContext ? m_pContext->UnInit() : 0;
}

void ByteFlowRenderer::UpdateFrame(int format, uint8_t *pBuffer, int width, int height)
{
    if (m_pContext) m_pContext->UpdateFrame(format, pBuffer, width, height);
}

void ByteFlowRenderer::LoadLut(int index, int format, int width, int height, uint8_t *pData)
{
    if (m_pContext) m_pContext->LoadLutImageData(index, format, width, height, pData);
}

void ByteFlowRenderer::LoadShader(int shaderIndex, char *pShaderStr, int strLen)
{
    if (m_pContext) m_pContext->LoadFragShaderScript(shaderIndex, pShaderStr, strLen);
}

void ByteFlowRenderer::SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                                    int degree, int mirror)
{
    if (m_pContext) m_pContext->SetTransformMatrix(translateX, translateY, scaleX, scaleY, degree, mirror);
}

void ByteFlowRenderer::SetParamInt(int paramType, int value)
{
    if (m_pContext) m_pContext->SetParamsInt(paramType, value);
}

int ByteFlowRenderer::GetParamInt(int paramType)
{
    return m_pContext ? m_pContext->GetParamsInt(paramType) : -1;
}

void ByteFlowRenderer::OnSurfaceCreated()
{
    if (m_pContext) m_pContext->OnSurfaceCreated();
}

void ByteFlowRenderer::OnSurfaceChanged(int width, int height)
{
    if (m_pContext) m_pContext->OnSurfaceChanged(width, height);
}

void ByteFlowRenderer::OnDrawFrame()
{
    if (m_pContext) m_pContext->OnDrawFrame();
}
