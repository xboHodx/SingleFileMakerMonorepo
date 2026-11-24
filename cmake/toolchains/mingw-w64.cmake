# ---------------------------------------------------------------------------
# 在 Linux / macOS 上交叉编译到 Windows (MinGW-w64)
#
#   cmake -B build -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64.cmake
#
# 工具链前缀可按需覆盖:
#   -DMINGW_TRIPLE=x86_64-w64-mingw32     (32 位用 i686-w64-mingw32)
#   -DMINGW_EXE_SUFFIX=-posix             (Debian/Ubuntu 的 posix 线程变体)
# ---------------------------------------------------------------------------
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(MINGW_TRIPLE "x86_64-w64-mingw32" CACHE STRING "MinGW target triple")
set(MINGW_EXE_SUFFIX "" CACHE STRING "tool name suffix, e.g. -posix on Debian/Ubuntu")

set(CMAKE_C_COMPILER   "${MINGW_TRIPLE}-gcc${MINGW_EXE_SUFFIX}")
set(CMAKE_CXX_COMPILER "${MINGW_TRIPLE}-g++${MINGW_EXE_SUFFIX}")
set(CMAKE_RC_COMPILER  "${MINGW_TRIPLE}-windres")
set(CMAKE_AR           "${MINGW_TRIPLE}-ar")
set(CMAKE_RANLIB       "${MINGW_TRIPLE}-ranlib")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
