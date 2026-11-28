/**
 * GLESRender.cpp
 *
 * Implementation of the SWIG-facing facade.  Thin wrappers that recover the
 * ByteFlowRenderContext from a jlong handle and forward the call.
 */
#include "GLESRender.h"
#include "RenderContext.h"

#define SAFE_CONTEXT(handle, action) \
    ByteFlowRenderContext *pContext = reinterpret_cast<ByteFlowRenderContext *>(handle); \
    if (pContext) { action; }

jlong CreateContext(jint renderType) {
    return reinterpret_cast<jlong>(new ByteFlowRenderContext(renderType));
}

void DestroyContext(jlong handle) {
    ByteFlowRenderContext *pContext = reinterpret_cast<ByteFlowRenderContext *>(handle);
    delete pContext;
}

jint Init(jlong handle, jint initType) {
    SAFE_CONTEXT(handle, return pContext->Init(initType))
    return BF_ERROR;
}

jint UnInit(jlong handle) {
    SAFE_CONTEXT(handle, return pContext->UnInit())
    return BF_OK;
}

void UpdateFrame(jlong handle, jint format,
                 uint8_t *pBuffer, jint width, jint height) {
    SAFE_CONTEXT(handle, pContext->UpdateFrame(format, pBuffer, width, height))
}

void LoadFilterData(jlong handle, jint index, jint format,
                    jint width, jint height, uint8_t *pData) {
    SAFE_CONTEXT(handle, pContext->LoadLutImageData(index, format, width, height, pData))
}

void LoadShaderScript(jlong handle, jint shaderIndex,
                      char *pShaderStr, jint strLen) {
    SAFE_CONTEXT(handle, pContext->LoadFragShaderScript(shaderIndex, pShaderStr, strLen))
}

void SetTransformMatrix(jlong handle, jfloat translateX,
                        jfloat translateY, jfloat scaleX,
                        jfloat scaleY, jint degree, jint mirror) {
    SAFE_CONTEXT(handle, pContext->SetTransformMatrix(translateX, translateY, scaleX,
                                                      scaleY, degree, mirror))
}

void SetParamsInt(jlong handle, jint paramType, jint param) {
    SAFE_CONTEXT(handle, pContext->SetParamsInt(paramType, param))
}

jint GetParamsInt(jlong handle, jint paramType) {
    SAFE_CONTEXT(handle, return pContext->GetParamsInt(paramType))
    return BF_ERROR;
}

void OnSurfaceCreated(jlong handle) {
    SAFE_CONTEXT(handle, pContext->OnSurfaceCreated())
}

void OnSurfaceChanged(jlong handle, jint width, jint height) {
    SAFE_CONTEXT(handle, pContext->OnSurfaceChanged(width, height))
}

void OnDrawFrame(jlong handle) {
    SAFE_CONTEXT(handle, pContext->OnDrawFrame())
}
