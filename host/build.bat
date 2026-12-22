@echo off
setlocal EnableDelayedExpansion

set "ARCH=%~1"
if "!ARCH!"=="" set "ARCH=x64"

set "VS_ROOT=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
if not exist "!VS_ROOT!" set "VS_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Community"
if not exist "!VS_ROOT!" set "VS_ROOT=C:\Program Files\Microsoft Visual Studio\2022\BuildTools"

set "VCVARS_DIR=!VS_ROOT!\VC\Auxiliary\Build"
set "VS_CMAKE_BIN=!VS_ROOT!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
set "VS_NINJA_BIN=!VS_ROOT!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"

if /I "!ARCH!"=="arm64" (
    set "VCVARS=!VCVARS_DIR!\vcvarsamd64_arm64.bat"
    set "BUILD_DIR=build-arm64"
) else (
    set "VCVARS=!VCVARS_DIR!\vcvars64.bat"
    set "BUILD_DIR=build"
)

if not exist "!VCVARS!" (
    echo [EROARE] Nu gasesc !VCVARS!
    exit /b 1
)

call "!VCVARS!" >nul
if errorlevel 1 exit /b 1

if exist "!VS_CMAKE_BIN!" set "PATH=!VS_CMAKE_BIN!;!PATH!"
if exist "!VS_NINJA_BIN!" set "PATH=!VS_NINJA_BIN!;!PATH!"

set "GEN_ARG="
where ninja >nul 2>&1
if not errorlevel 1 set "GEN_ARG=-G Ninja"

pushd "%~dp0"
cmake -S . -B "!BUILD_DIR!" !GEN_ARG! -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 (
    popd
    exit /b 1
)

cmake --build "!BUILD_DIR!" --config Release --target doorbell_host
set "RC=!ERRORLEVEL!"
popd

if not "!RC!"=="0" exit /b !RC!
echo [OK] Compilat: host\!BUILD_DIR!\doorbell_host.exe (!ARCH!, FLTK 1.4.5 + libmosquitto v2.0.21 static, compatibil x64 si ARM64 prin Prism)
exit /b 0
