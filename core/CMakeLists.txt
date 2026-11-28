# :core 原生渲染库（libopenglcamera2_render.so）
#
# 渲染后端按 GLES / Vulkan 分目录组织，统一通过 IRenderBackend 接入。
# 默认 GLES 可用，Vulkan 后端默认参与链接；依赖由 cmake/VulkanBuild.cmake 配置。
# CMake 配置阶段调用 SWIG 生成 JNI 桥接和 Java API，Gradle 同轮编译 Java。

cmake_minimum_required(VERSION 3.4.1)
project(openglcamera2_core CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# =====================================================================
# 协议常量的唯一真相源
# ---------------------------------------------------------------------
# 内置滤镜槽位 / 动画节奏 / 跨层协议值只在此处定义一次，由 configure_file
# 同时生成 C++ 的 configure.h 与 Java 的 RenderConstants.java，GLES / Vulkan
# 后端和上层 app 均消费生成结果，不再各自硬编码。
# =====================================================================
set(OC2_FORMAT_RGBA       0x01)
set(OC2_FORMAT_NV21       0x02)
set(OC2_FORMAT_NV12       0x03)
set(OC2_FORMAT_I420       0x04)
set(OC2_FORMAT_RGB        0x05)
set(OC2_BACKEND_GLES      0)
set(OC2_BACKEND_VULKAN    1)
set(OC2_PARAM_SET_SHADER_INDEX 201)
set(OC2_PARAM_SET_EXAMPLE      202)
set(OC2_EXAMPLE_TYPE      300)

# 内置着色器槽位
set(OC2_SHADER_SPLIT_SCREEN   13)
set(OC2_SHADER_COLOR_SHIFT    14)
set(OC2_SHADER_ANTI_WHITE     15)
set(OC2_SHADER_SCALE_CIRCLE   16)
set(OC2_SHADER_ROTATE_CIRCLE  17)
set(OC2_SHADER_DYNAMIC_GLITCH 18)
set(OC2_SHADER_LUT_A          19)
set(OC2_SHADER_LUT_B          20)
set(OC2_SHADER_LUT_C          21)
set(OC2_SHADER_LUT_D          22)
set(OC2_SHADER_DOUYIN         23)
set(OC2_SHADER_GHOST          26)
set(OC2_SHADER_ASCII          29)
set(OC2_SHADER_MATTE_BLUR     30)
set(OC2_SHADER_POLAR_MOSAIC   31)
set(OC2_SHADER_FIREWORKS      32)
set(OC2_SHADER_SHAKE          33)
set(OC2_SHADER_SLOT_COUNT     34)
set(OC2_SHADER_DEFAULT        23)
set(OC2_SHADER_FALLBACK       0)
set(OC2_MAX_FRAME_NUM         30)
set(OC2_SKIP_FRAME_NUM        5)

# 生成文件与 SWIG 桥接保持同一策略：输出到源码树并纳入版本控制作为快照。
# configure 期自动刷新，clean 不会删除；与 SWIG 生成 Java/native wrapper 的可靠性一致。
configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/configure.h.in"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/common/configure.h"
        @ONLY)
configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/RenderConstants.java.in"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/main/java/com/openglcamera2/core/render/RenderConstants.java"
        @ONLY)

# 预编译 OpenCV .so 由旧 NDK 构建，会产生 local symbol 链接警告；
# AGP 8.x 默认把警告视为错误，这里显式放宽以保证可链接。
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,--no-fatal-warnings")

# =====================================================================
# SWIG：配置期生成 JNI wrapper 与 Java 代理
# =====================================================================
set(SWIG_TOOL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../tools/swig")
set(SWIG_EXECUTABLE "${SWIG_TOOL_ROOT}/bin/swig.exe")
set(SWIG_LIB_DIR    "${SWIG_TOOL_ROOT}/Lib")

set(SWIG_IFACE      "${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/api/CameraRenderer.i")
set(SWIG_INC_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/api")
set(SWIG_JAVA_OUT   "${CMAKE_CURRENT_SOURCE_DIR}/src/main/java/com/openglcamera2/core/render")
# 生成到源码树而非 build 目录：clean 不会删掉 wrapper，避免重新配置被跳过时缺失。
set(SWIG_GEN_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/.cxx/swig_gen")
set(SWIG_WRAP_CPP   "${SWIG_GEN_DIR}/CameraRenderer_wrap.cxx")

if(NOT EXISTS "${SWIG_EXECUTABLE}")
    message(FATAL_ERROR "Bundled SWIG not found: ${SWIG_EXECUTABLE}")
endif()

# 接口文件变化时强制重新 configure，使其余构建路径也能重新生成 wrapper。
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SWIG_IFACE}")
file(MAKE_DIRECTORY "${SWIG_JAVA_OUT}")
file(MAKE_DIRECTORY "${SWIG_GEN_DIR}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "SWIG_LIB=${SWIG_LIB_DIR}"
            "${SWIG_EXECUTABLE}"
            -java -c++
            -package com.openglcamera2.core.render
            -I"${SWIG_INC_DIR}"
            -o "${SWIG_WRAP_CPP}"
            -outdir "${SWIG_JAVA_OUT}"
            "${SWIG_IFACE}"
    RESULT_VARIABLE SWIG_RESULT
    OUTPUT_VARIABLE SWIG_STDOUT
    ERROR_VARIABLE  SWIG_STDERR
)

if(NOT SWIG_RESULT EQUAL 0)
    message(FATAL_ERROR "SWIG generation failed (${SWIG_RESULT}):\n${SWIG_STDOUT}\n${SWIG_STDERR}")
endif()
if(NOT SWIG_STDERR STREQUAL "")
    message(STATUS "SWIG warnings: ${SWIG_STDERR}")
endif()

# 由构建系统保证 wrapper 存在：即使 configure 期未产出，也可在 build 期补齐。
add_custom_command(
    OUTPUT "${SWIG_WRAP_CPP}"
    COMMAND "${CMAKE_COMMAND}" -E env "SWIG_LIB=${SWIG_LIB_DIR}"
            "${SWIG_EXECUTABLE}"
            -java -c++
            -package com.openglcamera2.core.render
            -I"${SWIG_INC_DIR}"
            -o "${SWIG_WRAP_CPP}"
            -outdir "${SWIG_JAVA_OUT}"
            "${SWIG_IFACE}"
    DEPENDS "${SWIG_IFACE}"
    COMMENT "Generating SWIG JNI wrapper and Java proxies"
    VERBATIM
)
set_source_files_properties("${SWIG_WRAP_CPP}" PROPERTIES GENERATED TRUE)

# =====================================================================
# Native library
# =====================================================================
# 三方头文件隔离在 cpp/thirdparty；预编译 OpenCV .so 放 jniLibs，随 AAR 分发。
include_directories(
        src/main/cpp/api
        src/main/cpp/backend
        src/main/cpp/backend/gles
        src/main/cpp/backend/vulkan
        src/main/cpp/backend/vulkan/shaders
        src/main/cpp/algorithm
        src/main/cpp/algorithm/conveyor_belt
        src/main/cpp/algorithm/blueline_challenge
        src/main/cpp/common
        src/main/cpp/context
        src/main/cpp/util
        src/main/cpp/thirdparty/glm
        src/main/cpp/thirdparty
)

add_library(
        openglcamera2_render
        SHARED
        "${SWIG_WRAP_CPP}"                                  # SWIG 生成的 JNI 桥接
        src/main/cpp/api/CameraRenderer.cpp                 # RAII 门面
        src/main/cpp/backend/RenderBackendFactory.cpp       # 后端工厂
        src/main/cpp/backend/gles/GlesCameraRenderer.cpp    # GLES 后端
        src/main/cpp/backend/gles/GLUtils.cpp
        src/main/cpp/backend/vulkan/VulkanRenderBackend.cpp # Vulkan 后端（YUV/LUT 滤镜 + RGBA 直绘）
        src/main/cpp/context/CameraRenderContext.cpp        # 渲染编排上下文
        src/main/cpp/algorithm/AlgorithmFactory.cpp         # 算法工厂
        src/main/cpp/algorithm/AlgorithmBase.cpp            # 算法公共像素处理（无 GL 依赖）
        src/main/cpp/algorithm/conveyor_belt/ConveyorBeltAlgorithm.cpp
        src/main/cpp/algorithm/blueline_challenge/BluelineChallengeAlgorithm.cpp
)

find_library(log-lib log)

add_library(opencv_java3 SHARED IMPORTED)
set_target_properties(opencv_java3 PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/src/main/jniLibs/${ANDROID_ABI}/libopencv_java3.so)

target_link_libraries(
        openglcamera2_render
        ${log-lib}
        GLESv3
        android
        opencv_java3
)

# =====================================================================
# Vulkan 可选接入（参考 render_demo/cmake）
# =====================================================================
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(VulkanBuild)
openglcamera2_configure_vulkan_backend(openglcamera2_render)
