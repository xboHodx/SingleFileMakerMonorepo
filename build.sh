#!/usr/bin/env bash
# 在 Linux 上交叉编译出 Windows 版 SFXBG.exe / SingleFileMaker.exe / SingleFileMaker111.exe
#
# 依赖: mingw-w64 (x86_64-w64-mingw32-g++), cmake >= 3.20, 可选 ninja
#   Debian/Ubuntu: sudo apt install g++-mingw-w64-x86-64 mingw-w64 cmake ninja-build
#
# 用法:
#   ./build.sh                 # Debian/Ubuntu 的 -posix 变体自动探测
#   MINGW_EXE_SUFFIX= ./build.sh   # 其他发行版 / MSYS2 的普通命名
set -euo pipefail
cd "$(dirname "$0")"

SUFFIX="${MINGW_EXE_SUFFIX-}"
if [ -z "${MINGW_EXE_SUFFIX+x}" ]; then
    if command -v x86_64-w64-mingw32-g++-posix >/dev/null 2>&1; then
        SUFFIX="-posix"
    fi
fi

GEN=""
command -v ninja >/dev/null 2>&1 && GEN="-G Ninja"

cmake -S . -B build ${GEN} \
      -DCMAKE_BUILD_TYPE=Release \
      -DMINGW_EXE_SUFFIX="${SUFFIX}" \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64.cmake

cmake --build build -j"$(nproc)"

echo
echo "产物:"
ls -l build/*.exe
