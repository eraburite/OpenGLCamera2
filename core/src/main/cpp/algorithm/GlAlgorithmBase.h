/** GlAlgorithmBase.h —— 当前基于 GLES 绘制的算法基类（过渡实现）。 */

#ifndef OPENGLCAMERA2_CORE_GL_ALGORITHM_BASE_H
#define OPENGLCAMERA2_CORE_GL_ALGORITHM_BASE_H

#include <cstdint>
#include <GLES3/gl3.h>
#include <ImageDef.h>
#include "IFrameAlgorithm.h"
#include "thread"

// 统一 PI 定义，避免与 GLUtils.h 重复定义。
#ifndef MATH_PI
#define MATH_PI 3.1415926535897932384626433832802
#endif

#define DEFAULT_OGL_ASSETS_DIR "/sdcard/Android/data/com.openglcamera2.app/files/Download"

using namespace std;

class GlAlgorithmBase : public IFrameAlgorithm
{
public:
    GlAlgorithmBase()
        : m_VertexShader(0),
          m_FragmentShader(0),
          m_ProgramObj(0),
          m_SurfaceWidth(0),
          m_SurfaceHeight(0)
    {
    }

    ~GlAlgorithmBase() override = default;

    void LoadImage(NativeImage *pImage) override
    {
        (void) pImage;
    }

    void LoadMultiImageWithIndex(int index, NativeImage *pImage) override
    {
        (void) index;
        (void) pImage;
    }

    void SetTransformMatrix(TransformMatrix &transformMatrix) override
    {
        m_TransformMatrix = transformMatrix;
    }

protected:
    GLuint m_VertexShader;
    GLuint m_FragmentShader;
    GLuint m_ProgramObj;
    mutex m_Lock;
    int m_SurfaceWidth;
    int m_SurfaceHeight;
    TransformMatrix m_TransformMatrix;
};

#endif // OPENGLCAMERA2_CORE_GL_ALGORITHM_BASE_H
