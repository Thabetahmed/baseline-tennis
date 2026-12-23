cmake_minimum_required(VERSION 3.22)
project(baseline_tennis LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Match simulation: plain C++, no engine code.
file(GLOB CORE_SRC CONFIGURE_DEPENDS core/*.cpp)
add_library(tennis_core STATIC ${CORE_SRC})
target_include_directories(tennis_core PUBLIC core)
set_target_properties(tennis_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Godot C++ bindings, compiled once by the build scripts and then left alone.
option(RELEASE "For the downloads: without the engine's extra checks, and running on other computers too" OFF)
set(BINDINGS "${CMAKE_CURRENT_SOURCE_DIR}/build/bindings" CACHE PATH "Where the compiled bindings are")
if(WIN32)
  set(BINDINGS_LIB libgodot-cpp.windows.template_release.x86_64.a)
  set(BINDINGS_DEF "GDEXTENSION;WINDOWS_ENABLED;THREADS_ENABLED")
elseif(RELEASE)
  set(BINDINGS_LIB libgodot-cpp.linux.template_release.x86_64.a)
  set(BINDINGS_DEF "GDEXTENSION;LINUX_ENABLED;UNIX_ENABLED;THREADS_ENABLED")
else()
  set(BINDINGS_LIB libgodot-cpp.linux.template_debug.x86_64.a)
  set(BINDINGS_DEF "GDEXTENSION;LINUX_ENABLED;UNIX_ENABLED;THREADS_ENABLED;DEBUG_ENABLED")
endif()
add_library(godot_bindings STATIC IMPORTED)
set_target_properties(godot_bindings PROPERTIES
  IMPORTED_LOCATION "${BINDINGS}/bin/${BINDINGS_LIB}"
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/godot-cpp/include;${BINDINGS}/gen/include"
  INTERFACE_COMPILE_DEFINITIONS "${BINDINGS_DEF}")

# Graphics, sound and input.
file(GLOB VIEW_SRC CONFIGURE_DEPENDS view/*.cpp)
add_library(baseline SHARED ${VIEW_SRC})
target_link_libraries(baseline PRIVATE tennis_core godot_bindings)
target_precompile_headers(baseline PRIVATE view/util.h)
target_compile_options(baseline PRIVATE -fno-exceptions -Wall)
set_target_properties(baseline PROPERTIES
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
  CXX_VISIBILITY_PRESET hidden)
if(WIN32) # one file without extra DLLs next to it
  set_target_properties(baseline PROPERTIES PREFIX "" SUFFIX ".dll")
  target_link_options(baseline PRIVATE -static) # no -s: with it Zig throws away the code that registers the engine's classes at the start
elseif(RELEASE)
  set_target_properties(baseline PROPERTIES SUFFIX ".release.so")
  target_link_options(baseline PRIVATE -s)
endif()
