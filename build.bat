@echo off
rem Builds the engine (translator j2c and runtime j2me_rt) and runs its tests, or builds one game with it.
rem   build.bat [debug^|clean^|msvc]
rem Compiler: the portable GCC of tools\w64devkit and SDL2 of tools\SDL2 (setup_tools.bat downloads them after
rem asking), or with "msvc" the CMake and compiler of Visual Studio 2022 (Build Tools are enough). Nothing is installed.
rem Without GAME_NAME it builds the engine into build\engine and runs port\tests (they need a JDK: JAVA_HOME or
rem tools\jdk, see setup_tools.bat test; without one the tests are skipped). Environment variables, all optional
rem except the three GAME_* ones that select a game build:
rem   GAME_ROOT     folder of the game project; the output goes to GAME_ROOT\build (default: this folder)
rem   GAME_NAME     name of the executable, e.g. towerbloxx: it enables the game build
rem   GAME_JAR      the user's own JAR of the game (never copied into a repository)
rem   GAME_MIDLET   class of the MIDlet in the JAR
rem   GAME_VERSION  version of the port, a.b.c, and GAME_COPYRIGHT its copyright line (version information of the
rem                 executable; the name, vendor, version and icon of the game come from the manifest of GAME_JAR)
rem   J2ME_TOOLS    folder with w64devkit and SDL2 (default: tools\ of the engine)
rem A game build translates GAME_JAR into build\gen with j2c, compiles it with the engine into
rem build\GAME_NAME.exe (on Windows with the icon of the JAR enlarged and version information, see port\tools\j2icon)
rem and puts next to it SDL2.dll (CMake, port\cmake\j2me.cmake), the JAR and the SoundFont of J2ME_TOOLS\soundfont, if it
rem is there, with only the samples that the music of the JAR plays (port\tools\j2sf2). The generated C is never committed.
setlocal EnableDelayedExpansion
set "ENGINE=%~dp0"
set "ENGINE=%ENGINE:~0,-1%"
set "PORT=%ENGINE%\port"
if "%GAME_ROOT%"=="" set "GAME_ROOT=%ENGINE%"
for %%I in ("%GAME_ROOT%") do set "GAME_ROOT=%%~fI"
set "OUT=%GAME_ROOT%\build"
set "MODE=release"
set "USE_MSVC="
rem Internal: the game step sets it; a value from the caller's environment must not reach the engine configure
set "EXTRA_ARGS="
for %%A in (%*) do (
	if /i "%%~A"=="clean" set "MODE=clean"
	if /i "%%~A"=="debug" set "MODE=debug"
	if /i "%%~A"=="msvc" set "USE_MSVC=1"
)
if "%MODE%"=="clean" (
	if exist "%OUT%" rmdir /s /q "%OUT%"
	echo build\ deleted
	exit /b 0
)
set "BT=Release"
if "%MODE%"=="debug" set "BT=Debug"
if defined GAME_NAME (
	if not exist "%GAME_JAR%" ( echo GAME_JAR not found: "%GAME_JAR%" & goto :error )
	if "%GAME_MIDLET%"=="" ( echo GAME_MIDLET is not set & goto :error )
)
if not exist "%OUT%" mkdir "%OUT%"

if defined USE_MSVC (call :msvc_env) else (call :portable_env)
if errorlevel 1 goto :error
set "CMAKE_BUILD_TYPE=%BT%"

echo [1/3] engine: j2c and the runtime
set "ONLY_TARGET="
if defined GAME_NAME set "ONLY_TARGET=j2c"
call :cmake_build "%PORT%" "%OUT%\engine" engine %ONLY_TARGET% || goto :error
if defined GAME_NAME (
	call :game || goto :error
) else (
	call :tests || goto :error
)
echo.
if defined GAME_NAME (echo OK: !OUT!\%GAME_NAME%.exe) else (echo OK: engine built in !OUT!\engine)
exit /b 0

:error
echo.
echo BUILD FAILED
exit /b 1

rem ---- portable tools: GCC, make, CMake and Ninja of w64devkit, SDL2
:portable_env
if "%J2ME_TOOLS%"=="" set "J2ME_TOOLS=%ENGINE%\tools"
set "NEED="
if not exist "%J2ME_TOOLS%\w64devkit\bin\gcc.exe" set "NEED=1"
if not exist "%J2ME_TOOLS%\SDL2\x86_64-w64-mingw32\bin\SDL2.dll" set "NEED=1"
if not exist "%ENGINE%\port\third_party\tsf.h" set "NEED=1"
if not exist "%J2ME_TOOLS%\soundfont\GeneralUser-GS.sf2" set "NEED=1"
if defined NEED (
	echo Build tools, tsf.h or SoundFont missing in !J2ME_TOOLS!: running tools\setup_tools.bat build
	call "%ENGINE%\tools\setup_tools.bat" build || exit /b 1
)
call "%ENGINE%\tools\env.bat"
if not exist "%J2ME_TOOLS%\w64devkit\bin\gcc.exe" ( echo gcc not found in !J2ME_TOOLS! & exit /b 1 )
set CMAKE_ARGS="-DSDL2_DIR=%SDL2_DIR:\=/%/lib/cmake/SDL2" --no-warn-unused-cli
exit /b 0

rem ---- Visual Studio 2022: CMake and compiler found with vswhere
:msvc_env
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR="
if exist "%VSWHERE%" for /f "usebackq delims=" %%D in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSDIR=%%D"
if defined VSDIR set "PATH=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
where cmake >nul 2>&1 || ( echo cmake not found: install Visual Studio 2022 Build Tools with the C++ and CMake components & exit /b 1 )
set "CMAKE_GENERATOR=Visual Studio 17 2022"
set "CMAKE_GENERATOR_PLATFORM=x64"
set "CMAKE_ARGS=--no-warn-unused-cli"
if defined SDL2_DIR set CMAKE_ARGS="-DSDL2_DIR=%SDL2_DIR:\=/%" --no-warn-unused-cli
exit /b 0

rem ---- :cmake_build SOURCE BUILD_DIR NAME [TARGET]: configure and build, warnings counted from the log
:cmake_build
set "SRC=%~1"
set "BLD=%~2"
set "LOG=%OUT%\%~3.log"
set "TARGET="
if not "%~4"=="" set "TARGET=--target %~4"
cmake -S "%SRC%" -B "%BLD%" %CMAKE_ARGS% %EXTRA_ARGS% >"%LOG%" 2>&1 || ( type "%LOG%" & exit /b 1 )
cmake --build "%BLD%" --config %BT% %TARGET% >>"%LOG%" 2>&1 || ( type "%LOG%" & exit /b 1 )
set "NWARN=0"
for /f %%n in ('%SystemRoot%\System32\findstr.exe /c:"warning" "%LOG%" ^| %SystemRoot%\System32\find.exe /c /v ""') do set "NWARN=%%n"
echo       compiler warnings: %NWARN% ^(log: %LOG%^)
exit /b 0

rem ---- translate the JAR with j2c and compile the result with the engine
:game
set "J2C="
for /r "%OUT%\engine" %%F in (j2c.exe) do if exist "%%F" set "J2C=%%F"
if not defined J2C ( echo j2c.exe not found in %OUT%\engine & exit /b 1 )
echo [2/3] translating the JAR to C ^(build\gen^)
if exist "%OUT%\gen" rmdir /s /q "%OUT%\gen"
mkdir "%OUT%\gen"
"%J2C%" "%GAME_JAR%" --out "%OUT%\gen" --midlet %GAME_MIDLET% >"%OUT%\j2c.log" 2>&1 || ( type "%OUT%\j2c.log" & exit /b 1 )
type "%OUT%\j2c.log"
echo [3/3] compiling the game with the engine
set EXTRA_ARGS="-DENGINE_PORT=%PORT:\=/%" "-DGAME_NAME=%GAME_NAME%" "-DGAME_GEN=%OUT:\=/%/gen" "-DGAME_OUT=%OUT:\=/%" "-DGAME_JAR=%GAME_JAR:\=/%"
set EXTRA_ARGS=%EXTRA_ARGS% "-DGAME_VERSION=%GAME_VERSION%" "-DGAME_COPYRIGHT=%GAME_COPYRIGHT%"
set "FONT=%J2ME_TOOLS%\soundfont\GeneralUser-GS.sf2"
if exist "%FONT%" set EXTRA_ARGS=%EXTRA_ARGS% "-DGAME_SOUNDFONT=%FONT:\=/%"
call :cmake_build "%PORT%\cmake\game" "%OUT%\game" game || exit /b 1
if not exist "%OUT%\%GAME_NAME%.exe" ( echo %GAME_NAME%.exe was not produced & exit /b 1 )
for %%J in ("%GAME_JAR%") do if /i not "%%~dpJ"=="%OUT%\" copy /y "%GAME_JAR%" "%OUT%\" >nul
exit /b 0

rem ---- port\tests: Java test classes translated and compared with the output of java (needs a JDK)
:tests
set "JDK="
if defined JAVA_HOME if exist "%JAVA_HOME%\bin\javac.exe" set "JDK=%JAVA_HOME%"
if not defined JDK if defined J2ME_TOOLS if exist "%J2ME_TOOLS%\jdk\bin\javac.exe" set "JDK=%J2ME_TOOLS%\jdk"
if not defined JDK if exist "%ENGINE%\tools\jdk\bin\javac.exe" set "JDK=%ENGINE%\tools\jdk"
if not defined JDK (
	echo [2/3] tests skipped: no JDK. Set JAVA_HOME or run tools\setup_tools.bat test
	exit /b 0
)
echo [2/3] tests of the translator, JDK in !JDK!
powershell -NoProfile -ExecutionPolicy Bypass -File "%PORT%\tests\run-tests.ps1" -Jdk "%JDK%" -Work "%OUT%\tests" || exit /b 1
exit /b 0
