@echo off
REM 3DConsoleBridge-AR Build Script
REM This script builds the project using CMake
REM Usage: build.bat [-clean]

setlocal enabledelayedexpansion

echo Building 3DConsoleBridge-AR...
echo.

REM Check for -clean flag
if "%1"=="-clean" (
    echo Performing clean build...
    if exist build (
        echo Removing previous build directory...
        rmdir /s /q build
    )
    echo.
)

REM Check if CMake is installed
where cmake >nul 2>nul
if !errorlevel! neq 0 (
    echo Error: CMake is not installed or not in PATH
    echo Please install CMake from https://cmake.org
    exit /b 1
)

REM Create build directory if it doesn't exist
if not exist build (
    echo Creating build directory...
    mkdir build
)

REM Configure the project
echo Configuring CMake...
cd build
set CONFIG_OK=0

if exist CMakeCache.txt del /f /q CMakeCache.txt >nul 2>nul
if exist CMakeFiles rmdir /s /q CMakeFiles >nul 2>nul
cmake .. -G "Visual Studio 18 2026" -A x64
if !errorlevel! equ 0 (
    set CONFIG_OK=1
) else (
    echo Visual Studio 18 2026 generator not usable, trying Visual Studio 17 2022...
    if exist CMakeCache.txt del /f /q CMakeCache.txt >nul 2>nul
    if exist CMakeFiles rmdir /s /q CMakeFiles >nul 2>nul
    cmake .. -G "Visual Studio 17 2022" -A x64
    if !errorlevel! equ 0 (
        set CONFIG_OK=1
    ) else (
        echo Visual Studio 17 2022 generator not usable, trying default generator...
        if exist CMakeCache.txt del /f /q CMakeCache.txt >nul 2>nul
        if exist CMakeFiles rmdir /s /q CMakeFiles >nul 2>nul
        cmake ..
        if !errorlevel! equ 0 (
            set CONFIG_OK=1
        )
    )
)

if !CONFIG_OK! neq 1 (
    echo Error: CMake configuration failed
    cd ..
    exit /b 1
)

REM Build the project in Release mode
echo.
echo Building project (Release)...
cmake --build . --config Release
if !errorlevel! neq 0 (
    echo Error: Build failed
    cd ..
    exit /b 1
)

cd ..

echo.
echo Build completed successfully!
echo Executable: build\Release\3DConsoleBridge-AR.exe
exit /b 0
