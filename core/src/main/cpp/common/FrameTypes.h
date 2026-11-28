/**
 * FrameTypes.h —— 渲染层共享的数据结构与标识
 *
 * 这里只放与图形 API 无关的帧结构、变换矩阵和算法标识，供 GLES/Vulkan
 * 后端以及算法策略层共同使用。
 */
#ifndef OPENGLCAMERA2_CORE_FRAME_TYPES_H
#define OPENGLCAMERA2_CORE_FRAME_TYPES_H

#include <stdint.h>
#include <stdlib.h>
#include <cstring>

#define RENDER_OK     0
#define RENDER_ERROR -1

/* 后端类型：数值与 Java 侧 RenderConstants 中的语义保持一致。 */
#define RENDER_BACKEND_GLES    0
#define RENDER_BACKEND_VULKAN  1

/* 算法标识：数值与 Java 侧 EXAMPLE_KEY_* 常量保持一致。 */
enum FrameAlgorithmId {
    ALGORITHM_CONVEYOR_BELT       = 300,
    ALGORITHM_BLUE_LINE_CHALLENGE = 301
};

// for YUV420p_I420
struct I420Frame
{
    size_t width;
    size_t height;
    size_t yPitch;
    size_t uPitch;
    size_t vPitch;
    uint8_t *pYPlane;
    uint8_t *pUPlane;
    uint8_t *pVPlane;

    I420Frame()
    {
        width = 0;
        height = 0;
        yPitch = 0;
        uPitch = 0;
        vPitch = 0;

        pYPlane = NULL;
        pUPlane = NULL;
        pVPlane = NULL;
    }
};

struct TransformMatrix
{
    int degree;
    int mirror;
    float translateX;
    float translateY;
    float scaleX;
    float scaleY;

    TransformMatrix():
            translateX(0),
            translateY(0),
            scaleX(1.0),
            scaleY(1.0),
            degree(0),
            mirror(0)
    {

    }

    void Reset()
    {
        translateX = 0;
        translateY = 0;
        scaleX = 1.0;
        scaleY = 1.0;
        degree = 0;
        mirror = 0;
    }
};

class I420FrameUtil
{
public:
    static void AllocFrame(I420Frame *pFrame)
    {
        if (pFrame != NULL)
        {
            if (pFrame->yPitch == 0 || pFrame->uPitch == 0 || pFrame->vPitch == 0)
            {
                pFrame->yPitch = pFrame->width;
                pFrame->uPitch = pFrame->width / 2;
                pFrame->vPitch = pFrame->width / 2;
            }

            size_t mem_size = static_cast<size_t>(pFrame->yPitch * pFrame->height +
                                                  pFrame->uPitch * (pFrame->height >> 1) +
                                                  pFrame->vPitch * (pFrame->height >> 1));
            pFrame->pYPlane = static_cast<uint8_t *>(malloc(mem_size));
            pFrame->pUPlane = pFrame->pYPlane + pFrame->yPitch * pFrame->height;
            pFrame->pVPlane = pFrame->pUPlane + pFrame->uPitch * (pFrame->height >> 1);
        }
    }

    static void FreeFrame(I420Frame *pFrame)
    {
        if (pFrame != NULL && pFrame->pYPlane != NULL)
        {
            free(pFrame->pYPlane);
            pFrame->pYPlane = NULL;
        }
    }

    static bool CopyFrame(I420Frame *pSrcFrame, I420Frame *pDstFrame)
    {
        if (pSrcFrame == NULL || pSrcFrame->pYPlane == NULL || pDstFrame == NULL ||
            pDstFrame->pYPlane == NULL)
        {
            return false;
        }

        size_t ySize = pSrcFrame->yPitch * pSrcFrame->height;
        size_t uSize = pSrcFrame->uPitch * (pSrcFrame->height >> 1);
        size_t vSize = pSrcFrame->vPitch * (pSrcFrame->height >> 1);
        if (pSrcFrame->width == pSrcFrame->yPitch)
        {
            memcpy(pDstFrame->pYPlane, pSrcFrame->pYPlane, ySize);
        }
        else
        {
            uint8_t *pSrcY = pSrcFrame->pYPlane;
            uint8_t *pDstY = pDstFrame->pYPlane;
            for (int i = 0; i < pSrcFrame->height; ++i)
            {
                memcpy(pDstY, pSrcY, pDstFrame->width);
                pSrcY += pSrcFrame->yPitch;
                pDstY += pDstFrame->width;
            }
        }

        if (pSrcFrame->width / 2 == pSrcFrame->uPitch)
        {
            memcpy(pDstFrame->pUPlane, pSrcFrame->pUPlane, uSize);
        }
        else
        {
            uint8_t *pSrcU = pSrcFrame->pUPlane;
            uint8_t *pDstU = pDstFrame->pUPlane;
            for (int i = 0; i < pSrcFrame->height / 2; ++i)
            {
                memcpy(pDstU, pSrcU, pDstFrame->width / 2);
                pSrcU += pSrcFrame->uPitch;
                pDstU += pDstFrame->width / 2;
            }
        }

        if (pSrcFrame->width / 2 == pSrcFrame->vPitch)
        {
            memcpy(pDstFrame->pVPlane, pSrcFrame->pVPlane, vSize);
        }
        else
        {
            uint8_t *pSrcV = pSrcFrame->pVPlane;
            uint8_t *pDstV = pDstFrame->pVPlane;
            for (int i = 0; i < pSrcFrame->height / 2; ++i)
            {
                memcpy(pDstV, pSrcV, pDstFrame->width / 2);
                pSrcV += pSrcFrame->vPitch;
                pDstV += pDstFrame->width / 2;
            }
        }

        return true;
    }
};

#endif // OPENGLCAMERA2_CORE_FRAME_TYPES_H
