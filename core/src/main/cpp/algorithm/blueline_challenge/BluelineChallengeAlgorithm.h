/** BluelineChallengeAlgorithm.h —— 蓝线挑战算法：RGBA 像素中直接绘制扫描线。 */

#ifndef OPENGLCAMERA2_CORE_BLUE_LINE_CHALLENGE_ALGORITHM_H
#define OPENGLCAMERA2_CORE_BLUE_LINE_CHALLENGE_ALGORITHM_H

#include "AlgorithmBase.h"

class BluelineChallengeAlgorithm : public AlgorithmBase
{
public:
    NativeImage *Process() override;

protected:
    int BannerDivisor() const override { return 5; }
};

#endif // OPENGLCAMERA2_CORE_BLUE_LINE_CHALLENGE_ALGORITHM_H
