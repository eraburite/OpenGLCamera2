package com.byteflow.core.render;

/**
 * Constants shared between the app layer and the core renderer.
 *
 * <p>Centralised here so the app no longer imports implementation headers or
 * duplicates magic numbers. Values mirror the C++ definitions in
 * RenderContext.h / ByteFlowDef.h and must stay in sync.</p>
 */
public final class RenderConstants {
    private RenderConstants() {
    }

    /* Image formats (mirrors util/ImageDef.h) */
    public static final int IMAGE_FORMAT_RGBA = 0x01;
    public static final int IMAGE_FORMAT_NV21 = 0x02;
    public static final int IMAGE_FORMAT_NV12 = 0x03;
    public static final int IMAGE_FORMAT_I420 = 0x04;

    /* Parameter types (mirrors context/RenderContext.h) */
    public static final int PARAM_SET_SHADER_INDEX = 201;
    public static final int PARAM_SET_EXAMPLE = 202;
    /* Backward-compatible aliases used by the app layer. */
    public static final int PARAM_TYPE_SET_SHADER_INDEX = PARAM_SET_SHADER_INDEX;
    public static final int PARAM_TYPE_SET_EXAMPLE = PARAM_SET_EXAMPLE;

    /* Example effects (mirrors example/GLExampleBase.h) */
    public static final int EXAMPLE_TYPE = 300;
    public static final int EXAMPLE_KEY_CONVEYOR_BELT = EXAMPLE_TYPE;
    public static final int EXAMPLE_KEY_BLUELINE_CHALLENGE = EXAMPLE_TYPE + 1;
    public static final int EXAMPLE_TYPE_KEY_CONVEYOR_BELT = EXAMPLE_KEY_CONVEYOR_BELT;
    public static final int EXAMPLE_TYPE_KEY_BLUELINE_CHALLENGE = EXAMPLE_KEY_BLUELINE_CHALLENGE;

    /** Number of built-in shader slots. */
    public static final int SHADER_SLOT_COUNT = 34;
}
