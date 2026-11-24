#pragma once
#include <string>
#include <windows.h>

#define DEBUG 0

#if DEBUG == 1
#define LOGDEBUG(x) AppendToLog(x)
#define LOGRPLDEBUG(x) ReplaceCurrentLogLine(x)
#else
#define LOGDEBUG(x)
#define LOGRPLDEBUG(x)
#endif

#define LOG(x) AppendToLog(x)
#define LOGRPL(x) ReplaceCurrentLogLine(x)

// 两个 exe 各自实现(wWinMain.cpp)
void AppendToLog(const std::wstring& text);
void ReplaceCurrentLogLine(const std::wstring& newText);

// 仅 SFXBG 实现, 用于询问解压密码
std::wstring ShowInputDialog(HWND parentWnd);
