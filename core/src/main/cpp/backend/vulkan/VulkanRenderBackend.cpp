/** VulkanRenderBackend.cpp —— Vulkan 后端占位实现，后续在此接入真实管线。 */

#include "VulkanRenderBackend.h"
#include "LogUtil.h"

namespace {
void WarnNotReady(const char *method)
{
    LOGCATE("VulkanRenderBackend::%s not implemented yet", method);
}
}

int VulkanRenderBackend::Init(int initType)
{
    (void) initType;
    WarnNotReady("Init");
    return RENDER_ERROR;
}

int VulkanRenderBackend::UnInit()
{
    WarnNotReady("UnInit");
    return RENDER_OK;
}

void VulkanRenderBackend::UpdateFrame(NativeImage *pImage)
{
    (void) pImage;
    WarnNotReady("UpdateFrame");
}

void VulkanRenderBackend::LoadLut(int index, NativeImage *pImage)
{
    (void) index;
    (void) pImage;
    WarnNotReady("LoadLut");
}

void VulkanRenderBackend::SetAlgorithmMode(bool enabled)
{
    (void) enabled;
    WarnNotReady("SetAlgorithmMode");
}

void VulkanRenderBackend::UpdateAlgorithmImage(NativeImage *pImage)
{
    (void) pImage;
    WarnNotReady("UpdateAlgorithmImage");
}

void VulkanRenderBackend::LoadShader(int shaderIndex, char *pShaderStr, int strLen)
{
    (void) shaderIndex;
    (void) pShaderStr;
    (void) strLen;
    WarnNotReady("LoadShader");
}

void VulkanRenderBackend::SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                                       int degree, int mirror)
{
    (void) translateX;
    (void) translateY;
    (void) scaleX;
    (void) scaleY;
    (void) degree;
    (void) mirror;
    WarnNotReady("SetTransform");
}

void VulkanRenderBackend::SetShaderIndex(int shaderIndex)
{
    (void) shaderIndex;
    WarnNotReady("SetShaderIndex");
}

int VulkanRenderBackend::GetShaderIndex()
{
    WarnNotReady("GetShaderIndex");
    return 0;
}

void VulkanRenderBackend::OnSurfaceCreated()
{
    WarnNotReady("OnSurfaceCreated");
}

void VulkanRenderBackend::OnSurfaceChanged(int width, int height)
{
    (void) width;
    (void) height;
    WarnNotReady("OnSurfaceChanged");
}

void VulkanRenderBackend::OnDrawFrame()
{
    WarnNotReady("OnDrawFrame");
}
