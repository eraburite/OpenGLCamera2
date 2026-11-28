/* CameraRenderer.i —— :core 对外唯一 SWIG 接口
 *
 * 只暴露 api/CameraRenderer.h 中的 RAII 门面，渲染引擎、GLM、OpenCV 均为
 * 内部实现细节。生成的 Java API 使用小驼峰命名，隐藏 C++ 的方法命名风格。
 */
%module CameraRenderApi

%{
#include <android/native_window_jni.h>
#include "CameraRenderer.h"
%}

/* C++ PascalCase -> Java lowerCamelCase，保持 Java 侧接口简洁一致。 */
%rename(init)             CameraRenderer::Init;
%rename(release)          CameraRenderer::UnInit;
%rename(submitFrame)      CameraRenderer::UpdateFrame;
%rename(loadLut)          CameraRenderer::LoadLut;
%rename(loadShader)       CameraRenderer::LoadShader;
%rename(setTransform)     CameraRenderer::SetTransform;
%rename(setParam)         CameraRenderer::SetParamInt;
%rename(getParam)         CameraRenderer::GetParamInt;
%rename(attachSurface)    CameraRenderer::AttachSurface;
%rename(detachSurface)    CameraRenderer::DetachSurface;
%rename(onSurfaceCreated) CameraRenderer::OnSurfaceCreated;
%rename(onSurfaceChanged) CameraRenderer::OnSurfaceChanged;
%rename(drawFrame)        CameraRenderer::OnDrawFrame;

/* uint8_t* <-> byte[]：输入数组只在调用期间锁定，不转移所有权。 */
%typemap(jni)    uint8_t *UBYTE "jbyteArray"
%typemap(jtype)  uint8_t *UBYTE "byte[]"
%typemap(jstype) uint8_t *UBYTE "byte[]"
%typemap(javain) uint8_t *UBYTE "$javainput"

%typemap(in) uint8_t *UBYTE {
    $1 = (uint8_t *) JCALL2(GetByteArrayElements, jenv, $input, NULL);
    if (!$1) {
        SWIG_JavaThrowException(jenv, SWIG_JavaOutOfMemoryError,
                                "GetByteArrayElements failed");
        return $null;
    }
}

%typemap(freearg) uint8_t *UBYTE {
    if ($1) {
        JCALL3(ReleaseByteArrayElements, jenv, $input, (jbyte *) $1, JNI_ABORT);
    }
}

%apply uint8_t *UBYTE { uint8_t *pBuffer, uint8_t *pData };

/* (char*, int) <-> String：直接以 UTF-8 字符串传 GLSL，避免 Java 侧拆成 byte[] + 长度。 */
%typemap(jni)    (char *pShaderStr, int strLen) "jstring"
%typemap(jtype)  (char *pShaderStr, int strLen) "String"
%typemap(jstype) (char *pShaderStr, int strLen) "String"
%typemap(javain) (char *pShaderStr, int strLen) "$javainput"

%typemap(in) (char *pShaderStr, int strLen) {
    $1 = (char *) JCALL2(GetStringUTFChars, jenv, $input, NULL);
    if (!$1) {
        SWIG_JavaThrowException(jenv, SWIG_JavaOutOfMemoryError,
                                "GetStringUTFChars failed");
        return $null;
    }
    $2 = (int) JCALL1(GetStringUTFLength, jenv, $input);
}

%typemap(freearg) (char *pShaderStr, int strLen) {
    if ($1) {
        JCALL2(ReleaseStringUTFChars, jenv, $input, $1);
    }
}

/* Surface <-> ANativeWindow：Java API 只暴露 Object，保持 API JAR 不依赖 Android 类型。 */
%typemap(jni)    void *SURFACE "jobject"
%typemap(jtype)  void *SURFACE "Object"
%typemap(jstype) void *SURFACE "Object"
%typemap(javain) void *SURFACE "$javainput"

%typemap(in) void *SURFACE {
    $1 = ANativeWindow_fromSurface(jenv, $input);
}

%typemap(freearg) void *SURFACE {
    if ($1) {
        ANativeWindow_release(static_cast<ANativeWindow *>($1));
    }
}

%apply void *SURFACE { void *pSurface };

%pragma(java) jniclasscode=%{
    static {
        System.loadLibrary("openglcamera2_render");
    }
%}

%include "CameraRenderer.h"
