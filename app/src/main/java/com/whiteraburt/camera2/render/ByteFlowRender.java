package com.byteflow.openglcamera2.render;

/**
 * Abstract base for the native renderers.
 *
 * <p>JNI implementation note: the 13 {@code native_*} methods below used to be
 * backed by a hand-written JniImpl.cpp that resolved the native context from
 * a {@code jfieldID} on this object.  They are now thin delegates to the
 * SWIG-generated {@link GLESRender} proxy, which carries an opaque jlong
 * handle.  The public/protected Java surface is unchanged, so subclasses such
 * as {@code GLByteFlowRender} need no modification.</p>
 */
public abstract class ByteFlowRender {
    public static final int GL_RENDER_TYPE = 0;
    public static final int CL_RENDER_TYPE = 1;

    public static final int IMAGE_FORMAT_RGBA = 0x01;
    public static final int IMAGE_FORMAT_NV21 = 0x02;
    public static final int IMAGE_FORMAT_NV12 = 0x03;
    public static final int IMAGE_FORMAT_I420 = 0x04;

    public static final int PARAM_TYPE_SET_SHADER_INDEX = 201;
    public static final int PARAM_TYPE_SET_EXAMPLE      = 202;

    public static final int EXAMPLE_TYPE = 300;
    public static final int EXAMPLE_TYPE_KEY_CONVEYOR_BELT = EXAMPLE_TYPE;
    public static final int EXAMPLE_TYPE_KEY_BLUELINE_CHALLENGE = EXAMPLE_TYPE + 1;

    static {
        // GLESRenderJNI also loads this library in its own static initializer;
        // keeping it here preserves the original loading point.
        System.loadLibrary("byteflow_render");
    }

    /** Opaque handle to the native ByteFlowRenderContext (SWIG jlong). */
    private long mNativeContextHandle;

    protected void native_CreateContext(int renderType) {
        mNativeContextHandle = GLESRender.CreateContext(renderType);
    }

    protected void native_DestroyContext() {
        GLESRender.DestroyContext(mNativeContextHandle);
        mNativeContextHandle = 0L;
    }

    protected int native_Init(int initType) {
        return GLESRender.Init(mNativeContextHandle, initType);
    }

    protected int native_UnInit() {
        return GLESRender.UnInit(mNativeContextHandle);
    }

    protected void native_UpdateFrame(int format, byte[] data, int width, int height) {
        GLESRender.UpdateFrame(mNativeContextHandle, format, data, width, height);
    }

    protected void native_LoadFilterData(int index, int format, int width, int height, byte[] bytes) {
        GLESRender.LoadFilterData(mNativeContextHandle, index, format, width, height, bytes);
    }

    protected void native_LoadShaderScript(int shaderIndex, String scriptStr) {
        GLESRender.LoadShaderScript(mNativeContextHandle, shaderIndex, scriptStr);
    }

    protected void native_SetTransformMatrix(float translateX, float translateY, float scaleX, float scaleY, int degree, int mirror) {
        GLESRender.SetTransformMatrix(mNativeContextHandle, translateX, translateY, scaleX, scaleY, degree, mirror);
    }

    protected void native_SetParamsInt(int paramType, int value) {
        GLESRender.SetParamsInt(mNativeContextHandle, paramType, value);
    }

    protected int native_GetParamsInt(int paramType) {
        return GLESRender.GetParamsInt(mNativeContextHandle, paramType);
    }

    protected void native_OnSurfaceCreated() {
        GLESRender.OnSurfaceCreated(mNativeContextHandle);
    }

    protected void native_OnSurfaceChanged(int width, int height) {
        GLESRender.OnSurfaceChanged(mNativeContextHandle, width, height);
    }

    protected void native_OnDrawFrame() {
        GLESRender.OnDrawFrame(mNativeContextHandle);
    }
}
