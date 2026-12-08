@echo off
setlocal enabledelayedexpansion

if not exist build mkdir build

where g++ >nul 2>nul
if %errorlevel%==0 (
    echo [Court Kings] Building with g++...
    g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src\Physics.cpp src\AI.cpp src\Renderer.cpp src\Terminal.cpp src\Game.cpp src\main.cpp -o build\hoops.exe
    if errorlevel 1 goto :fail
    g++ -std=c++17 -O2 -Wall -Wextra -Iinclude src\Physics.cpp src\AI.cpp tests\test_physics.cpp -o build\hoops_tests.exe
    if errorlevel 1 goto :fail
    echo [Court Kings] Running unit tests...
    build\hoops_tests.exe
    if errorlevel 1 goto :fail
    echo [Court Kings] Build succeeded! Launch with: build\hoops.exe
    exit /b 0
)

where clang++ >nul 2>nul
if %errorlevel%==0 (
    echo [Court Kings] Building with clang++...
    clang++ -std=c++17 -O2 -Wall -Wextra -Iinclude src\Physics.cpp src\AI.cpp src\Renderer.cpp src\Terminal.cpp src\Game.cpp src\main.cpp -o build\hoops.exe
    if errorlevel 1 goto :fail
    clang++ -std=c++17 -O2 -Wall -Wextra -Iinclude src\Physics.cpp src\AI.cpp tests\test_physics.cpp -o build\hoops_tests.exe
    if errorlevel 1 goto :fail
    echo [Court Kings] Running unit tests...
    build\hoops_tests.exe
    if errorlevel 1 goto :fail
    echo [Court Kings] Build succeeded! Launch with: build\hoops.exe
    exit /b 0
)

where cl >nul 2>nul
if %errorlevel%==0 (
    echo [Court Kings] Building with MSVC cl.exe...
    cl /std:c++17 /O2 /EHsc /W4 /utf-8 /Iinclude src\Physics.cpp src\AI.cpp src\Renderer.cpp src\Terminal.cpp src\Game.cpp src\main.cpp /Fe:build\hoops.exe
    if errorlevel 1 goto :fail
    cl /std:c++17 /O2 /EHsc /W4 /utf-8 /Iinclude src\Physics.cpp src\AI.cpp tests\test_physics.cpp /Fe:build\hoops_tests.exe
    if errorlevel 1 goto :fail
    echo [Court Kings] Running unit tests...
    build\hoops_tests.exe
    if errorlevel 1 goto :fail
    echo [Court Kings] Build succeeded! Launch with: build\hoops.exe
    exit /b 0
)

echo [ERROR] No C++17 compiler (g++, clang++, or cl.exe) found on PATH.
echo Install MinGW-w64 (MSYS2 / WinLibs), LLVM Clang, or Visual Studio C++ Build Tools, then re-run build.bat.
exit /b 1

:fail
echo [ERROR] Build or tests failed.
exit /b 1
