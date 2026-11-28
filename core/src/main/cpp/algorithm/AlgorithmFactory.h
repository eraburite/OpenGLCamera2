/** AlgorithmFactory.h —— 根据算法标识创建帧算法（工厂模式）。 */

#ifndef OPENGLCAMERA2_CORE_ALGORITHM_FACTORY_H
#define OPENGLCAMERA2_CORE_ALGORITHM_FACTORY_H

#include <memory>
#include "IFrameAlgorithm.h"

class AlgorithmFactory
{
public:
    static std::unique_ptr<IFrameAlgorithm> Create(int algorithmId);
};

#endif // OPENGLCAMERA2_CORE_ALGORITHM_FACTORY_H
