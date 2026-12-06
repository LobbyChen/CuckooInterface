@echo off
REM Copyright (C) 2026 LobbyChen
REM SPDX-License-Identifier: AGPL-3.0-only
REM ============================================================
REM  CuckooInterface Auto-Build Script
REM  Builds: Go core, WPF UI, PythonKernel, LuaKernel
REM  Output: bin/ directory with all binaries + Kernel packages
REM ============================================================
setlocal EnableExtensions EnableDelayedExpansion

cd /d "%~dp0"
set "ROOT=%cd%"
set "BIN=%ROOT%\bin"

echo ============================================================
echo  CuckooInterface Build Script
echo  Root: %ROOT%
echo  Output: %BIN%
echo ============================================================
echo.

REM ------------------------------------------------------------
REM  Step 0: Check build tools
REM ------------------------------------------------------------
echo [0/7] Checking build tools...

where go >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Go compiler not found in PATH.
    exit /b 1
)

where cmake >nul 2>&1
if errorlevel 1 (
    echo [ERROR] CMake not found in PATH.
    exit /b 1
)

where powershell >nul 2>&1
if errorlevel 1 (
    echo [ERROR] PowerShell not found in PATH.
    exit /b 1
)

set "VSINSTALL="
where gcc >nul 2>&1
if not errorlevel 1 (
    where g++ >nul 2>&1
    if errorlevel 1 (
        echo [ERROR] MinGW gcc found but g++ is missing.
        exit /b 1
    )
) else (
    where cl >nul 2>&1
    if errorlevel 1 (
        REM cl is usually only available in a VS Developer Prompt.
        REM Locate Visual Studio and initialize the MSVC environment.
        set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
        if not exist "!VSWHERE!" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
        if exist "!VSWHERE!" (
            for /f "usebackq delims=" %%V in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%V"
        )
        if defined VSINSTALL (
            echo       Initializing MSVC environment: !VSINSTALL!
            call "!VSINSTALL!\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
        )
        where cl >nul 2>&1
        if errorlevel 1 (
            echo [ERROR] No C++ compiler found. Install MinGW-w64 or Visual Studio C++ tools.
            exit /b 1
        )
    )
)

echo       Go:         OK
echo       CMake:      OK
echo       PowerShell: OK
echo       CXX:        OK
echo       NOTE: PythonKernel does not require a local Python SDK.
echo.

REM ------------------------------------------------------------
REM  Step 1: Clean old bin directory
REM ------------------------------------------------------------
echo [1/7] Cleaning old bin directory...
if exist "%BIN%" (
    rmdir /s /q "%BIN%"
)
mkdir "%BIN%"
mkdir "%BIN%\user"
mkdir "%BIN%\user\Kernel"
mkdir "%BIN%\user\Base"
mkdir "%BIN%\user\Active"
echo       Cleaning syso files...
del /s /q "*.syso" >nul 2>&1
echo       bin/ cleaned and created.
echo.

REM ------------------------------------------------------------
REM  Step 2: Build Go main program
REM ------------------------------------------------------------
echo [2/7] Processing icon and metadata...
go run github.com/tc-hib/go-winres@latest make
if errorlevel 1 (
    echo [ERROR] go-winres failed to generate Windows resources.
    exit /b 1
)
echo [2/7] Building Go main program (CuckooInterface.exe)...
go build -ldflags="-H windowsgui -s -w" -o "%BIN%\CuckooInterface.exe" .
if errorlevel 1 (
    echo [ERROR] Go build failed.
    exit /b 1
)
echo       CuckooInterface.exe built.
echo.

REM ------------------------------------------------------------
REM  Step 3: Build Dear ImGui UI (C++ / Win32 / Direct3D 11)
REM ------------------------------------------------------------
echo [3/7] Building Dear ImGui UI (CuckooInterfaceUI)...
cmake -B "%ROOT%\CuckooInterfaceUI.ImGui\build" -S "%ROOT%\CuckooInterfaceUI.ImGui" -G "Visual Studio 17 2022" -A x64
if errorlevel 1 (
    echo [ERROR] UI CMake configure failed. The ImGui UI requires MSVC ^(Visual Studio 2022^).
    exit /b 1
)
cmake --build "%ROOT%\CuckooInterfaceUI.ImGui\build" --config Release
if errorlevel 1 (
    echo [ERROR] UI build failed.
    exit /b 1
)
copy /y "%ROOT%\CuckooInterfaceUI.ImGui\build\Release\CuckooInterfaceUI.exe" "%BIN%\CuckooInterfaceUI.exe" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy CuckooInterfaceUI.exe.
    exit /b 1
)
echo       CuckooInterfaceUI built.
echo.

REM ------------------------------------------------------------
REM  Step 4: Build PythonKernel
REM ------------------------------------------------------------
echo [4/7] Building PythonKernel...
cd /d "%ROOT%\implement\Kernel\PythonKernel"

if exist "build" (
    rmdir /s /q "build"
)

cmake -B build -S . -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 (
    echo       MinGW generator failed, trying default...
    if exist "build\CMakeCache.txt" rmdir /s /q "build"
    cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
    if errorlevel 1 (
        echo [ERROR] CMake configure failed.
        cd /d "%ROOT%"
        exit /b 1
    )
)

cmake --build build --config Release
if errorlevel 1 (
    echo [ERROR] PythonKernel build failed.
    cd /d "%ROOT%"
    exit /b 1
)

set "PYDLL="
if exist "build\export.dll" (
    set "PYDLL=build\export.dll"
) else if exist "build\Release\export.dll" (
    set "PYDLL=build\Release\export.dll"
) else if exist "build\Release\binary\export.dll" (
    set "PYDLL=build\Release\binary\export.dll"
)

if not defined PYDLL (
    echo [ERROR] PythonKernel export.dll not found after build.
    cd /d "%ROOT%"
    exit /b 1
)

echo       PythonKernel (export.dll) built.
echo.

REM ------------------------------------------------------------
REM  Step 5: Package PythonKernel into zip
REM ------------------------------------------------------------
echo [5/7] Packaging PythonKernel.zip...

set "PKG=%TEMP%\CuckooPythonKernelPkg"
if exist "%PKG%" rmdir /s /q "%PKG%"
mkdir "%PKG%"
mkdir "%PKG%\binary"
mkdir "%PKG%\sdk"
mkdir "%PKG%\sdk\cuckoo_sdk"

copy /y "META-INF.json" "%PKG%\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy PythonKernel META-INF.json.
    cd /d "%ROOT%"
    exit /b 1
)

copy /y "%PYDLL%" "%PKG%\binary\export.dll" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy PythonKernel export.dll.
    cd /d "%ROOT%"
    exit /b 1
)

REM PythonKernel loads CPython from the target machine (stable ABI).
REM The package does not bundle a Python runtime.

copy /y "sdk\cuckoo_sdk\__init__.py" "%PKG%\sdk\cuckoo_sdk\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy PythonKernel SDK.
    cd /d "%ROOT%"
    exit /b 1
)

copy /y "sdk\cuckoo_sdk\sdk.md" "%PKG%\sdk\cuckoo_sdk\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy PythonKernel SDK docs.
    cd /d "%ROOT%"
    exit /b 1
)

copy /y "sdk\install.bat" "%PKG%\sdk\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy PythonKernel SDK installer.
    cd /d "%ROOT%"
    exit /b 1
)

powershell -NoProfile -Command "Compress-Archive -Path '%PKG%\*' -DestinationPath '%BIN%\user\Kernel\PythonKernel.zip' -Force"
if errorlevel 1 (
    echo [ERROR] Failed to create PythonKernel.zip.
    cd /d "%ROOT%"
    exit /b 1
)

rmdir /s /q "%PKG%"
echo       PythonKernel.zip created.
echo.

REM ------------------------------------------------------------
REM  Step 6: Build and package LuaKernel
REM ------------------------------------------------------------
echo [6/7] Building and packaging LuaKernel...
cd /d "%ROOT%\implement\Kernel\LuaKernel"

if not exist "build_lua_kernel.bat" (
    echo [ERROR] LuaKernel build script not found.
    echo         Expected: "%ROOT%\implement\Kernel\LuaKernel\build_lua_kernel.bat"
    cd /d "%ROOT%"
    exit /b 1
)

if not exist "META-INF.json" (
    echo [ERROR] LuaKernel META-INF.json not found.
    cd /d "%ROOT%"
    exit /b 1
)

call "build_lua_kernel.bat"
if errorlevel 1 (
    echo [ERROR] LuaKernel build failed.
    cd /d "%ROOT%"
    exit /b 1
)

REM LuaKernel CMake build outputs:
REM   build\Release\binary\export.dll
REM Be tolerant of a config-less subdirectory as well.
set "LUA_DLL="
if exist "build\Release\binary\export.dll" (
    set "LUA_DLL=build\Release\binary\export.dll"
) else if exist "build\binary\export.dll" (
    set "LUA_DLL=build\binary\export.dll"
) else if exist "build\export.dll" (
    set "LUA_DLL=build\export.dll"
)

if not defined LUA_DLL (
    echo [ERROR] LuaKernel export.dll not found after build.
    echo         Checked:
    echo           build\Release\binary\export.dll
    echo           build\binary\export.dll
    echo           build\export.dll
    cd /d "%ROOT%"
    exit /b 1
)

set "LUAPKG=%TEMP%\CuckooLuaKernelPkg"
if exist "%LUAPKG%" rmdir /s /q "%LUAPKG%"
mkdir "%LUAPKG%"
mkdir "%LUAPKG%\binary"

copy /y "META-INF.json" "%LUAPKG%\" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy LuaKernel META-INF.json.
    rmdir /s /q "%LUAPKG%" >nul 2>&1
    cd /d "%ROOT%"
    exit /b 1
)

copy /y "%LUA_DLL%" "%LUAPKG%\binary\export.dll" >nul
if errorlevel 1 (
    echo [ERROR] Failed to copy LuaKernel export.dll.
    rmdir /s /q "%LUAPKG%" >nul 2>&1
    cd /d "%ROOT%"
    exit /b 1
)

powershell -NoProfile -Command "Compress-Archive -Path '%LUAPKG%\*' -DestinationPath '%BIN%\user\Kernel\LuaKernel.zip' -Force"
if errorlevel 1 (
    echo [ERROR] Failed to create LuaKernel.zip.
    rmdir /s /q "%LUAPKG%" >nul 2>&1
    cd /d "%ROOT%"
    exit /b 1
)

rmdir /s /q "%LUAPKG%"
echo       LuaKernel (export.dll) built.
echo       LuaKernel.zip created.
echo.

cd /d "%ROOT%"

REM ------------------------------------------------------------
REM  Step 7: Done
REM ------------------------------------------------------------
echo [7/7] Build complete!
echo.
echo ============================================================
echo  Output directory: %BIN%
echo.
echo  Contents:
dir /b "%BIN%"
echo.
echo  user\Kernel\:
dir /b "%BIN%\user\Kernel"
echo ============================================================
echo.
echo  Usage:
echo    1. Run bin\CuckooInterface.exe to start the daemon
echo    2. Right-click tray icon -^> Open UI
echo    3. Place plugin zips in bin\user\Base\ or bin\user\Active\
echo ============================================================
echo.

endlocal
