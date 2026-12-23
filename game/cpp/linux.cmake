# Asks for an old C library (2018), so the game also starts on older Linux systems.
set(CMAKE_SYSTEM_NAME Linux)
set(ZIG_TARGET x86_64-linux-gnu.2.28)
include("${CMAKE_CURRENT_LIST_DIR}/zig.cmake")
