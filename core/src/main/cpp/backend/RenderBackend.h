/** RenderBackend.h —— 渲染后端类型与工厂声明。 */

#ifndef OPENGLCAMERA2_CORE_RENDER_BACKEND_H
#define OPENGLCAMERA2_CORE_RENDER_BACKEND_H

#include <memory>
#include "IRenderBackend.h"
#include "FrameTypes.h"

enum class RenderBackendType {
    Gles = RENDER_BACKEND_GLES,
    Vulkan = RENDER_BACKEND_VULKAN
};

class RenderBackendFactory
{
public:
    /* renderType 使用 int 以保持 SWIG 门面签名稳定。 */
    static std::unique_ptr<IRenderBackend> Create(int renderType);
    static std::unique_ptr<IRenderBackend> Create(RenderBackendType type);
};

#endif // OPENGLCAMERA2_CORE_RENDER_BACKEND_H
