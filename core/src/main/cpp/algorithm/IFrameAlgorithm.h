/**
 * IFrameAlgorithm.h —— 帧算法策略接口
 *
 * 算法从示例目录独立出来，作为可由后端调度的数据处理策略。当前实现仍使用
 * GLES 绘制（GlAlgorithmBase），后续可替换为纯计算 + 后端纹理上传的实现。
 */
#ifndef OPENGLCAMERA2_CORE_IFRAME_ALGORITHM_H
#define OPENGLCAMERA2_CORE_IFRAME_ALGORITHM_H

#include "FrameTypes.h"
#include "ImageDef.h"

class IFrameAlgorithm
{
public:
    virtual ~IFrameAlgorithm() = default;

    virtual void LoadImage(NativeImage *pImage) = 0;
    virtual void LoadMultiImageWithIndex(int index, NativeImage *pImage) = 0;
    virtual void SetTransformMatrix(TransformMatrix &transformMatrix) = 0;

    virtual void Init() = 0;
    virtual void Draw(int width, int height) = 0;
    virtual void Destroy() = 0;
};

#endif // OPENGLCAMERA2_CORE_IFRAME_ALGORITHM_H
