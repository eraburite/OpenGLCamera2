#!/usr/bin/env python3
"""把 core 的 GLSL ES 滤镜预编译成 Vulkan SPIR-V，并生成内嵌头文件。

常规 Android 构建不依赖 glslangValidator；资源着色器变化后手动运行：
    python tools/generate_vulkan_shaders.py --glslang <glslangValidator 路径>
"""

import argparse
import pathlib
import re
import shutil
import struct
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SHADER_DIR = ROOT / "core" / "src" / "main" / "assets" / "shaders"
OUTPUT = ROOT / "core" / "src" / "main" / "cpp" / "backend" / "vulkan" / "shaders" / "VulkanShaders.h"
VERTEX_SOURCE = ROOT / "core" / "src" / "main" / "cpp" / "backend" / "vulkan" / "shaders" / "rgb.vert"

FRAGMENT_PRELUDE = """#version 450
layout(location = 0) in vec2 v_texcoord;
layout(location = 0) out vec4 fragColor;
layout(set = 0, binding = 0) uniform sampler2D s_textureY;
layout(set = 0, binding = 1) uniform sampler2D s_textureU;
layout(set = 0, binding = 2) uniform sampler2D s_textureV;
layout(set = 0, binding = 3) uniform sampler2D s_LutTexture;
layout(set = 0, binding = 4) uniform sampler2D s_algorithmTexture;
layout(std140, set = 0, binding = 5) uniform FragmentUniforms {
    vec2 texSize;
    float u_offset;
    float u_time;
    vec2 u_ScanLineJitter;
    float u_ColorDrift;
    float pad0;
    vec2 asciiTexSize;
    float blurSamplerScale;
    float factor;
    vec2 center;
    vec2 pixelSize;
    int samplerRadius;
    int front;
    vec2 pad1;
};
"""

ALGORITHM_FRAGMENT = """#version 100
precision highp float;
varying vec2 v_texcoord;
uniform sampler2D s_algorithmTexture;
uniform vec2 texSize;
void main() {
    gl_FragColor = texture2D(s_algorithmTexture, v_texcoord);
}
"""


def convert_fragment_source(source: str) -> str:
    source = re.sub(r"^\s*#version\s+.*$", "", source, flags=re.MULTILINE)
    source = re.sub(r"^\s*precision\s+(?:lowp|mediump|highp)\s+\w+\s*;", "", source, flags=re.MULTILINE)
    source = re.sub(
        r"^\s*uniform\s+(?:lowp|mediump|highp)?\s*sampler2D\s+\w+\s*;",
        "",
        source,
        flags=re.MULTILINE,
    )
    source = re.sub(
        r"^\s*uniform\s+(?:float|vec2|vec3|vec4|int|bool)\s+\w+\s*;",
        "",
        source,
        flags=re.MULTILINE,
    )
    source = re.sub(r"^\s*varying\s+vec2\s+v_texcoord\s*;", "", source, flags=re.MULTILINE)
    source = re.sub(r"\bsampler\b", "samplerValue", source)
    source = source.replace("texture2D", "texture")
    source = source.replace("gl_FragColor", "fragColor")
    source = source.replace("s_textureMapping", "s_LutTexture")
    return FRAGMENT_PRELUDE + "\n" + source


def compile_spirv(glslang: str, source: str, stage: str, name: str, workdir: pathlib.Path) -> bytes:
    source_path = workdir / f"{name}.{stage}"
    spv_path = workdir / f"{name}.spv"
    source_path.write_text(source, encoding="utf-8")
    command = [glslang, "-V", "-S", stage, "--target-env", "vulkan1.0", str(source_path), "-o", str(spv_path)]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"glslangValidator failed for {name}:\n{result.stdout}\n{result.stderr}")
    return spv_path.read_bytes()


def emit_array(lines: list, name: str, data: bytes) -> None:
    if len(data) % 4 != 0:
        raise RuntimeError(f"{name}: SPIR-V size is not aligned to 4 bytes")
    words = struct.unpack(f"<{len(data) // 4}I", data)
    lines.append(f"static const uint32_t {name}[] = {{")
    for offset in range(0, len(words), 8):
        values = ", ".join(f"0x{word:08x}" for word in words[offset:offset + 8])
        lines.append(f"    {values},")
    lines.append("};")
    lines.append(f"static const uint32_t {name}Count = {len(words)};")
    lines.append("")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--glslang", default="glslangValidator", help="glslangValidator executable")
    args = parser.parse_args()

    glslang = shutil.which(args.glslang) or args.glslang
    shader_files = sorted(
        SHADER_DIR.glob("fshader_*.glsl"),
        key=lambda path: int(path.stem.split("_")[1]),
    )
    if not shader_files:
        raise RuntimeError(f"no shaders found in {SHADER_DIR}")

    with tempfile.TemporaryDirectory() as temp_dir:
        workdir = pathlib.Path(temp_dir)
        lines = [
            "// Generated from core/src/main/assets/shaders by tools/generate_vulkan_shaders.py.",
            "// Do not edit by hand.",
            "#ifndef OPENGLCAMERA2_CORE_VULKAN_SHADERS_H",
            "#define OPENGLCAMERA2_CORE_VULKAN_SHADERS_H",
            "",
            "#include <cstddef>",
            "#include <cstdint>",
            "",
        ]

        vertex_source = VERTEX_SOURCE.read_text(encoding="utf-8")
        emit_array(lines, "kVulkanVertexSpv", compile_spirv(glslang, vertex_source, "vert", "rgb_vertex", workdir))

        shader_entries = []
        for shader_file in shader_files:
            index = int(shader_file.stem.split("_")[1])
            source = convert_fragment_source(shader_file.read_text(encoding="utf-8"))
            name = f"kVulkanFilter{index}Spv"
            emit_array(lines, name, compile_spirv(glslang, source, "frag", f"filter_{index}", workdir))
            shader_entries.append((index, name))

        emit_array(
            lines,
            "kVulkanAlgorithmFragmentSpv",
            compile_spirv(glslang, convert_fragment_source(ALGORITHM_FRAGMENT), "frag", "algorithm", workdir),
        )

        lines.append("struct VulkanShaderSpv {")
        lines.append("    int shaderIndex;")
        lines.append("    const uint32_t *code;")
        lines.append("    size_t wordCount;")
        lines.append("};")
        lines.append("")
        lines.append("static const VulkanShaderSpv kVulkanFilterShaders[] = {")
        for index, name in shader_entries:
            lines.append(f"    {{{index}, {name}, {name}Count}},")
        lines.append("};")
        lines.append("")
        lines.append("static const size_t kVulkanFilterShaderCount =")
        lines.append("        sizeof(kVulkanFilterShaders) / sizeof(kVulkanFilterShaders[0]);")
        lines.append("")
        lines.append("#endif // OPENGLCAMERA2_CORE_VULKAN_SHADERS_H")

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"generated {OUTPUT} with {len(shader_entries)} filter shaders")


if __name__ == "__main__":
    main()
