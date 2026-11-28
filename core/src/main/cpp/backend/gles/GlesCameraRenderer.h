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
#include "configure.h"
#include "ImageDef.h"
#include "SyncLock.h"
#include "IRenderBackend.h"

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
