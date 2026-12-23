# Builds with the Zig compiler, for other computers than this one. Included by windows.cmake and linux.cmake.
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(Z "${CMAKE_CURRENT_LIST_DIR}/../../tools/zig/bin")
set(CMAKE_C_COMPILER "${Z}/cc")
set(CMAKE_CXX_COMPILER "${Z}/c++")
set(CMAKE_AR "${Z}/ar")
set(CMAKE_RANLIB "${Z}/ranlib")
set(CMAKE_RC_COMPILER "${Z}/rc")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(FLAGS "-target ${ZIG_TARGET} -ffile-prefix-map=${ROOT}/=") # error messages name files inside the project, not on this computer
set(CMAKE_C_FLAGS_INIT "${FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${FLAGS}")
