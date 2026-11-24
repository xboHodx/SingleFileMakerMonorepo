#pragma once
// 公共库的"预编译头": shared code 用到的头文件合集。
// 各子项目仍保留自己的 pch.h (里面可以 include 本文件)。
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <memory>
#include <optional>
#include <array>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <future>
#include <queue>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <chrono>
#include <stdexcept>
#include <cstring>
#include <cstdint>
