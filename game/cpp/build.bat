@echo off
rem Builds bin\baseline.dll on Windows with MinGW (g++). The Godot bindings are compiled only once.
setlocal
cd /d "%~dp0"
set "MISSING="
for %%c in (git cmake ninja g++ python) do call :need %%c
if defined MISSING (
  echo Install what is missing, then open a new window and try again:
  echo   winget install Git.Git Kitware.CMake Ninja-build.Ninja Python.Python.3.13 BrechtSanders.WinLibs.POSIX.UCRT
  exit /b 1
)
set "HERE=%cd:\=/%"
if not exist build\bindings\bin\libgodot-cpp.windows.template_release.x86_64.a (
  if not exist godot-cpp git clone -q --depth 1 --branch 10.0.1-stable -c advice.detachedHead=false https://github.com/godotengine/godot-cpp || exit /b 1
  echo Building Godot's C++ bindings, first time only, takes a few minutes...
  cmake -S godot-cpp -B build/bindings -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DGODOTCPP_API_VERSION=4.8 -DGODOTCPP_TARGET=template_release -DGODOTCPP_BUILD_PROFILE="%HERE%/build_profile.json" >nul || exit /b 1
  ninja -C build/bindings || exit /b 1
)
if not exist build\game\build.ninja (
  cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ >nul || exit /b 1
)
ninja -C build/game || exit /b 1
exit /b 0
:need
where %1 >nul 2>nul && exit /b 0
echo Missing: %1
set "MISSING=1"
exit /b 0
