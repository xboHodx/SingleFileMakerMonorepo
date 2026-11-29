# SingleFileMaker Suite

把「一个文件夹 / 一个文件」打包成单个自解压 exe 的工具集，由两个可执行文件协作完成：

| 产物 | 作用 |
|---|---|
| `SFXBG.exe` | 自解压 stub，会被拼到生成物头部，运行时释放文件并执行配置里的命令 |
| `SingleFileMaker.exe` | 图形界面打包器：切分 → 压缩 → 加密 → 拼接 |
| `SingleFileMaker111.exe` | 打包器 + 尾部 `version.res`（原来靠 `merge.cmd` 里的 `copy /b` 生成） |

两个 exe 必须在同一目录：打包器运行时会读取同目录的 `SFXBG.exe` 并改写它的图标/版本信息。

> **历史仓库**：本仓库由下面两个旧仓库合并而来，旧仓库均已**归档（只读）**，仅作历史参考：
> - [xboHodx/SFXBG](https://github.com/xboHodx/SFXBG) —— 自解压 stub
> - [xboHodx/SingleFileMaker](https://github.com/xboHodx/SingleFileMaker) —— 打包器
>
> 新代码、issue 与 PR 请一律提交到本仓库。

## 目录结构

```
.
├── CMakeLists.txt                 # ★ 顶层构建：一次产出 3 个 exe
├── build.sh                       # Linux 交叉编译入口
├── xmake.lua                      # 等价的 xmake 工程（未实测，见文末）
├── cmake/
│   ├── toolchains/mingw-w64.cmake # Linux -> Windows 交叉编译工具链
│   └── append_version_res.cmake   # 替代 merge.cmd 的二进制拼接
├── common/                        # ★ 两个子项目共用的代码（唯一一份）
│   ├── include/{AES_128_ECB.h, Binary.h, Crc32.h, ThreadPool.h, GbkAndWstring.h, LOG.h, sfm_prelude.h}
│   └── src/{AES_128_ECB.cpp, Crc32.cpp, ThreadPool.cpp, GbkAndWstring.cpp}
├── SFXBG/                         # 自解压 stub 侧源码
└── SingleFileMaker/               # 打包器侧源码（含 split.txt / version.res）
```

`common/` 里的东西是两边共用的唯一副本：`AES_128_ECB.cpp` 同时含 `encryptor`
（打包端）和 `decryptor`（解包端），`ThreadPool` / `GbkAndWstring` / `LOG.h` 也是同一份。
`pch.h` 不共享——两边的 include 需求本来就不一样，各自由 `target_precompile_headers` 处理。

## 构建

### Linux / macOS 上交叉编译到 Windows（推荐，已验证）

```bash
# Debian/Ubuntu 有 root:
sudo apt install g++-mingw-w64-x86-64 mingw-w64 cmake ninja-build

# 没有 root 也可以：把 ubuntu 源里的 deb 解包到某个前缀，然后把 <prefix>/usr/bin 加进 PATH
#   mingw-w64-common, mingw-w64-x86-64-dev, gcc-mingw-w64-x86-64-posix,
#   g++-mingw-w64-x86-64-posix, gcc-mingw-w64-base, binutils-mingw-w64-x86-64

./build.sh
```

`build.sh` 等价于：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DMINGW_EXE_SUFFIX=-posix \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64.cmake
cmake --build build -j
```

非 Debian 系（MSYS2 等）编译器不带 `-posix` 后缀时，加 `MINGW_EXE_SUFFIX= ./build.sh`。

### Windows + MSVC（同样走 CMake）

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

原来的 `.sln / .vcxproj` 已删除，MSVC 构建也统一由 CMake 驱动
（`/SUBSYSTEM:WINDOWS`、`/ENTRY:wWinMainCRTStartup`、`MSVC_RUNTIME_LIBRARY=MultiThreaded`）。

## 实测结果（Ubuntu 24.04 + MinGW-w64 GCC 13.2 + CMake 3.30.5）

```
SFXBG.exe              3 724 576 B   Cabinet/GDI32/KERNEL32/msvcrt/ole32/SHELL32/USER32
SingleFileMaker.exe    3 708 969 B   Cabinet/COMCTL32/GDI32/KERNEL32/msvcrt/ole32/USER32
SingleFileMaker111.exe 3 713 588 B   = exe + split.txt + version.res（逐字节比对通过）
PE: i386:x86-64，入口 wWinMainCRTStartup，不依赖 libstdc++/libwinpthread
```

体积提示：静态链接 libstdc++ 后 stub 约 3.7 MB（代码用了 `std::wcout/wcerr`）。
加 `-Os -ffunction-sections -fdata-sections -Wl,--gc-sections -s` 可降到约 1.26 MB。
stub 会被拼进每个生成物，若在意体积可考虑把 `std::wcout/cerr` 换成 `WriteConsoleW`
或 MSVC 动态 CRT 构建。

## 与原两个仓库的差异

1. 合并为本仓库：[SFXBG](https://github.com/xboHodx/SFXBG) 与
   [SingleFileMaker](https://github.com/xboHodx/SingleFileMaker) 的源码从各自仓库的嵌套目录
   （`SFXBG/SFXBG/`、`SingleFileMaker/SingleFileMaker/`）扁平化到目录根，
   公共代码上收到 `common/`。
2. 删除 `.sln / .vcxproj / .vcxproj.filters / pch.cpp`，构建只保留 CMake。
3. 为 GCC/MinGW 做的可移植性修改（共 34 处）：
   - `<Windows.h>` → `<windows.h>`、`<Shlobj.h>` → `<shlobj.h>`（MinGW 头文件区分大小写）
   - 33 处 `fstream(wstring)`（MSVC 扩展）→ `std::ifstream f(std::filesystem::path(w), mode)`
   - `Unpacker.cpp` 的 `min(a, b)`（原依赖 `windows.h` 宏）→ `std::min<size_t>`
   - `UNICODE` / `_UNICODE` 改由构建系统定义（`SingleFileMaker/pch.h` 原来没定义）
4. 源码编码统一为 UTF-8（原来 GBK / UTF-8 / UTF-8-BOM 混用）。

## 使用方法

1. 启动 `SingleFileMaker.exe`（与 `SFXBG.exe` 同目录）
2. 填输出文件名（要带 `.exe`），点「开始」
3. 生成出来的 exe 双击即可自解压并执行配置里的命令

### 环境变量参照表

如无特殊说明，以下环境变量都是 Windows 系统中资源管理器可以打开的：

```
%SystemRoot% = %WinDir%          = 系统分区:\Windows
%TEMP% = %TMP%                   = 系统分区:\Users\用户名\AppData\Local\Temp
%SystemDrive% = %HOMEDRIVE%      = 系统分区:\
%ProgramFiles(x86)%              = 系统分区:\Program Files (x86)
%ProgramFiles%                   = 系统分区:\Program Files（可能被重定向到 x86）
%ProgramW6432%                   = 系统分区:\Program Files
%ProgramData% = %ALLUSERSPROFILE% = 系统分区:\ProgramData
%APPDATA%                        = 系统分区:\Users\用户名\AppData\Roaming
%LOCALAPPDATA%                   = 系统分区:\Users\用户名\AppData\Local
%DriverData%                     = 系统分区:\Windows\System32\Drivers\DriverData
%USERPROFILE%                    = 系统分区:\Users\用户名\
%UserDesktop%                    = 系统分区:\Users\用户名\Desktop
%MyDocuments%                    = 系统分区:\Users\用户名\Documents
%S%                              = 文件自身所在位置
```

## 已知事项

- 本机（Linux）只验证到「编译 + 链接 + PE 结构正确」；自解压流程（写 `%TEMP%`、
  `UpdateResourceW`、`ShellExecuteExW`）需要在 Windows 上跑一次。
- `xmake.lua` 与 CMake 版同构（`sfm_common` 静态库 + 两个 binary + `after_build` 里
  Lua 二进制拼接），但**未实测**：编写时所在沙箱访问不到 xmake 官方 release。
