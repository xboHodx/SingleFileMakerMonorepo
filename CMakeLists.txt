cmake_minimum_required(VERSION 3.20)
project(SingleFileMakerSuite LANGUAGES CXX)

# ---------------------------------------------------------------------------
# monorepo 顶层构建: 一个 build tree 同时产出
#   SFXBG.exe              <- 自解压 stub
#   SingleFileMaker.exe    <- 打包器
#   SingleFileMaker111.exe <- 打包器 + 尾部 version.res (等价于原来的 merge.cmd)
#
# 两个子项目共用 common/ 下的公共代码, 不再各自保存一份副本。
#
#   Linux -> Windows:  cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64.cmake
#   Windows + MSVC:    cmake -B build -G "Visual Studio 17 2022" -A x64
# ---------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(SFM_USE_PCH "MSVC 下启用 pch.h 预编译头" ON)
option(SFM_STATIC_RUNTIME "静态链接 C++ 运行时, 生成可直接分发的 exe" ON)

set(SFM_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(SFM_WIN_LIBS cabinet comctl32 ole32 shell32 shlwapi uuid)

# ------------------------------ 公共静态库 ----------------------------------
add_library(sfm_common STATIC
    common/src/AES_128_ECB.cpp     # encryptor + decryptor, 两个 exe 共用同一份实现
    common/src/Crc32.cpp           # 编译期生成的 CRC32 表 + 文件校验
    common/src/ThreadPool.cpp
    common/src/GbkAndWstring.cpp
)
target_include_directories(sfm_common PUBLIC ${SFM_ROOT}/common/include)

# 把 target 配成 Windows GUI 程序 (入口 wWinMain, 子系统 WINDOWS)
function(sfm_window_app target)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE)
    target_link_libraries(${target} PRIVATE sfm_common ${SFM_WIN_LIBS})
    set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE ON)
    if(MINGW)
        target_link_options(${target} PRIVATE -municode)
        if(SFM_STATIC_RUNTIME)
            target_link_options(${target} PRIVATE -static -static-libgcc -static-libstdc++)
        endif()
    elseif(MSVC)
        if(SFM_STATIC_RUNTIME)
            set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        endif()
        target_link_options(${target} PRIVATE /ENTRY:wWinMainCRTStartup)
    endif()
endfunction()

# ------------------------------ SFXBG (stub) --------------------------------
add_executable(SFXBG
    SFXBG/ConfigParser.cpp
    SFXBG/DeCompressor.cpp
    SFXBG/SFX.cpp
    SFXBG/Unpacker.cpp
    SFXBG/wWinMain.cpp
)
target_include_directories(SFXBG PRIVATE ${SFM_ROOT}/SFXBG)
sfm_window_app(SFXBG)
if(MSVC AND SFM_USE_PCH)
    target_precompile_headers(SFXBG PRIVATE ${SFM_ROOT}/SFXBG/pch.h)
endif()

# --------------------------- SingleFileMaker (packer) -----------------------
add_executable(SingleFileMaker
    SingleFileMaker/ChangeIco.cpp
    SingleFileMaker/ChangeVersion.cpp
    SingleFileMaker/Compressor.cpp
    SingleFileMaker/Packer.cpp
    SingleFileMaker/SingleFileMaker.cpp
    SingleFileMaker/wWinMain.cpp
)
target_include_directories(SingleFileMaker PRIVATE ${SFM_ROOT}/SingleFileMaker)
sfm_window_app(SingleFileMaker)
if(MSVC AND SFM_USE_PCH)
    target_precompile_headers(SingleFileMaker PRIVATE ${SFM_ROOT}/SingleFileMaker/pch.h)
endif()

# ------------------------- 打包步骤 (原 merge.cmd) ---------------------------
# 1) 两个 exe 必须放在同一目录才能互相配合 (打包器运行时读同目录的 SFXBG.exe)
add_custom_command(TARGET SingleFileMaker POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SFXBG> $<TARGET_FILE_DIR:SingleFileMaker>
    COMMENT "copy SFXBG.exe next to SingleFileMaker.exe"
)

# 2) SingleFileMaker.exe + split.txt + version.res => SingleFileMaker111.exe
#    cmake -E cat 输出到 OUTPUT_FILE, 二进制安全 (替代 copy /b)
#
#    BYPRODUCTS 告诉 CMake "这是顺带生成的文件", 这样 make/ninja clean 才会删掉它。
#    注意: BYPRODUCTS 不支持生成器表达式, 且多配置生成器(VS)下产物在 build/<Config>/,
#    这里只对单配置生成器(Makefiles/Ninja)声明。
set(SFM_MERGED_EXE ${CMAKE_CURRENT_BINARY_DIR}/SingleFileMaker111.exe)
set(SFM_MERGED_BYPRODUCTS "")
if(NOT CMAKE_CONFIGURATION_TYPES)
    set(SFM_MERGED_BYPRODUCTS BYPRODUCTS ${SFM_MERGED_EXE})
endif()

add_custom_command(TARGET SingleFileMaker POST_BUILD
    COMMAND ${CMAKE_COMMAND}
            -DEXE=$<TARGET_FILE:SingleFileMaker>
            -DSPLIT=${SFM_ROOT}/SingleFileMaker/split.txt
            -DRES=${SFM_ROOT}/SingleFileMaker/version.res
            -DOUT=$<TARGET_FILE_DIR:SingleFileMaker>/SingleFileMaker111.exe
            -P ${SFM_ROOT}/cmake/append_version_res.cmake
    ${SFM_MERGED_BYPRODUCTS}
    COMMENT "append split.txt + version.res -> SingleFileMaker111.exe"
)
