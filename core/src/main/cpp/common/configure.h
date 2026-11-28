/**
 * configure.h —— 由 core/CMakeLists.txt 从 cmake/configure.h.in 生成，请勿手工修改。
 *
 * 内置滤镜的着色器槽位与动画节奏常量在此集中定义，GLES / Vulkan 后端共用同一份，
 * 避免各自硬编码导致数值漂移。修改槽位只需改 CMakeLists.txt 中的 OC2_SHADER_* 变量。
 */
#ifndef OPENGLCAMERA2_CORE_CONFIGURE_H
#define OPENGLCAMERA2_CORE_CONFIGURE_H

/* 内置着色器槽位（与 core/src/main/java/.../RenderConstants.java 同步生成）。 */
#define SPLIT_SCREEN_SHADER_INDEX     13
#define COLOR_SHIFT_SHADER_INDEX      14
#define ANTI_WHITE_SHADER_INDEX       15
#define SCALE_CIRCLE_SHADER_INDEX     16
#define ROTATE_CIRCLE_SHADER_INDEX    17
#define DYNAMIC_GLITCH_SHADER_INDEX   18
#define LUT_A_SHADER_INDEX            19
#define LUT_B_SHADER_INDEX            20
#define LUT_C_SHADER_INDEX            21
#define LUT_D_SHADER_INDEX            22
#define DOUYIN_SHADER_INDEX           23
#define GHOST_SHADER_INDEX            26
#define ASCII_SHADER_INDEX            29
#define MATTE_BLUR_SHADER_INDEX       30
#define POLAR_MOSAIC_SHADER_INDEX     31
#define FIREWORKS_SHADER_INDEX        32
#define SHAKE_SHADER_INDEX            33

/* 图像像素格式（与 Java RenderConstants.IMAGE_FORMAT_* 同源）。 */
#define IMAGE_FORMAT_RGBA             0x01
#define IMAGE_FORMAT_NV21             0x02
#define IMAGE_FORMAT_NV12             0x03
#define IMAGE_FORMAT_I420             0x04
#define IMAGE_FORMAT_RGB              0x05

/* 渲染后端类型（与 Java RenderConstants.RENDER_BACKEND_* 同源）。 */
#define RENDER_BACKEND_GLES           0
#define RENDER_BACKEND_VULKAN         1

/* 算法标识（与 Java RenderConstants.EXAMPLE_KEY_* 同源）。 */
#define ALGORITHM_CONVEYOR_BELT_ID    300
#define ALGORITHM_BLUE_LINE_ID        (300 + 1)

/* 跨层参数协议（与 Java RenderConstants 同源）。 */
#define PARAM_SET_SHADER_INDEX        201
#define PARAM_SET_ALGORITHM           202
#define PARAM_SET_EXAMPLE             PARAM_SET_ALGORITHM

/* 槽位数量与动画节奏。 */
#define SHADER_SLOT_COUNT             34
#define DEFAULT_SHADER_SLOT           23
/* 后端在找不到匹配滤镜时回退到的直通槽位（区别于 app 启动滤镜 DEFAULT_SHADER_SLOT）。 */
#define SHADER_INDEX_FALLBACK         0
#define MAX_FRAME_NUM                 30
#define SKIP_FRAME_NUM                5

#endif // OPENGLCAMERA2_CORE_CONFIGURE_H
