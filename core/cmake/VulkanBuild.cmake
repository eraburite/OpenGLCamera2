# VulkanBuild.cmake —— Vulkan 后端构建配置
#
# 参考 D:/Study/Git/render_demo/cmake 的 find_package(Vulkan) 与
# glslangValidator 生成 SPIR-V 思路。Android 构建优先使用 NDK 自带的
# Vulkan 头文件和 libvulkan.so；桌面构建才回退到 Vulkan SDK。
#
# 关闭方式：-DOPENGLCAMERA2_ENABLE_VULKAN_BACKEND=OFF

option(OPENGLCAMERA2_ENABLE_VULKAN_BACKEND
        "Build Vulkan backend with YUV/LUT filters and algorithm RGBA output" ON)

function(openglcamera2_configure_vulkan_backend TARGET)
    if(NOT OPENGLCAMERA2_ENABLE_VULKAN_BACKEND)
        message(STATUS "Vulkan backend disabled (Vulkan constructor will return an error).")
        return()
    endif()

    set(_vulkan_library "")
    if(ANDROID)
        # NDK sysroot 自带 libvulkan.so；直接交给链接器按当前 ABI/API 解析，
        # 避免 CMake 3.22 在不同 NDK 目录布局下 find_library 失败。
        set(_vulkan_library vulkan)
        message(STATUS "Vulkan backend: linking NDK -lvulkan")
    else()
        find_package(Vulkan QUIET)
        if(NOT Vulkan_FOUND)
            message(FATAL_ERROR
                    "OPENGLCAMERA2_ENABLE_VULKAN_BACKEND=ON but Vulkan SDK was not found.")
        endif()
        set(_vulkan_library ${Vulkan_LIBRARIES})
        target_include_directories(${TARGET} PRIVATE ${Vulkan_INCLUDE_DIRS})
        message(STATUS "Vulkan backend: linking SDK ${_vulkan_library}")
    endif()

    target_link_libraries(${TARGET} ${_vulkan_library})
    target_compile_definitions(${TARGET} PRIVATE OPENGLCAMERA2_ENABLE_VULKAN=1)
endfunction()

# 参考 render_demo/cmake/vulkan_shader_compiler.cmake：
# 如需重新生成 backend/vulkan/shaders/VulkanShaders.h，可将 .vert/.frag
# 经 glslangValidator 转为 SPIR-V 后再转成 uint32_t 数组。仓库已内置生成结果，
# 因此常规构建不依赖 glslangValidator。
function(openglcamera2_compile_vulkan_shader SHADER_FILE OUTPUT_SPV)
    find_program(GLSLANG_VALIDATOR_PATH NAMES glslangValidator)
    if(GLSLANG_VALIDATOR_PATH STREQUAL "GLSLANG_VALIDATOR_PATH-NOTFOUND")
        message(FATAL_ERROR "glslangValidator not found; cannot compile ${SHADER_FILE}.")
        return()
    endif()

    set(_shader_in "${CMAKE_CURRENT_SOURCE_DIR}/${SHADER_FILE}")
    set(_spv_out "${CMAKE_CURRENT_BINARY_DIR}/${OUTPUT_SPV}")
    get_filename_component(_spv_dir "${_spv_out}" DIRECTORY)
    file(MAKE_DIRECTORY "${_spv_dir}")

    add_custom_command(
            OUTPUT "${_spv_out}"
            COMMAND "${GLSLANG_VALIDATOR_PATH}" -V "${_shader_in}" -o "${_spv_out}"
            DEPENDS "${_shader_in}"
            COMMENT "Compiling Vulkan shader ${SHADER_FILE} to SPIR-V"
            VERBATIM
    )
endfunction()
