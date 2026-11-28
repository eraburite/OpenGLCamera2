/** AlgorithmBase.cpp —— 共享的像素转换与缓冲生命周期，不触碰任何图形 API。 */

#include "AlgorithmBase.h"
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <LogUtil.h>

AlgorithmBase::~AlgorithmBase()
{
    Destroy();
}

void AlgorithmBase::LoadImage(NativeImage *pImage)
{
    if (pImage == nullptr || pImage->ppPlane[0] == nullptr || pImage->format != IMAGE_FORMAT_I420)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(m_lock);
    if (m_outputImage.ppPlane[0] == nullptr ||
        m_outputImage.width != pImage->width ||
        m_outputImage.height != pImage->height)
    {
        NativeImageUtil::FreeNativeImage(&m_outputImage);
        NativeImageUtil::FreeNativeImage(&m_sourceImage);
        std::memset(&m_outputImage, 0, sizeof(NativeImage));
        std::memset(&m_sourceImage, 0, sizeof(NativeImage));

        m_outputImage.width = m_sourceImage.width = pImage->width;
        m_outputImage.height = m_sourceImage.height = pImage->height;
        m_outputImage.format = m_sourceImage.format = IMAGE_FORMAT_RGBA;
        NativeImageUtil::AllocNativeImage(&m_outputImage);
        NativeImageUtil::AllocNativeImage(&m_sourceImage);

        int divisor = BannerDivisor();
        m_bannerNum = divisor > 0 ? pImage->height / divisor : 1;
        if (m_bannerNum < 1) m_bannerNum = 1;
    }

    cv::Mat i420(pImage->height * 3 / 2, pImage->width, CV_8UC1, pImage->ppPlane[0]);
    cv::Mat rgba(m_sourceImage.height, m_sourceImage.width, CV_8UC4, m_sourceImage.ppPlane[0]);
    cv::cvtColor(i420, rgba, CV_YUV2RGBA_I420);
}

void AlgorithmBase::Destroy()
{
    std::lock_guard<std::mutex> lock(m_lock);
    NativeImageUtil::FreeNativeImage(&m_outputImage);
    NativeImageUtil::FreeNativeImage(&m_sourceImage);
    std::memset(&m_outputImage, 0, sizeof(NativeImage));
    std::memset(&m_sourceImage, 0, sizeof(NativeImage));
    m_frameIndex = 0;
    m_bannerNum = 0;
}
