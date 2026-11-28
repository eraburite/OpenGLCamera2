/**
 * GlesCameraRenderer.h —— OpenGL ES 2.0 相机滤镜渲染实现
 *
 * 负责 Y/U/V 纹理上传、Program 切换和 uniform 动画；纹理/Program 等辅助
 * 操作只在类内部使用，不再暴露给渲染上下文。
 */
#ifndef OPENGLCAMERA2_CORE_GLES_CAMERA_RENDERER_H
#define OPENGLCAMERA2_CORE_GLES_CAMERA_RENDERER_H

#include <detail/type_mat.hpp>
#include <detail/type_mat4x4.hpp>
#include <GLES3/gl3.h>
#include "ImageDef.h"
#include "SyncLock.h"
#include "IRenderBackend.h"

/* 需要特殊处理的着色器槽位（与 RenderConstants.java 保持同步）。 */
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

#define MAX_FRAME_NUM  30
#define SKIP_FRAME_NUM 5

class GlesCameraRenderer : public IRenderBackend
{
public:
    GlesCameraRenderer();
    ~GlesCameraRenderer() override;

    int  Init(int initType) override;
    int  UnInit() override;

    void SetNativeWindow(void *pWindow) override;
    void OnSurfaceDestroyed() override;

    void UpdateFrame(NativeImage *pImage) override;
    void LoadLut(int index, NativeImage *pImage) override;
    void SetAlgorithmMode(bool enabled) override;
    void UpdateAlgorithmImage(NativeImage *pImage) override;
    void LoadShader(int shaderIndex, char *pShaderStr, int strLen) override;
    void SetTransform(float translateX, float translateY, float scaleX, float scaleY,
                      int degree, int mirror) override;

    void SetShaderIndex(int shaderIndex) override;
    int  GetShaderIndex() override;

    void OnSurfaceCreated() override;
    void OnSurfaceChanged(int width, int height) override;
    void OnDrawFrame() override;

private:
    bool CreateTextures();
    bool UpdateTextures();
    bool DeleteTextures();

    GLuint CreateProgram(const char *pVertexShaderSource, const char *pFragShaderSource);
    void   UpdateMVPMatrix(glm::mat4 &mat4Matrix, TransformMatrix &transformMatrix);
    float  GetFrameProgress();
    void   SetShaderProgramDynamicAttrib(int shaderIndex);
    GLuint UseProgram();
    void   DrawAlgorithmFrame();
    const char *CurrentFragmentShader();

    glm::mat4 m_MVPMatrix;

    GLuint m_YTextureId;
    GLuint m_UTextureId;
    GLuint m_VTextureId;
    GLuint m_ExtRgbaTextureId;   // LUT / ASCII 扩展纹理（unit 3）
    GLuint m_AlgorithmTextureId; // 算法 RGBA 输出纹理（unit 4）

    GLuint m_Program;
    GLuint m_VertexShader;
    GLuint m_FragShader;

    GLuint m_VertexCoorHandle;
    GLuint m_TextureCoorHandle;

    GLint m_YTextureHandle;
    GLint m_UTextureHandle;
    GLint m_VTextureHandle;
    GLint m_LutTextureHandle;
    GLint m_AlgorithmTextureHandle;

    GLint m_ColorDriftHandle;
    GLint m_ScanLineJitterHandle;

    GLint m_TextureSizeHandle;
    GLint m_OffsetHandle;
    GLint m_TimeHandle;
    GLint m_MVPHandle;

    int m_ShaderIndex;
    volatile bool m_IsShaderChanged;

    int m_PeriodicFrameIndex;
    int m_FrameIndex;
    NativeImage m_ExtRgbaImage;
    NativeImage m_AlgorithmImage;
    SyncLock m_SynLock;

    volatile bool m_IsUpdateExtTexture;
    volatile bool m_IsAlgorithmTextureDirty;
    volatile bool m_AlgorithmMode;

    char *m_pFragShaderBuf;
    SyncLock m_ShaderBufLock;
};

#endif // OPENGLCAMERA2_CORE_GLES_CAMERA_RENDERER_H
