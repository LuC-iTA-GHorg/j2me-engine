@echo off
rem Collects in GAME_ROOT\dist everything needed to play, built by build.bat: the executable, SDL2.dll, the user's
rem own JAR and the SoundFont (both put there by build.bat, the SoundFont if it had one), and a short README.txt.
rem   GAME_ROOT   game project (default: the engine folder)    GAME_NAME   executable name (required)
rem   GAME_TITLE  title for README.txt (default: GAME_NAME)
rem The dist folder contains the game's JAR: do not publish it. Run build.bat first.
setlocal
set "ENGINE=%~dp0.."
if "%GAME_ROOT%"=="" set "GAME_ROOT=%ENGINE%"
for %%I in ("%GAME_ROOT%") do set "GAME_ROOT=%%~fI"
if "%GAME_NAME%"=="" ( echo GAME_NAME is not set & exit /b 1 )
if "%GAME_TITLE%"=="" set "GAME_TITLE=%GAME_NAME%"
set "BLD=%GAME_ROOT%\build"
set "OUT=%GAME_ROOT%\dist"
if not exist "%BLD%\%GAME_NAME%.exe" ( echo build\%GAME_NAME%.exe not found: run build.bat first & exit /b 1 )
if not exist "%OUT%" mkdir "%OUT%"
copy /y "%BLD%\%GAME_NAME%.exe" "%OUT%\" >nul || exit /b 1
if exist "%BLD%\SDL2.dll" copy /y "%BLD%\SDL2.dll" "%OUT%\" >nul
rem The program opens the first JAR next to it: the one of an earlier build must not stay
if exist "%OUT%\*.jar" del /q "%OUT%\*.jar"
copy /y "%BLD%\*.jar" "%OUT%\" >nul
if exist "%OUT%\*.sf2" del /q "%OUT%\*.sf2"
set "FONT="
if exist "%BLD%\*.sf2" (
	copy /y "%BLD%\*.sf2" "%OUT%\" >nul
	set "FONT=, the SoundFont GeneralUser GS by S. Christian Collins, with its license in the file"
)
(
	echo Unofficial native port of %GAME_TITLE% made with j2me-engine. Not affiliated with or endorsed by the
	echo publisher or developer of the game. This folder contains your own copy of the game's JAR: do not share it.
	echo.
	echo Start %GAME_NAME%.exe. It reads the JAR that is next to it ^(or --jar FILE^).
	echo Files: %GAME_NAME%.exe, SDL2.dll ^(zlib license^), the JAR%FONT%
) > "%OUT%\README.txt"
echo Ready: %OUT%
exit /b 0
