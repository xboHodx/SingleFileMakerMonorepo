#pragma once
// 公共库(common/)自己的前置头。原来的两份 pch.h 里重复了一大段 STL 头文件提在这里。
//
// 为什么叫 prelude 而不是 pch: 在 MinGW/CMake 构建里它只是普通头文件, 并不是
// MSVC 的预编译头; 真正会被 target_precompile_headers 使用的仍是各项目的 pch.h。
//
// 注意: 只有 common/ 下的源文件和头文件直接 include 它。
// 各子项目的 pch.h 再 include 它, 然后补充自己额外需要的 Windows 头文件。

#ifndef UNICODE
#define UNICODE
#endif

#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

// ---- STL: 两个项目公共用到的部分 ----
#include <iostream>
#include <fstream>
#include <sstream>
#include <format>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <memory>
#include <optional>
#include <array>
#include <span>
#include <bit>
#include <utility>     // std::cmp_less / std::cmp_greater_equal
#include <algorithm>
#include <filesystem>
#include <functional>
#include <future>
#include <queue>
#include <mutex>
#include <thread>
#include <concepts>    // std::invocable
#include <syncstream>  // std::osyncstream / wosyncstream
#include <condition_variable>
#include <chrono>
#include <stdexcept>
#include <cstring>
#include <cctype>
#include <cstdint>
