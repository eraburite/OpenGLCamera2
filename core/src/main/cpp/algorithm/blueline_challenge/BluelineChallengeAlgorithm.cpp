/** BluelineChallengeAlgorithm.cpp —— 渐进揭示 + 扫描线，全部在 RGBA 像素中完成。 */

#include <cmath>
#include "BluelineChallengeAlgorithm.h"

namespace {
// 与原 GLSL 片元着色器保持一致：扫描线半宽 0.004（UV 空间）。
constexpr float kScanLineHalfWidth = 0.004f;
constexpr int kBannerHeightPx = 5;
}

NativeImage *BluelineChallengeAlgorithm::Process()
{
    std::lock_guard<std::mutex> lock(m_lock);
    if (m_outputImage.ppPlane[0] == nullptr || m_sourceImage.ppPlane[0] == nullptr)
    {
        return nullptr;
    }

    int width = m_outputImage.width;
    int height = m_outputImage.height;

    m_frameIndex %= m_bannerNum;
    float offset = m_frameIndex * 1.0f / m_bannerNum;
    int pixelOffset = (m_bannerNum - m_frameIndex) * kBannerHeightPx;
    if (pixelOffset > height) pixelOffset = height;

    // 只刷新已揭示区域，未揭示区域沿用上一帧像素（与原实现一致）。
    memcpy(m_outputImage.ppPlane[0], m_sourceImage.ppPlane[0],
           static_cast<size_t>(width) * pixelOffset * 4);

    // 原片元着色器中的蓝色扫描线烘焙进像素，后端只需上传一张普通 RGBA 纹理。
    float lineY = 1.0f - offset;
    int denom = height > 1 ? height - 1 : 1;
    for (int row = 0; row < height; ++row)
    {
        float v = static_cast<float>(row) / denom;
        float distance = std::fabs(v - lineY);
        if (distance > kScanLineHalfWidth) continue;

        float weight = distance / kScanLineHalfWidth;
        auto white = static_cast<uint8_t>(255 * (1.0f - weight));
        uint8_t *pPixel = m_outputImage.ppPlane[0] + static_cast<size_t>(row) * width * 4;
        for (int col = 0; col < width; ++col)
        {
            pPixel[0] = white;
            pPixel[1] = white;
            pPixel[2] = 255;
            pPixel[3] = 255;
            pPixel += 4;
        }
    }

    ++m_frameIndex;
    return &m_outputImage;
}
