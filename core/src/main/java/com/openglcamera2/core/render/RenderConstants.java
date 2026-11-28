package com.openglcamera2.core.render;

/**
 * 应用层和 :core 渲染引擎共享的协议常量。
 *
 * <p>集中定义在这里，避免上层重复硬编码 magic number。数值须与
 * CameraRenderContext.h、GLExampleBase.h、ImageDef.h 中的 C++ 定义保持一致。</p>
 */
public final class RenderConstants {
    private RenderConstants() {
    }

    /** 图像像素格式（对应 util/ImageDef.h）。 */
    public static final int IMAGE_FORMAT_RGBA = 0x01;
    public static final int IMAGE_FORMAT_NV21 = 0x02;
    public static final int IMAGE_FORMAT_NV12 = 0x03;
    public static final int IMAGE_FORMAT_I420 = 0x04;

    /** 渲染后端（对应 common/FrameTypes.h）。 */
    public static final int RENDER_BACKEND_GLES = 0;
    public static final int RENDER_BACKEND_VULKAN = 1;

    /** 参数类型（对应 context/CameraRenderContext.h）。 */
    public static final int PARAM_SET_SHADER_INDEX = 201;
    public static final int PARAM_SET_EXAMPLE = 202;

    /** 样例特效类型（对应 example/GLExampleBase.h）。 */
    public static final int EXAMPLE_TYPE = 300;
    public static final int EXAMPLE_KEY_CONVEYOR_BELT = EXAMPLE_TYPE;
    public static final int EXAMPLE_KEY_BLUELINE_CHALLENGE = EXAMPLE_TYPE + 1;

    /** 内置着色器槽位数量与需要外部纹理的特殊槽位。 */
    public static final int SHADER_SLOT_COUNT = 34;
    public static final int LUT_A_SHADER_SLOT = 19;
    public static final int LUT_B_SHADER_SLOT = 20;
    public static final int LUT_C_SHADER_SLOT = 21;
    public static final int LUT_D_SHADER_SLOT = 22;
    public static final int ASCII_SHADER_SLOT = 29;
    public static final int DEFAULT_SHADER_SLOT = 23;
}
