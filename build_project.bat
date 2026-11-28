@echo off
chcp 65001 >nul
setlocal enabledelayedexpansion

REM ============================================================
REM  OpenGLCamera2 - Build Script (Windows)
REM  Usage: build_project.bat [clean] [assembleDebug|assembleRelease]
REM ============================================================

cd /d "%~dp0"

REM ---- Locate JDK ----
if defined JAVA_HOME (
    if exist "%JAVA_HOME%\bin\java.exe" goto :jdk_ok
)
set "JAVA_HOME="
for /d %%D in (
    "C:\Program Files\Eclipse Adoptium\jdk-17*"
    "C:\Program Files\Eclipse Adoptium\jdk-21*"
    "C:\Program Files\Java\jdk-17*"
    "C:\Program Files\Java\jdk-21*"
    "C:\Program Files\Android\Android Studio\jbr"
    "D:\Program Files\Eclipse Adoptium\jdk-17*"
    "D:\Java\jdk-17*"
) do (
    if exist "%%~fD\bin\java.exe" set "JAVA_HOME=%%~fD"
)
if not defined JAVA_HOME (
    echo [ERROR] JDK not found. Please install JDK 17 and set JAVA_HOME.
    pause
    exit /b 1
)
:jdk_ok
echo [INFO] JAVA_HOME = %JAVA_HOME%

REM ---- Locate Android SDK ----
set "ANDROID_HOME=D:\AndroidSDK"
set "ANDROID_SDK_ROOT=%ANDROID_HOME%"
if not exist "%ANDROID_HOME%" (
    echo [ERROR] Android SDK not found at %ANDROID_HOME%
    pause
    exit /b 1
)
echo [INFO] ANDROID_HOME = %ANDROID_HOME%

REM ---- Generate SWIG JNI sources (Java proxy + C++ wrapper) ----
set "SWIG_ROOT=%~dp0tools\swig"
if exist "%SWIG_ROOT%\bin\swig.exe" (
    set "SWIG_LIB=%SWIG_ROOT%\Lib"
    if not exist "%~dp0core\.cxx\swig_gen" mkdir "%~dp0core\.cxx\swig_gen"
    echo [INFO] Generating SWIG JNI sources for :core...
    "%SWIG_ROOT%\bin\swig.exe" -java -c++ ^
        -package com.openglcamera2.core.render ^
        -I"%~dp0core\src\main\cpp\api" ^
        -o "%~dp0core\.cxx\swig_gen\CameraRenderer_wrap.cxx" ^
        -outdir "%~dp0core\src\main\java\com\openglcamera2\core\render" ^
        "%~dp0core\src\main\cpp\api\CameraRenderer.i"
    if errorlevel 1 (
        echo [ERROR] SWIG generation failed.
        pause
        exit /b 1
    )
) else (
    echo [WARN] Bundled SWIG not found at %SWIG_ROOT%; relying on CMake generation.
)

REM ---- Gradle task ----
set "GRADLE_TASK=assembleDebug"
if /i "%~1"=="clean" (
    set "GRADLE_TASK=clean assembleDebug"
    shift
)
if not "%~1"=="" set "GRADLE_TASK=%~1"

echo [INFO] Running: gradlew.bat %GRADLE_TASK%
set "PATH=%JAVA_HOME%\bin;%PATH%"
call "%~dp0gradlew.bat" %GRADLE_TASK% --no-daemon
set "BUILD_EXIT=%ERRORLEVEL%"

echo.
if %BUILD_EXIT%==0 (
    echo [SUCCESS] Build completed.
    echo   APK output: app\build\outputs\apk\debug\app-debug.apk
    echo   AAR output: core\build\outputs\aar\openglcamera2-core-debug.aar
    echo   API JAR:    run "gradlew.bat :core:apiJar" ^(core\build\libs\openglcamera2-core-api.jar^)
) else (
    echo [FAILED] Build failed with exit code %BUILD_EXIT%.
)
pause
exit /b %BUILD_EXIT%
