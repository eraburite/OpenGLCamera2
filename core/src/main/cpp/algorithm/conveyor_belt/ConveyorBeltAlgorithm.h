/** ConveyorBeltAlgorithm.h —— 传送带算法：只产出 RGBA 帧，不含任何绘制代码。 */

#ifndef OPENGLCAMERA2_CORE_CONVEYOR_BELT_ALGORITHM_H
#define OPENGLCAMERA2_CORE_CONVEYOR_BELT_ALGORITHM_H

#include "AlgorithmBase.h"

class ConveyorBeltAlgorithm : public AlgorithmBase
{
public:
    NativeImage *Process() override;

protected:
    int BannerDivisor() const override { return 10; }
};

#endif // OPENGLCAMERA2_CORE_CONVEYOR_BELT_ALGORITHM_H
