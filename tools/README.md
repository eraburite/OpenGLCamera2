# tools/

构建时所需的外部工具，随工程自带，避免依赖本机全局安装。

## swig/

| 项 | 值 |
| --- | --- |
| 版本 | SWIG 4.2.0 (Windows x64) |
| 来源 | `D:\Tools\swig`（`/d/Tools/swig/dist/bin/swig.exe`） |
| 运行时依赖 | `bin/pcre2-8.dll`（复制自 `D:\Tools\pcre2\dist\bin`，否则报 0xC0000135） |
| 库文件 | `Lib/`（SWIG 自带的 `.swg` / `.i` 库，`-SWIG_LIB` 指向此处） |

目录结构：

```
tools/swig/
├── bin/
│   ├── swig.exe          # SWIG 4.2.0 可执行文件
│   └── pcre2-8.dll       # 正则运行时（必须与该 exe 同目录）
└── Lib/                  # SWIG 库文件（778 个）
```

## 在工程中的使用

`app/CMakeLists.txt` 在 **configure 阶段** 调用该 SWIG：

- 输入：`app/src/main/cpp/swig/GLESRender.i`
- 输出 C++：`app/.cxx/<build>/<abi>/GLESRender_wrap.cxx`（编译进 `libbyteflow_render.so`）
- 输出 Java：`app/src/main/java/com/whiteraburt/camera2/render/GLESRender.java` 与 `GLESRenderJNI.java`

Kotlin/Java 侧通过 `ByteFlowRender` 的 `native_*` 方法间接使用 SWIG 代理，详见
`app/src/main/cpp/swig/GLESRender.i` 与 `架构与核心设计说明书.md`。

## 手动重新生成

```bat
set SWIG_LIB=%~dp0swig\Lib
tools\swig\bin\swig.exe -java -c++ ^
  -package com.byteflow.openglcamera2.render ^
  -Iapp\src\main\cpp\swig ^
  -o app\.cxx\swig_gen\GLESRender_wrap.cxx ^
  -outdir app\src\main\java\com\whiteraburt\camera2\render ^
  app\src\main\cpp\swig\GLESRender.i
```

正常构建无需手动执行——Gradle 触发 CMake configure 时会自动生成。
