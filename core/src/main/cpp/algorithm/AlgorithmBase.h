/** AlgorithmBase.h —— 算法公共基类：I420 → RGBA 转换与输出缓冲管理（无图形 API 依赖）。 */

#ifndef OPENGLCAMERA2_CORE_ALGORITHM_BASE_H
#define OPENGLCAMERA2_CORE_ALGORITHM_BASE_H

#include <mutex>
#include "IFrameAlgorithm.h"

class AlgorithmBase : public IFrameAlgorithm
{
public:
    ~AlgorithmBase() override;

    void LoadImage(NativeImage *pImage) override;
    void Destroy() override;

protected:
    /** 分条高度 = 图像高度 / 该除数；由具体算法给出。 */
    virtual int BannerDivisor() const = 0;

    std::mutex m_lock;
    NativeImage m_outputImage;  // RGBA 输出，交给后端上传
    NativeImage m_sourceImage;  // OpenCV 转换后的 RGBA 源
    int m_frameIndex = 0;
    int m_bannerNum = 0;
};

#endif // OPENGLCAMERA2_CORE_ALGORITHM_BASE_H
