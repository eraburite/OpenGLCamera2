# VulkanBuild.cmake —— Vulkan 后端的可选构建配置
#
# 参考 D:/Study/Git/render_demo/cmake 的 find_package(Vulkan) 与
# glslangValidator 生成 SPIR-V 思路，但默认关闭，避免影响当前 GLES 构建。
# 后期启用：
#   -DOPENGLCAMERA2_ENABLE_VULKAN_BACKEND=ON
# 并在 backend/vulkan/VulkanRenderBackend.cpp 中实现 IRenderBackend。

option(OPENGLCAMERA2_ENABLE_VULKAN_BACKEND
        "Enable Vulkan backend headers and libraries for :core" OFF)

function(openglcamera2_configure_vulkan_backend TARGET)
    if(NOT OPENGLCAMERA2_ENABLE_VULKAN_BACKEND)
        message(STATUS "Vulkan backend disabled (GLES remains the default).")
        return()
    endif()

    find_package(Vulkan QUIET)
    if(NOT Vulkan_FOUND)
        message(FATAL_ERROR
                "OPENGLCAMERA2_ENABLE_VULKAN_BACKEND=ON but Vulkan SDK was not found. "
                "Install Vulkan SDK / NDK Vulkan headers or disable the option.")
    endif()

    message(STATUS "Vulkan found: ${Vulkan_LIBRARIES}")
    target_include_directories(${TARGET} PRIVATE ${Vulkan_INCLUDE_DIRS})
    target_link_libraries(${TARGET} ${Vulkan_LIBRARIES})
    target_compile_definitions(${TARGET} PRIVATE OPENGLCAMERA2_ENABLE_VULKAN=1)
endfunction()

# 参考 render_demo/cmake/vulkan_shader_compiler.cmake：
# 将 GLSL 编译成 SPIR-V。shader 接入 Vulkan 后端后可直接调用该函数。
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
