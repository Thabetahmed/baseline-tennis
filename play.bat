@echo off
rem Windows: builds the game from the code and starts it. The first time takes a few minutes.
rem   play.bat          play (builds the C++ code only if it was never built)
rem   play.bat build    rebuild after changing the C++ code, then play
setlocal
cd /d "%~dp0"
set "BUILD="
if /i "%~1"=="build" set "BUILD=1" & shift
if not exist game\bin\baseline.dll set "BUILD=1"
if not exist tools\godot_console.exe (
  echo Downloading Godot 4.8, 70 MB...
  "%SystemRoot%\System32\curl.exe" -fL --retry 3 -o tools\godot.zip https://github.com/godotengine/godot-builds/releases/download/4.8-stable/Godot_v4.8-stable_win64.exe.zip || goto failed
  "%SystemRoot%\System32\tar.exe" -xf tools\godot.zip -C tools || goto failed
  del tools\godot.zip
  move /y tools\Godot_v4.8-stable_win64.exe tools\godot.exe >nul || goto failed
  move /y tools\Godot_v4.8-stable_win64_console.exe tools\godot_console.exe >nul || goto failed
)
if defined BUILD call game\cpp\build.bat || goto failed
if not exist game\.godot\imported (
  echo Preparing the models and textures, first time only...
  tools\godot_console.exe --headless --path game --import >nul 2>nul
)
tools\godot_console.exe --path game %1 %2 %3 %4 %5 %6 %7 %8 %9
exit /b %errorlevel%
:failed
echo.
echo Something went wrong, see the message above.
if not defined CI pause
exit /b 1
