/** ConveyorBeltAlgorithm.cpp —— 传送带像素搬移，输出一张完整 RGBA 图。 */

#include "ConveyorBeltAlgorithm.h"

NativeImage *ConveyorBeltAlgorithm::Process()
{
    std::lock_guard<std::mutex> lock(m_lock);
    if (m_outputImage.ppPlane[0] == nullptr || m_sourceImage.ppPlane[0] == nullptr)
    {
        return nullptr;
    }

    int width = m_outputImage.width;
    int height = m_outputImage.height;
    size_t frameBytes = static_cast<size_t>(width) * height * 4;

    // 上半部分直接复制，下半部分按横幅逐条上移并循环回填。
    memcpy(m_outputImage.ppPlane[0], m_sourceImage.ppPlane[0], frameBytes / 2);

    int bannerHeight = height / 2 / m_bannerNum;
    if (bannerHeight < 1) bannerHeight = 1;
    size_t bannerBytes = static_cast<size_t>(width) * bannerHeight * 4;
    uint8_t *pBannerStart = m_outputImage.ppPlane[0] + frameBytes / 2;

    for (int i = m_bannerNum - 1; i >= 1; --i)
    {
        memcpy(pBannerStart + i * bannerBytes,
               pBannerStart + (i - 1) * bannerBytes,
               bannerBytes);
    }
    memcpy(pBannerStart, pBannerStart - bannerBytes, bannerBytes);

    ++m_frameIndex;
    return &m_outputImage;
}
