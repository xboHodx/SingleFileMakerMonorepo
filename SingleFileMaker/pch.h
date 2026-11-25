#pragma once
// SingleFileMaker 的前置头: 公共部分(win32 + STL + UNICODE)来自 common,
// 这里只补本项目额外需要的头文件。
// MSVC 下由 CMake 的 target_precompile_headers 当作预编译头使用。
#include "sfm_prelude.h"

// ---- 本项目额外需要 ----
#include <compressapi.h>   // Compression API (Cabinet.dll)
#include <commctrl.h>      // 标签页 / 控件
#include <shlobj.h>
#include <shobjidl.h>      // 文件选择对话框
#include <objbase.h>
