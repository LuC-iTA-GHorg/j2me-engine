@echo off
rem Portable build environment: GCC, make, CMake and Ninja (all in w64devkit) and SDL2 from tools\ (or from the
rem folder J2ME_TOOLS). Nothing is written to the registry or to the user profile. Call it, do not run it.
if "%J2ME_TOOLS%"=="" set "J2ME_TOOLS=%~dp0"
if "%J2ME_TOOLS:~-1%"=="\" set "J2ME_TOOLS=%J2ME_TOOLS:~0,-1%"
set "SDL2_DIR=%J2ME_TOOLS%\SDL2\x86_64-w64-mingw32"
set "PATH=%J2ME_TOOLS%\w64devkit\bin;%SDL2_DIR%\bin;%PATH%"
set "CC=gcc"
set "CMAKE_GENERATOR=Ninja"
set "CMAKE_BUILD_TYPE=Release"
