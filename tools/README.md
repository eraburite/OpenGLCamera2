# tools/

构建时所需的外部工具，随工程自带，避免依赖本机全局安装。

## swig/

| 项 | 值 |
| --- | --- |
| 版本 | SWIG 4.2.0（Windows x64） |
| 来源 | `D:\Tools\swig` |
| 运行时依赖 | `bin/pcre2-8.dll`（缺失会导致 0xC0000135） |
| 库文件 | `Lib/`（通过 `SWIG_LIB` 环境变量指向） |

目录结构：

```
tools/swig/
├── bin/
│   ├── swig.exe          # SWIG 4.2.0 可执行文件
│   └── pcre2-8.dll       # 正则运行时，必须与 exe 同目录
└── Lib/                  # SWIG 自带库文件
```

## 在工程中的使用

`core/CMakeLists.txt` 在 **configure 阶段** 调用该 SWIG：

- 输入：`core/src/main/cpp/api/CameraRenderer.i`
- 输出 C++：`core/.cxx/<build>/<abi>/CameraRenderer_wrap.cxx`（编译进 `libopenglcamera2_render.so`）
- 输出 Java：`core/src/main/java/com/openglcamera2/core/render/` 下的
  `CameraRenderer.java`、`CameraRenderApi.java`、`CameraRenderApiJNI.java`

Java 侧只依赖 `CameraRenderer` 与 `RenderConstants`，具体 JNI 导出由 SWIG 生成，详见
`core/src/main/cpp/api/CameraRenderer.i` 与 `架构与核心设计说明书.md`。

## 手动重新生成

```bat
set SWIG_LIB=%~dp0swig\Lib
tools\swig\bin\swig.exe -java -c++ ^
  -package com.openglcamera2.core.render ^
  -Icore\src\main\cpp\api ^
  -o core\.cxx\swig_gen\CameraRenderer_wrap.cxx ^
  -outdir core\src\main\java\com\openglcamera2\core\render ^
  core\src\main\cpp\api\CameraRenderer.i
```

正常构建无需手动执行——Gradle 触发 CMake configure 时会自动生成。

## proxy_tunnel.py / ssh/

受限网络下通过 HTTP CONNECT 隧道访问 `ssh.github.com:443` 的辅助工具。
`proxy_tunnel.py` 用作 ssh 的 `ProxyCommand`，代理地址从 `HTTPS_PROXY` 等环境变量
自动读取，也支持 `CONNECT_PROXY_URL` / `CONNECT_PROXY_HOST` / `CONNECT_PROXY_PORT`
覆盖；`ssh/config` 提供 `github-via-proxy` 别名。详见 `ssh/README.md`。

> 这两个文件不包含凭据；仓库使用 HTTPS 推送时不需要它们。
