/** AlgorithmFactory.cpp —— 算法创建入口，避免渲染上下文依赖具体算法类。 */

#include "AlgorithmFactory.h"
#include "ConveyorBeltAlgorithm.h"
#include "BluelineChallengeAlgorithm.h"

std::unique_ptr<IFrameAlgorithm> AlgorithmFactory::Create(int algorithmId)
{
    switch (algorithmId)
    {
        case ALGORITHM_CONVEYOR_BELT:
            return std::unique_ptr<IFrameAlgorithm>(new ConveyorBeltAlgorithm());
        case ALGORITHM_BLUE_LINE_CHALLENGE:
            return std::unique_ptr<IFrameAlgorithm>(new BluelineChallengeAlgorithm());
        default:
            return nullptr;
    }
}
