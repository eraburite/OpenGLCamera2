/**
 * GLESRender.h
 *
 * SWIG-facing facade over ByteFlowRenderContext.
 *
 * The original hand-written JniImpl.cpp implements 13 JNI entry points that
 * look up the native context through a jfieldID stored on the Java object
 * (mNativeContextHandle).  SWIG cannot see that field, so this facade exposes
 * an equivalent C++ API using explicit jlong handles:
 *
 *   - CreateContext() returns reinterpret_cast<jlong>(new ByteFlowRenderContext)
 *   - every other method takes that handle as its first argument
 *   - DestroyContext() deletes it
 *
 * The .i file maps byte arrays / strings to byte[] / String, so the generated
 * Java proxy keeps the same signatures that GLByteFlowRender already calls.
 *
 * NOTE: JNIEXPORT / JNICALL are intentionally absent -- SWIG does not expand
 * those MSVC/JNI macros when parsing, and the generated wrapper supplies the
 * real JNI export decoration for the Java entry points itself.
 */
#ifndef OPENGLCAMERA2_GLES_RENDER_H
#define OPENGLCAMERA2_GLES_RENDER_H

#include <cstdint>
#include <jni.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- context lifecycle ---------- */

jlong CreateContext(jint renderType);
void  DestroyContext(jlong handle);

/* ---------- render operations ---------- */

jint  Init(jlong handle, jint initType);
jint  UnInit(jlong handle);

void  UpdateFrame(jlong handle, jint format,
                  uint8_t *pBuffer, jint width, jint height);
void  LoadFilterData(jlong handle, jint index, jint format,
                     jint width, jint height, uint8_t *pData);
void  LoadShaderScript(jlong handle, jint shaderIndex,
                       char *pShaderStr, jint strLen);
void  SetTransformMatrix(jlong handle, jfloat translateX,
                         jfloat translateY, jfloat scaleX,
                         jfloat scaleY, jint degree, jint mirror);
void  SetParamsInt(jlong handle, jint paramType, jint param);
jint  GetParamsInt(jlong handle, jint paramType);
void  OnSurfaceCreated(jlong handle);
void  OnSurfaceChanged(jlong handle, jint width, jint height);
void  OnDrawFrame(jlong handle);

#ifdef __cplusplus
}
#endif

#endif /* OPENGLCAMERA2_GLES_RENDER_H */
