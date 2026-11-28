# For more information about using CMake with Android Studio, read the
# documentation: https://d.android.com/studio/projects/add-native-code.html

cmake_minimum_required(VERSION 3.4.1)

# The bundled libopencv_java3.so was built with an old NDK and emits linker
# warnings about local symbols in the global symbol table. AGP 8.x passes
# -Wl,--fatal-warnings by default; relax it so the legacy prebuilt can link.
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,--no-fatal-warnings")

# =====================================================================
# SWIG code generation
# =====================================================================
# The JNI layer is generated from swig/GLESRender.i (see that file for the
# format notes on the original broken reference).  SWIG 4.2.0 is bundled in
# the project's tools/swig directory so the build is self-contained.
#
# Generation runs at CONFIGURE time (not build time) because the generated
# .java sources must exist before Gradle's compileDebugJavaWithJavac runs.
# =====================================================================
set(SWIG_TOOL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../tools/swig")
set(SWIG_EXECUTABLE "${SWIG_TOOL_ROOT}/bin/swig.exe")
set(SWIG_LIB_DIR    "${SWIG_TOOL_ROOT}/Lib")

set(SWIG_IFACE      "${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/swig/GLESRender.i")
set(SWIG_INC_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/src/main/cpp/swig")
# NOTE: the physical directory is com/whiteraburt/camera2/render while the
# package declaration is com.byteflow.openglcamera2.render (upstream legacy);
# javac honours the declaration, so we emit into the existing source folder.
set(SWIG_JAVA_OUT   "${CMAKE_CURRENT_SOURCE_DIR}/src/main/java/com/whiteraburt/camera2/render")
set(SWIG_WRAP_CPP   "${CMAKE_CURRENT_BINARY_DIR}/GLESRender_wrap.cxx")

if(NOT EXISTS "${SWIG_EXECUTABLE}")
    message(FATAL_ERROR "Bundled SWIG not found: ${SWIG_EXECUTABLE}")
endif()

file(MAKE_DIRECTORY "${SWIG_JAVA_OUT}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "SWIG_LIB=${SWIG_LIB_DIR}"
            "${SWIG_EXECUTABLE}"
            -java -c++
            -package com.byteflow.openglcamera2.render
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

set_source_files_properties("${SWIG_WRAP_CPP}" PROPERTIES GENERATED TRUE)

# =====================================================================
# Native library
# =====================================================================
include_directories(
        src/main/cpp/util
        src/main/cpp/render
        src/main/cpp/glm
        src/main/cpp/context
        src/main/cpp/example
        src/main/cpp/swig
        src/main/cpp/thirdparty
)

add_library(
        byteflow_render
        SHARED
        "${SWIG_WRAP_CPP}"                        # SWIG-generated JNI bridge
        src/main/cpp/swig/GLESRender.cpp          # jlong-handle facade
        src/main/cpp/render/GLByteFlowRender.cpp
        src/main/cpp/render/GLUtils.cpp
        src/main/cpp/context/RenderContext.cpp
        src/main/cpp/example/ConveyorBeltExample_1.cpp
        src/main/cpp/example/BluelineChallengeExample.cpp
)

find_library(
        log-lib
        log
)

add_library(opencv_java3 SHARED IMPORTED)
set_target_properties(opencv_java3 PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/src/main/jniLibs/${ANDROID_ABI}/libopencv_java3.so)

target_link_libraries(
        byteflow_render
        ${log-lib}
        GLESv3
        android
        opencv_java3
)
