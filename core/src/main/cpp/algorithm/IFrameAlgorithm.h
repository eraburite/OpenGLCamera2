/**
 * IFrameAlgorithm.h —— 后端无关的帧算法策略接口
 *
 * 算法只负责处理像素：输入相机帧（NativeImage），输出一张 RGBA NativeImage。
 * 纹理上传与绘制完全由 IRenderBackend 负责，因此同一份算法结果可以直接被
 * GLES、Vulkan 或其它后端复用。
 */
#ifndef OPENGLCAMERA2_CORE_IFRAME_ALGORITHM_H
#define OPENGLCAMERA2_CORE_IFRAME_ALGORITHM_H

#include "FrameTypes.h"
#include "ImageDef.h"

class IFrameAlgorithm
{
public:
    virtual ~IFrameAlgorithm() = default;

    /** 投递一帧相机输入（当前为 I420）。 */
    virtual void LoadImage(NativeImage *pImage) = 0;

    /**
     * 产出当前帧的 RGBA 结果。
     * 返回值由算法持有，在下一次 Process()/Destroy() 之前有效；调用方应立即
     * 拷贝到后端自有缓冲，不要长期持有该指针。
     */
    virtual NativeImage *Process() = 0;

    /** 显式释放算法持有的资源（析构函数也会调用，保证幂等）。 */
    virtual void Destroy() = 0;
};

#endif // OPENGLCAMERA2_CORE_IFRAME_ALGORITHM_H
