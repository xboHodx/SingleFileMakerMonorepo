#include "pch.h"

#include "SFX.h"
#include "LOG.h"

constexpr int ID_EDIT_LOG = 1001;
constexpr int ID_EDIT_INPUT = 2001;

HFONT hFont = nullptr;
HWND hEditLog = nullptr;
HWND hEdit = nullptr;

// 主窗口过程
LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// 输入对话框窗口过程
LRESULT CALLBACK InputDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// 创建并显示输入对话框（模态）
std::wstring ShowInputDialog(HWND parentWnd);

// 主入口
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    constexpr wchar_t CLASS_NAME[] = L"LogWindow";

    WNDCLASSW wc{
        .lpfnWndProc = WindowProc,
        .hInstance = hInstance,
        .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1),
        .lpszClassName = CLASS_NAME,
    };
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"不要关闭这个窗口",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 500, 300,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) return 0;

    SendMessage(hwnd, WM_SETFONT, (WPARAM)hFont, TRUE);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    SFX sfx;
    sfx.depackTheSingleFile();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return 0;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
	    {
	        hFont = CreateFontW(
	            17, 0, 0, 0,
	            FW_NORMAL, // 或 FW_BOLD（加粗）
	            FALSE, FALSE, FALSE,
	            GB2312_CHARSET, // 推荐用于中文黑体
	            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
	            DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
	            L"SimHei"
	        );

		    hEditLog = CreateWindowExW(
				WS_EX_CLIENTEDGE, L"EDIT", L"",
				WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
				10, 10, 460, 240,
				hwnd, (HMENU)ID_EDIT_LOG, GetModuleHandleW(nullptr), nullptr
			);

    		SendMessage(hEditLog, WM_SETFONT, (WPARAM)hFont, TRUE);

    		AppendToLog(L"程序已启动。\r\n");
    		return 0;
	    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK InputDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static std::wstring* pResult = nullptr;

    switch (msg) {
        {
	    case WM_CREATE:
	        pResult = reinterpret_cast<std::wstring*>(((LPCREATESTRUCT)lParam)->lpCreateParams);

	        HWND hTS1 = CreateWindowW(L"STATIC", L"请输入内容：",
	            WS_CHILD | WS_VISIBLE,
	            10, 10, 200, 20,
	            hwnd, nullptr, nullptr, nullptr);

	        hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
	            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
	            10, 35, 260, 25,
	            hwnd, (HMENU)ID_EDIT_INPUT, nullptr, nullptr);

	        HWND hBottonC = CreateWindowW(L"BUTTON", L"确定",
	            WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
	            100, 70, 80, 30,
	            hwnd, (HMENU)IDOK, nullptr, nullptr);

	        SendMessage(hTS1, WM_SETFONT, (WPARAM)hFont, TRUE);
	        SendMessage(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
	        SendMessage(hBottonC, WM_SETFONT, (WPARAM)hFont, TRUE);

	        return 0;
        }

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK) {
            wchar_t buffer[256] = {};
            GetWindowTextW(hEdit, buffer, 256);
            if (pResult) *pResult = buffer;
            DestroyWindow(hwnd);
            return 0;
        }
        break;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

std::wstring ShowInputDialog(HWND parentWnd) {
    std::wstring result;

    constexpr wchar_t INPUT_CLASS_NAME[] = L"InputDialogWindow";

    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{
            .lpfnWndProc = InputDialogProc,
            .hInstance = GetModuleHandleW(nullptr),
            .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1),
            .lpszClassName = INPUT_CLASS_NAME,
        };
        RegisterClassW(&wc);
        registered = true;
    }

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, INPUT_CLASS_NAME, L"输入",
        WS_OVERLAPPED | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 300, 150,
        parentWnd, nullptr, GetModuleHandleW(nullptr), &result
    );

    if (!hDlg) {
        MessageBoxW(parentWnd, L"无法创建对话框", L"错误", MB_ICONERROR);
        return L"";
    }

    EnableWindow(parentWnd, FALSE);
    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);

    MSG msg{};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(parentWnd, TRUE);
    SetActiveWindow(parentWnd);

    return result;
}

// 向日志添加信息
void AppendToLog(const wstring& message)
{
    HWND hEdit = hEditLog;
    if (!hEdit) return;

    // 获取当前日志内容长度
    int length = GetWindowTextLength(hEdit);

    // 设置选择区域为文本末尾
    SendMessage(hEdit, EM_SETSEL, (WPARAM)length, (LPARAM)length);

    // 添加新日志
    SendMessage(hEdit, EM_REPLACESEL, FALSE, (LPARAM)message.c_str());

    // 滚动到末尾
    SendMessage(hEdit, EM_SCROLLCARET, 0, 0);
}

void ReplaceCurrentLogLine(const std::wstring& newText)
{
    HWND hEdit = hEditLog;

    // 获取光标位置
    DWORD start = 0, end = 0;
    SendMessage(hEdit, EM_GETSEL, (WPARAM)&start, (LPARAM)&end);

    // 获取当前行号
    int lineIndex = SendMessage(hEdit, EM_LINEFROMCHAR, start, 0);

    // 获取该行起始字符索引
    int lineStart = SendMessage(hEdit, EM_LINEINDEX, lineIndex, 0);

    // 获取该行长度
    int lineLength = SendMessage(hEdit, EM_LINELENGTH, lineStart, 0);

    // 计算下一行起始索引（用于包含换行符）
    int nextLineStart = SendMessage(hEdit, EM_LINEINDEX, lineIndex + 1, 0);
    int selEnd = (nextLineStart != -1) ? nextLineStart : (lineStart + lineLength);

    // 选中整行（包含换行符）
    SendMessage(hEdit, EM_SETSEL, lineStart, selEnd);

    // 替换为新文本
    SendMessage(hEdit, EM_REPLACESEL, TRUE, (LPARAM)newText.c_str());
}