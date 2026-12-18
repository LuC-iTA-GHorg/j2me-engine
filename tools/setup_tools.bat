@echo off
rem Downloads (after confirmation) and unpacks into tools\ the portable tools, checking SHA-256.
rem   setup_tools.bat           everything (build + test + compare)
rem   setup_tools.bat build     w64devkit (GCC, CMake, Ninja), SDL2, the SoundFont and tsf.h
rem   setup_tools.bat test      only the JDK used by port\tests
rem   setup_tools.bat compare   only FreeJ2ME-Plus (nightly), to compare the behaviour
rem Before downloading it lists every file with URL, size and SHA-256 and asks. Details: tools\setup_tools.ps1.
setlocal
set "ONLY=%~1"
if "%ONLY%"=="" set "ONLY=all"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup_tools.ps1" -Only %ONLY% %2
exit /b %ERRORLEVEL%
