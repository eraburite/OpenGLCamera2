/* File: GLESRender.i
 *
 * SWIG interface for the OpenGLCamera2 native renderer.
 *
 * Wraps the RAII class ByteFlowRenderer (api/ByteFlowRenderer.h). SWIG
 * generates a Java proxy that owns a swigCPtr; callers use new/delete
 * instead of passing an opaque jlong handle around by hand.
 *
 * ------------------------------------------------------------------
 * Formatting note (why this file looks different from the reference)
 * ------------------------------------------------------------------
 * The reference D:/Study/Git/GLESRender.i had all directives collapsed
 * onto three physical lines, e.g.
 *
 *     %includevarious.i          -> must be: %include "various.i"
 *     %typemap(jni)uint8_t*UBYTE -> must be: %typemap(jni) uint8_t *UBYTE
 *     %module GLESRender//%apply ...  (a // comment swallowed the rest)
 *
 * SWIG is line-oriented for comments and whitespace-sensitive between
 * directives, so that file cannot be parsed.  Every directive below is
 * on its own line with explicit spaces and quoted filenames.
 */

%module GLESRender

%{
#include "ByteFlowRenderer.h"
%}

/* ------------------------------------------------------------------
 * Typemap: uint8_t * <-> Java byte[]
 * ------------------------------------------------------------------
 * The wrapper never owns the buffer; the byte[] is pinned only for the
 * duration of the call and released with JNI_ABORT (input-only).
 * ------------------------------------------------------------------ */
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

/* Bind the named typemap to the two buffer parameters used by the class. */
%apply uint8_t *UBYTE { uint8_t *pBuffer, uint8_t *pData };

/* ------------------------------------------------------------------
 * Typemap: (char *pShaderStr, int strLen) <-> Java String
 * ------------------------------------------------------------------
 * SWIG's built-in (char *STRING, int LENGTH) maps to byte[] on the
 * Java side.  We want a String, so use an explicit multi-argument
 * typemap that pins a jstring to UTF-8 and derives its length.
 * The two types must match the C++ declaration exactly (int, not jint),
 * otherwise SWIG treats the length as a separate Java parameter.
 * ------------------------------------------------------------------ */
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

/* ------------------------------------------------------------------
 * Load the shared library from the generated JNI class.
 * ------------------------------------------------------------------ */
%pragma(java) jniclasscode=%{
    static {
        System.loadLibrary("byteflow_render");
    }
%}

/* Expose only the RAII wrapper; the engine, glm and OpenCV stay private. */
%include "ByteFlowRenderer.h"
