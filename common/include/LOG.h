#pragma once
#include <string>
#include <windows.h>

// 调试日志开关: 用常量而不是 #define DEBUG, 避免和构建系统/第三方库的 DEBUG 宏冲突
inline constexpr bool kLogDebug = false;

#define LOGDEBUG(...) do { if constexpr (kLogDebug) AppendToLog(__VA_ARGS__); } while (0)
#define LOGRPLDEBUG(...) do { if constexpr (kLogDebug) ReplaceCurrentLogLine(__VA_ARGS__); } while (0)

#define LOG(x) AppendToLog(x)
#define LOGRPL(x) ReplaceCurrentLogLine(x)

// 两个 exe 各自实现(wWinMain.cpp)
void AppendToLog(const std::wstring& text);
void ReplaceCurrentLogLine(const std::wstring& newText);

// 仅 SFXBG 实现, 用于询问解压密码
std::wstring ShowInputDialog(HWND parentWnd);
