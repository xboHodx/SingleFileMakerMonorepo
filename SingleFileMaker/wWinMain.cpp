#include "pch.h"

#include "SingleFileMaker.h"
#include "GbkAndWstring.h"
#include "Win32Macro.h"
#include "LOG.h"

#pragma comment(lib, "Comctl32.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "cabinet.lib")

// 全局句柄
HWND g_hTabCtrl = NULL;
HWND g_hConfigPage = NULL;  // 配置文件生成器页面
HWND g_hConfigTabCtrl = NULL;  // 配置文件生成器内的Tab控件
HWND g_hPrePage = NULL;
HWND g_hRuntimePage = NULL;
HWND g_hPostPage = NULL;
HWND g_hSingleFilePage = NULL;
HWND g_hLogEdit = NULL;
HFONT hFont = NULL; // 字体句柄

std::map<int, HWND> g_Controls;

// 函数声明
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK SingleFilePageProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK ConfigPageProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

HWND CreateLabel(HWND parent, int x, int y, int width, int height, LPCWSTR text, DWORD style, int id);
HWND CreateEdit(HWND parent, int x, int y, int width, int height, LPCWSTR text, DWORD style, int id);
HWND CreateButton(HWND parent, int x, int y, int width, int height, LPCWSTR text, DWORD style, int id);
HWND CreateCheckBox(HWND parent, int x, int y, int width, int height, LPCWSTR text, BOOL checked, int id);

void CreateTabPages(HWND hwnd);
void InitializeTabControl(HWND hwnd);
void ShowTabPage(int index);
void SaveConfigToFile(HWND hwnd);
std::wstring GetControlText(int controlId);
std::optional<std::wstring> ShowFileOrFolderDialog(HWND hwndOwner, bool pickFolder);

int CALLBACK wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPWSTR lpCmdLine, _In_ int nCmdShow)
{
    // 初始化通用控件
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icc.dwICC = ICC_TAB_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    // 注册窗口类
    WNDCLASSEX wc = { 0 };
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"ConfigGeneratorClass";

    if (!RegisterClassEx(&wc))
    {
        MessageBox(NULL, L"窗口注册失败！", L"错误", MB_ICONERROR);
        return 1;
    }

    // 计算居中窗口的位置
    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    int windowWidth = 800;
    int windowHeight = 700;
    int x = (screenWidth - windowWidth) / 2;
    int y = (screenHeight - windowHeight) / 2;

    // 创建主窗口 - 修改窗口标题
    HWND hwnd = CreateWindow(
        L"ConfigGeneratorClass",
        L"单文件制作工具",
        WS_OVERLAPPEDWINDOW,
        x, y, windowWidth, windowHeight,
        NULL, NULL, hInstance, NULL);

    if (!hwnd)
    {
        MessageBox(NULL, L"窗口创建失败！", L"错误", MB_ICONERROR);
        return 1;
    }

    // 显示窗口
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    // 消息循环
    MSG msg = { 0 };
    while (GetMessage(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CREATE:
        // 创建标签控件和页面
        InitializeTabControl(hwnd);
        CreateTabPages(hwnd);

        // 创建日志显示区域
        g_hLogEdit = CreateEdit(hwnd, 10, 520, 780, 90, L"", WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL, ID_LOG_EDIT);
        // 为日志控件设置字体
        SendMessage(g_hLogEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

        // 默认显示第一个标签页
        ShowTabPage(0);
        AppendToLog(L"欢迎使用单文件制作工具，请选择需要的功能。");
        return 0;

    case WM_NOTIFY:
    {
        LPNMHDR pnmh = (LPNMHDR)lParam;
        if (pnmh->idFrom == ID_TAB_CONTROL && pnmh->code == TCN_SELCHANGE)
        {
            int iPage = TabCtrl_GetCurSel(g_hTabCtrl);
            ShowTabPage(iPage);
        }
        return 0;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case ID_SAVE_BUTTON:
            SaveConfigToFile(hwnd);
            return 0;

        case ID_START_BUTTON:
        {
            // 获取所选择的文件/文件夹
            HWND hSelected = g_Controls[ID_SINGLEFILE_EDIT_SELECTED];
            int len = GetWindowTextLength(hSelected);
            if (len == 0)
            {
                MessageBox(hwnd, L"请先选择文件或文件夹！", L"提示", MB_ICONINFORMATION);
                return 0;
            }

            // 获取输出文件名
            HWND hOutputName = g_Controls[ID_SINGLEFILE_EDIT_OUTPUTNAME];
            len = GetWindowTextLength(hOutputName);
            if (len == 0)
            {
                MessageBox(hwnd, L"请输入输出文件名！", L"提示", MB_ICONINFORMATION);
                return 0;
            }

            // 获取压缩方式
            int compressIndex = SendMessage(g_Controls[ID_SINGLEFILE_COMBOX_CMPTYPE], CB_GETCURSEL, 0, 0);

            // 获取加密方式
            int encryptionIndex = SendMessage(g_Controls[ID_SINGLEFILE_COMBOX_ENCRYPT], CB_GETCURSEL, 0, 0);

            // 这里暂时不实现实际的打包功能，只显示选择的信息
            std::wstring msg = L"开始制作单文件...\r\n";

            // 获取制作路径
            std::vector<wchar_t> pathBuffer(MAX_PATH, L'\0');
            GetWindowText(hSelected, pathBuffer.data(), MAX_PATH);
            msg += L"选择的路径: ";
            msg += pathBuffer.data();
            msg += L"\r\n";

        	// 获取结果文件名
            std::vector<wchar_t> nameBuffer(MAX_PATH);
            GetWindowText(hOutputName, nameBuffer.data(), MAX_PATH);
            msg += L"输出文件名: ";
            msg += nameBuffer.data();
            msg += L"\r\n";

            // 获取加密方式文本
            vector<wchar_t> compressAlgoName(256);
            SendMessage(g_Controls[ID_SINGLEFILE_COMBOX_ENCRYPT], CB_GETLBTEXT, encryptionIndex, (LPARAM)compressAlgoName.data());
            msg += L"加密方式: ";
            msg += compressAlgoName.data();
            msg += L"\r\n";

            // 获取加密方式文本
            vector<wchar_t> encryptName(256);
            SendMessage(g_Controls[ID_SINGLEFILE_COMBOX_ENCRYPT], CB_GETLBTEXT, encryptionIndex, (LPARAM)encryptName.data());
            msg += L"加密方式: ";
            msg += encryptName.data();
            msg += L"\r\n";

            // 获取密钥文本
            std::vector<wchar_t> secretKeyBuffer(128);
            GetWindowText(g_Controls[ID_SINGLEFILE_EDIT_SECRETKEY], secretKeyBuffer.data(), 128);
            msg += L"密钥: ";
            msg += secretKeyBuffer.data();
            msg += L"\r\n";

            // 获取释放路径
            std::vector<wchar_t> releasePathBuffer(MAX_PATH, L'\0');
            GetWindowText(g_Controls[ID_RUNTIME_EDIT_RELEASEPATH], releasePathBuffer.data(), MAX_PATH);
            msg += L"选择的路径: ";
            msg += pathBuffer.data();
            msg += L"\r\n";

            AppendToLog(msg);

            SaveConfigToFile(hwnd);

			SingleFileMaker singleFileMaker(pathBuffer.data(), nameBuffer.data());
            singleFileMaker.setCmpAlgo(compressIndex + 2);
            if (encryptionIndex > 0){
	            if (GetWindowTextLength(g_Controls[ID_SINGLEFILE_EDIT_SECRETKEY]) == 0){
                    MessageBox(hwnd, L"请输入密钥！", L"提示", MB_ICONINFORMATION);
                    return 0;
	            }
				singleFileMaker.setEncryption(encryptionIndex, wstringToGbk(secretKeyBuffer.data()));
            }

			// 设置版本信息
            singleFileMaker.setVersionParams(0, GetControlText(ID_SINGLEFILE_EDIT_VS0));
			singleFileMaker.setVersionParams(1, GetControlText(ID_SINGLEFILE_EDIT_VS1));
            singleFileMaker.setVersionParams(4, GetControlText(ID_SINGLEFILE_EDIT_VS4));
            singleFileMaker.setVersionParams(5, GetControlText(ID_SINGLEFILE_EDIT_VS5));
            singleFileMaker.setVersionParams(6, GetControlText(ID_SINGLEFILE_EDIT_VS6));
            singleFileMaker.setVersionParams(7, GetControlText(ID_SINGLEFILE_EDIT_VS7));

			// 设置图标路径
            if (!GetControlText(ID_SINGLEFILE_EDIT_CHANGEICO).empty()){
                singleFileMaker.setIcoPath(GetControlText(ID_SINGLEFILE_EDIT_CHANGEICO));
            }

			// 制作!!
			singleFileMaker.makeSingleFile();

			// 删除 config.ini
            std::filesystem::remove(L"config.ini");

			// 显示完成消息
			MessageBox(hwnd, L"单文件制作完成！", L"提示", MB_ICONINFORMATION);
			return 0;
        }
        return 0;
        }
    }
    break;

    case WM_SIZE:
    {
        // 获取新的窗口尺寸
        int newWidth = LOWORD(lParam);
        int newHeight = HIWORD(lParam);

        // 调整保存按钮位置
        HWND hSaveButton = GetDlgItem(hwnd, ID_SAVE_BUTTON);
        if (hSaveButton)
        {
            SetWindowPos(hSaveButton, NULL,
                newWidth - 200, // 距离右边缘 200 像素
                newHeight - 50, // 距离底部 40 像素
                80, 30,         // 按钮宽度和高度
                SWP_NOZORDER);
        }

        // 调整开始按钮位置
        HWND hStartButton = GetDlgItem(hwnd, ID_START_BUTTON);
        if (hStartButton)
        {
            SetWindowPos(hStartButton, NULL,
                newWidth - 100, // 距离右边缘 100 像素
                newHeight - 50, // 距离底部 40 像素
                80, 30,         // 按钮宽度和高度
                SWP_NOZORDER);
        }

        // 调整日志显示区域大小
        if (g_hLogEdit)
        {
            SetWindowPos(g_hLogEdit, NULL,
                10, newHeight - 160, // 位置
                newWidth - 20, 90,   // 大小
                SWP_NOZORDER);
        }

        // 调整标签控件大小
        if (g_hTabCtrl)
            SetWindowPos(g_hTabCtrl, NULL, 10, 10, newWidth - 20, newHeight - 180, SWP_NOZORDER);

        // 调整标签页的大小
        if (g_hSingleFilePage)
            SetWindowPos(g_hSingleFilePage, NULL, 20, 40, newWidth - 40, newHeight - 220, SWP_NOZORDER);

        // 调整配置文件生成器页面大小
        if (g_hConfigPage)
        {
            SetWindowPos(g_hConfigPage, NULL, 20, 40, newWidth - 40, newHeight - 220, SWP_NOZORDER);

            // 调整配置文件生成器的子标签控件大小
            if (g_hConfigTabCtrl)
                SetWindowPos(g_hConfigTabCtrl, NULL, 10, 10, newWidth - 60, newHeight - 240, SWP_NOZORDER);

            // 调整子页面的大小
            int subPageWidth = newWidth - 100;
            int subPageHeight = newHeight - 280;

            if (g_hPrePage)
                SetWindowPos(g_hPrePage, NULL, 20, 40, subPageWidth, subPageHeight, SWP_NOZORDER);
            if (g_hRuntimePage)
                SetWindowPos(g_hRuntimePage, NULL, 20, 40, subPageWidth, subPageHeight, SWP_NOZORDER);
            if (g_hPostPage)
                SetWindowPos(g_hPostPage, NULL, 20, 40, subPageWidth, subPageHeight, SWP_NOZORDER);
        }
    }
    return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

// 单文件制作页面窗口过程
LRESULT CALLBACK SingleFilePageProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case ID_SINGLEFILE_BUTTON_SELECT:
        {
            // 获取选择类型 - 检查"文件夹"单选按钮是否被选中
            auto isFolder = (SendMessage(g_Controls[ID_SINGLEFILE_RADIO_FILE], BM_GETCHECK, 0, 0) == BST_CHECKED);

            // 根据选择类型显示文件或文件夹选择对话框
            auto selectedPathResult = ShowFileOrFolderDialog(GetParent(hwnd), isFolder);
            if (selectedPathResult) {
                // 显示所选路径
                SetWindowText(g_Controls[ID_SINGLEFILE_EDIT_SELECTED], selectedPathResult->c_str());

                // 向日志添加记录
                std::wstring msg = L"已选择" + std::wstring(isFolder ? L"文件夹: " : L"文件: ") + *selectedPathResult;
                AppendToLog(msg);
            }
        return 0;
        }
		case ID_SINGLEFILE_COMBOX_ENCRYPT:
            if (HIWORD(wParam) == CBN_SELCHANGE){
				int sel = SendMessageW(g_Controls[ID_SINGLEFILE_COMBOX_ENCRYPT], CB_GETCURSEL, 0, 0);
                if (sel == 0){
                    ShowWindow(g_Controls[ID_SINGLEFILE_STATIC_SECRETKEY], SW_HIDE);
                    ShowWindow(g_Controls[ID_SINGLEFILE_EDIT_SECRETKEY], SW_HIDE);
                }
                else{
                    ShowWindow(g_Controls[ID_SINGLEFILE_STATIC_SECRETKEY], SW_SHOW);
                    ShowWindow(g_Controls[ID_SINGLEFILE_EDIT_SECRETKEY], SW_SHOW);
                }
            }
        }
        break;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

// 配置文件生成器页面窗口过程
LRESULT CALLBACK ConfigPageProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_NOTIFY:
    {
        LPNMHDR pnmh = (LPNMHDR)lParam;
        if (pnmh->idFrom == ID_CONFIG_TAB_CONTROL && pnmh->code == TCN_SELCHANGE)
        {
            // 处理子标签页切换
            int iPage = TabCtrl_GetCurSel(g_hConfigTabCtrl);

            // 隐藏所有子页面
            ShowWindow(g_hPrePage, SW_HIDE);
            ShowWindow(g_hRuntimePage, SW_HIDE);
            ShowWindow(g_hPostPage, SW_HIDE);

            // 显示选中的子页面
            switch (iPage)
            {
            case 0: // 预执行
                ShowWindow(g_hPrePage, SW_SHOW);
                break;
            case 1: // 运行时
                ShowWindow(g_hRuntimePage, SW_SHOW);
                break;
            case 2: // 后执行
                ShowWindow(g_hPostPage, SW_SHOW);
                break;
            }
        }
        return 0;
    }
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

// 创建一个标签
HWND CreateLabel(HWND parent, int x, int y, int width, int height, LPCWSTR text, DWORD style, int id)
{
    HWND hLabel = CreateWindow(
        L"STATIC", text,
        WS_CHILD | WS_VISIBLE | style,
        x, y, width, height,
        parent, (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);

    g_Controls[id] = hLabel;
    return hLabel;
}

// 创建一个编辑框
HWND CreateEdit(HWND parent, int x, int y, int width, int height, LPCWSTR text, DWORD style, int id)
{
    HWND hEdit = CreateWindow(
        L"EDIT", text,
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | style,
        x, y, width, height,
        parent, (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);

    g_Controls[id] = hEdit;
    return hEdit;
}

// 创建一个按钮
HWND CreateButton(HWND parent, int x, int y, int width, int height, LPCWSTR text, DWORD style, int id)
{
    HWND hButton = CreateWindow(
        L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | style,
        x, y, width, height,
        parent, (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);

    g_Controls[id] = hButton;
    return hButton;
}

// 创建一个复选框
HWND CreateCheckBox(HWND parent, int x, int y, int width, int height, LPCWSTR text, BOOL checked, int id)
{
    HWND hCheck = CreateWindow(
        L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
        x, y, width, height,
        parent, (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);

    SendMessage(hCheck, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
    g_Controls[id] = hCheck;
    return hCheck;
}

// 初始化标签控件
void InitializeTabControl(HWND hwnd)
{
    g_hTabCtrl = CreateWindow(
        WC_TABCONTROL, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        10, 10, 780, 500,
        hwnd, (HMENU)ID_TAB_CONTROL, GetModuleHandle(NULL), NULL);

    TCITEM tie;
    tie.mask = TCIF_TEXT;

    // 添加主标签页
    tie.pszText = (LPWSTR)L"单文件制作";
    TabCtrl_InsertItem(g_hTabCtrl, 0, &tie);

    tie.pszText = (LPWSTR)L"配置文件生成器";
    TabCtrl_InsertItem(g_hTabCtrl, 1, &tie);
}

// 创建标签页内容
void CreateTabPages(HWND hwnd)
{
    // 获取标签控件的客户区位置
    RECT rc;
    GetClientRect(g_hTabCtrl, &rc);
    TabCtrl_AdjustRect(g_hTabCtrl, FALSE, &rc);

    // 注册单文件制作页面的窗口类
    WNDCLASSEX wcSingle = { 0 };
    wcSingle.cbSize = sizeof(WNDCLASSEX);
    wcSingle.lpfnWndProc = SingleFilePageProc;
    wcSingle.hInstance = GetModuleHandle(NULL);
    wcSingle.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcSingle.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wcSingle.lpszClassName = L"SingleFilePageClass";
    RegisterClassEx(&wcSingle);

    // 注册配置文件生成器页面的窗口类
    WNDCLASSEX wcConfig = { 0 };
    wcConfig.cbSize = sizeof(WNDCLASSEX);
    wcConfig.lpfnWndProc = ConfigPageProc;
    wcConfig.hInstance = GetModuleHandle(NULL);
    wcConfig.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcConfig.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wcConfig.lpszClassName = L"ConfigPageClass";
    RegisterClassEx(&wcConfig);

    // 创建"单文件制作"页面内容
    g_hSingleFilePage = CreateWindow(
        L"SingleFilePageClass", L"",
        WS_CHILD | WS_BORDER,
        20, 40, 760, 470,
        hwnd, NULL, GetModuleHandle(NULL), NULL);

    // 创建"配置文件生成器"页面
    g_hConfigPage = CreateWindow(
        L"ConfigPageClass", L"",
        WS_CHILD | WS_BORDER,
        20, 40, 760, 470,
        hwnd, NULL, GetModuleHandle(NULL), NULL);

    // 在配置文件生成器页面中创建子标签控件
    g_hConfigTabCtrl = CreateWindow(
        WC_TABCONTROL, L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        10, 10, 730, 440,
        g_hConfigPage, (HMENU)ID_CONFIG_TAB_CONTROL, GetModuleHandle(NULL), NULL);

    // 添加配置文件生成器的子标签页
    TCITEM configTie;
    configTie.mask = TCIF_TEXT;

    configTie.pszText = (LPWSTR)L"预执行";
    TabCtrl_InsertItem(g_hConfigTabCtrl, 0, &configTie);

    configTie.pszText = (LPWSTR)L"运行时";
    TabCtrl_InsertItem(g_hConfigTabCtrl, 1, &configTie);

    configTie.pszText = (LPWSTR)L"后执行";
    TabCtrl_InsertItem(g_hConfigTabCtrl, 2, &configTie);

    // 创建子页面，作为g_hConfigPage的子窗口
    g_hPrePage = CreateWindow(
        L"STATIC", L"",
        WS_CHILD | WS_BORDER | SS_LEFT,
        20, 40, 700, 400,
        g_hConfigPage, NULL, GetModuleHandle(NULL), NULL);

    g_hRuntimePage = CreateWindow(
        L"STATIC", L"",
        WS_CHILD | WS_BORDER | SS_LEFT,
        20, 40, 700, 400,
        g_hConfigPage, NULL, GetModuleHandle(NULL), NULL);

    g_hPostPage = CreateWindow(
        L"STATIC", L"",
        WS_CHILD | WS_BORDER | SS_LEFT,
        20, 40, 700, 400,
        g_hConfigPage, NULL, GetModuleHandle(NULL), NULL);

    // 创建主窗口底部的按钮
    // 保存配置按钮（放在窗口底部左侧）
    CreateButton(hwnd, 520, 620, 100, 30, L"保存配置", BS_DEFPUSHBUTTON, ID_SAVE_BUTTON);
    // 开始按钮（放在保存配置按钮右侧）
    CreateButton(hwnd, 640, 620, 100, 30, L"开始", BS_DEFPUSHBUTTON, ID_START_BUTTON);

    // ===== 单文件制作页面控件 =====
    hFont = CreateFont(
	    17, 0, 0, 0, 
	    FW_NORMAL, // 或 FW_BOLD（加粗）
	    FALSE, FALSE, FALSE, 
	    GB2312_CHARSET, // 推荐用于中文黑体
	    OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, 
	    DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, 
	    L"SimHei"
		);

    // 创建选择类型标签
    CreateLabel(g_hSingleFilePage, 20, 10, 160, 20,
        L"请选择文件或文件夹：", 0, ID_SINGLEFILE_STATIC_FILEORFOLDER);

    // 创建单选按钮
    HWND hRadioFile = CreateWindow(
        L"BUTTON", L"文件夹",
        WS_GROUP | WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON,
        20, 30, 80, 20,
        g_hSingleFilePage, (HMENU)ID_SINGLEFILE_RADIO_FILE,
        GetModuleHandle(NULL), NULL);

    g_Controls[ID_SINGLEFILE_RADIO_FILE] = hRadioFile;

    HWND hRadioFolder = CreateWindow(
        L"BUTTON", L"文件",
        WS_VISIBLE | WS_CHILD | BS_AUTORADIOBUTTON,
        100, 30, 80, 20,
        g_hSingleFilePage, (HMENU)ID_SINGLEFILE_RADIO_FOLDER,
        GetModuleHandle(NULL), NULL);

    g_Controls[ID_SINGLEFILE_RADIO_FOLDER] = hRadioFolder;

    // 默认选中文件夹
    SendMessage(hRadioFile, BM_SETCHECK, BST_CHECKED, 0);

    // 创建浏览按钮
    HWND hButtonSelect = CreateButton(g_hSingleFilePage, 20, 55, 100, 25, L"浏览位置", BS_DEFPUSHBUTTON, ID_SINGLEFILE_BUTTON_SELECT);

    // 创建显示选择路径的编辑框
    CreateEdit(g_hSingleFilePage, 20, 85, 700, 25, L"", WS_BORDER | ES_LEFT | ES_READONLY, ID_SINGLEFILE_EDIT_SELECTED);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_SELECTED], EM_LIMITTEXT, 1024, 0);

    // 创建输出文件名标签和编辑框
    CreateLabel(g_hSingleFilePage, 20, 130, 100, 20, L"输出文件名：", 0, ID_SINGLEFILE_STATIC_OUTPUTNAME);
    CreateEdit(g_hSingleFilePage, 20, 155, 700, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_OUTPUTNAME);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_OUTPUTNAME], EM_LIMITTEXT, 1024, 0);

    // 创建压缩方式标签和下拉框
    CreateLabel(g_hSingleFilePage, 20, 200, 150, 20, L"压缩方式：", 0, ID_SINGLEFILE_STATIC_CMPTYPE);

	HWND hComboBoxCMPTYPE = CreateWindow(
        L"COMBOBOX", NULL,
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        120, 200, 200, 100,
        g_hSingleFilePage, (HMENU)ID_SINGLEFILE_COMBOX_CMPTYPE,
        GetModuleHandle(NULL), NULL);
    g_Controls[ID_SINGLEFILE_COMBOX_CMPTYPE] = hComboBoxCMPTYPE;

    SendMessage(hComboBoxCMPTYPE, CB_ADDSTRING, 0, (LPARAM)L"MSZIP");
    SendMessage(hComboBoxCMPTYPE, CB_ADDSTRING, 0, (LPARAM)L"XPRESS");
    SendMessage(hComboBoxCMPTYPE, CB_ADDSTRING, 0, (LPARAM)L"使用哈夫曼编码的XPRESS");
    SendMessage(hComboBoxCMPTYPE, CB_ADDSTRING, 0, (LPARAM)L"LZMS");
    SendMessage(hComboBoxCMPTYPE, CB_SETCURSEL, 2, 0);

    // 创建加密方式标签和下拉框
    CreateLabel(g_hSingleFilePage, 20, 230, 150, 20, L"加密方式：", 0, ID_SINGLEFILE_STATIC_ENCRYPT);

    HWND hComboBoxEncrypt = CreateWindow(
        L"COMBOBOX", NULL,
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        120, 230, 200, 100,
        g_hSingleFilePage, (HMENU)ID_SINGLEFILE_COMBOX_ENCRYPT,
        GetModuleHandle(NULL), NULL);
    g_Controls[ID_SINGLEFILE_COMBOX_ENCRYPT] = hComboBoxEncrypt;

    SendMessage(hComboBoxEncrypt, CB_ADDSTRING, 0, (LPARAM)L"不加密");
    SendMessage(hComboBoxEncrypt, CB_ADDSTRING, 0, (LPARAM)L"AES_128_ECB");
    SendMessage(hComboBoxEncrypt, CB_SETCURSEL, 1, 0);

    // 创建密钥标签和编辑框
    CreateLabel(g_hSingleFilePage, 20, 260, 150, 20, L"密钥：", 0, ID_SINGLEFILE_STATIC_SECRETKEY);
    CreateEdit(g_hSingleFilePage, 120, 260, 200, 25, L"", WS_BORDER, ID_SINGLEFILE_EDIT_SECRETKEY);

    // 创建修改图标标签和编辑框
    CreateLabel(g_hSingleFilePage, 20, 290, 600, 20, L"新图标的路径: (不填则不修改)", 0, ID_SINGLEFILE_STATIC_CHANGEICO);
    CreateEdit(g_hSingleFilePage, 20, 315, 300, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_CHANGEICO);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_CHANGEICO], EM_LIMITTEXT, 1024, 0);

    // ===== 单文件制作页面-修改版本信息 =====
    CreateLabel(g_hSingleFilePage, 340, 200, 300, 20, L"= 修改版本信息 = (不填则为空)", 0, NULL);
    // Param0 - 公司
    CreateLabel(g_hSingleFilePage, 340, 230, 300, 20, L"公司: ", 0, ID_SINGLEFILE_STATIC_VS0);
    CreateEdit(g_hSingleFilePage, 440, 230, 200, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_VS0);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_VS1], EM_LIMITTEXT, 256, 0);
	// Param1 - 文件说明
    CreateLabel(g_hSingleFilePage, 340, 260, 300, 20, L"文件说明:", 0, ID_SINGLEFILE_STATIC_VS1);
    CreateEdit(g_hSingleFilePage, 440, 260, 200, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_VS1);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_VS1], EM_LIMITTEXT, 256, 0);
    // Param4 - 版权
    CreateLabel(g_hSingleFilePage, 340, 290, 300, 20, L"版权:", 0, ID_SINGLEFILE_STATIC_VS4);
    CreateEdit(g_hSingleFilePage, 440, 290, 200, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_VS4);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_VS4], EM_LIMITTEXT, 256, 0);
    // Param5 - 原始文件名
    CreateLabel(g_hSingleFilePage, 340, 320, 300, 20, L"原始文件名:", 0, ID_SINGLEFILE_STATIC_VS5);
    CreateEdit(g_hSingleFilePage, 440, 320, 200, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_VS5);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_VS5], EM_LIMITTEXT, 256, 0);
    // Param6 - 产品名称
    CreateLabel(g_hSingleFilePage, 340, 350, 300, 20, L"产品名称:", 0, ID_SINGLEFILE_STATIC_VS6);
    CreateEdit(g_hSingleFilePage, 440, 350, 200, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_VS6);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_VS6], EM_LIMITTEXT, 256, 0);
    // Param7 - 产品版本
    CreateLabel(g_hSingleFilePage, 340, 380, 300, 20, L"产品版本:", 0, ID_SINGLEFILE_STATIC_VS7);
    CreateEdit(g_hSingleFilePage, 440, 380, 200, 25, L"", WS_BORDER | ES_LEFT, ID_SINGLEFILE_EDIT_VS7);
    SendMessage(g_Controls[ID_SINGLEFILE_EDIT_VS7], EM_LIMITTEXT, 256, 0);

    // ===== 预执行页面控件 =====
    // EXEC
    CreateLabel(g_hPrePage, 10, 10, 700, 20,
        L"预执行启动文件（逗号分隔，支持前导符号：$等待结束，!静默启动，*管理员权限）",
        0, ID_PRE_EXEC_LABEL);
    CreateEdit(g_hPrePage, 10, 35, 700, 25, L"", WS_BORDER, ID_PRE_EXEC_EDIT);

    // KILL
    CreateLabel(g_hPrePage, 10, 70, 700, 20,
        L"预执行杀死进程（逗号分隔，输入进程名如notepad.exe）",
        0, ID_PRE_KILL_LABEL);
    CreateEdit(g_hPrePage, 10, 95, 700, 25, L"", WS_BORDER, ID_PRE_KILL_EDIT);

    // MOVE
    CreateLabel(g_hPrePage, 10, 130, 700, 20,
        L"预执行移动文件（格式：源路径>目标路径，多个用逗号分隔）",
        0, ID_PRE_MOVE_LABEL);
    CreateEdit(g_hPrePage, 10, 155, 700, 25, L"", WS_BORDER, ID_PRE_MOVE_EDIT);

    // DEL
    CreateLabel(g_hPrePage, 10, 190, 700, 20,
        L"预执行删除文件或文件夹（逗号分隔）",
        0, ID_PRE_DEL_LABEL);
    CreateEdit(g_hPrePage, 10, 215, 700, 25, L"", WS_BORDER, ID_PRE_DEL_EDIT);

    // WEB
    CreateLabel(g_hPrePage, 10, 250, 700, 20,
        L"预执行打开网页（逗号分隔）",
        0, ID_PRE_WEB_LABEL);
    CreateEdit(g_hPrePage, 10, 275, 700, 25, L"", WS_BORDER, ID_PRE_WEB_EDIT);

    // ===== 运行时页面控件 =====
    // MAINEXE
    CreateLabel(g_hRuntimePage, 10, 10, 700, 20,
        L"主执行文件（程序运行时将启动此文件并等待其结束）",
        0, ID_RUNTIME_MAINEXE_LABEL);
    CreateEdit(g_hRuntimePage, 10, 35, 700, 25, L"", WS_BORDER, ID_RUNTIME_MAINEXE_EDIT);

    // ICO
    CreateLabel(g_hRuntimePage, 10, 70, 220, 20,
        L"是否创建桌面快捷方式",
        0, ID_RUNTIME_ICO_LABEL);
    CreateCheckBox(g_hRuntimePage, 230, 70, 20, 20, L"", FALSE, ID_RUNTIME_ICO_CHECK);

    // STARTMENU
    CreateLabel(g_hRuntimePage, 10, 100, 220, 20,
        L"是否创建开始菜单快捷方式",
        0, ID_RUNTIME_STARTMENU_LABEL);
    CreateCheckBox(g_hRuntimePage, 230, 100, 20, 20, L"", FALSE, ID_RUNTIME_STARTMENU_CHECK);

    // 创建释放路径标签和编辑框
    CreateLabel(g_hRuntimePage, 10, 150, 700, 20, L"释放路径：（默认释放到%TEMP%, 释放到自解压文件所在目录填%S%）", 0, ID_RUNTIME_STATIC_RELEASEPATH);
    CreateEdit(g_hRuntimePage, 10, 175, 700, 25, L"", WS_BORDER, ID_RUNTIME_EDIT_RELEASEPATH);

    // ===== 后执行页面控件 =====
    // EXEC
    CreateLabel(g_hPostPage, 10, 10, 700, 20,
        L"后执行启动文件（逗号分隔，支持前导符号：$等待结束，!静默启动，*管理员权限）",
        0, ID_POST_EXEC_LABEL);
    CreateEdit(g_hPostPage, 10, 35, 700, 25, L"", WS_BORDER, ID_POST_EXEC_EDIT);

    // KILL
    CreateLabel(g_hPostPage, 10, 70, 700, 20,
        L"后执行杀死进程（逗号分隔，输入进程名如notepad.exe）",
        0, ID_POST_KILL_LABEL);
    CreateEdit(g_hPostPage, 10, 95, 700, 25, L"", WS_BORDER, ID_POST_KILL_EDIT);

    // MOVE
    CreateLabel(g_hPostPage, 10, 130, 700, 20,
        L"后执行移动文件（格式：源路径>目标路径，多个用逗号分隔）",
        0, ID_POST_MOVE_LABEL);
    CreateEdit(g_hPostPage, 10, 155, 700, 25, L"", WS_BORDER, ID_POST_MOVE_EDIT);

    // DEL
    CreateLabel(g_hPostPage, 10, 190, 700, 20,
        L"后执行删除文件或文件夹（逗号分隔）",
        0, ID_POST_DEL_LABEL);
    CreateEdit(g_hPostPage, 10, 215, 700, 25, L"", WS_BORDER, ID_POST_DEL_EDIT);

    // WEB
    CreateLabel(g_hPostPage, 10, 250, 700, 20,
        L"后执行打开网页（逗号分隔）",
        0, ID_POST_WEB_LABEL);
    CreateEdit(g_hPostPage, 10, 275, 700, 25, L"", WS_BORDER, ID_POST_WEB_EDIT);

    // 为所有控件设置黑体字体
    for (const auto& pair : g_Controls) {
        SendMessage(pair.second, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
    
    // 为Tab控件设置字体
    SendMessage(g_hTabCtrl, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(g_hConfigTabCtrl, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // 为单选按钮设置字体
    SendMessage(hRadioFile, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(hRadioFolder, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // 为下拉框设置字体
    SendMessage(hComboBoxCMPTYPE, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(hComboBoxEncrypt, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // 为日志控件设置字体
    SendMessage(g_hLogEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
}

// 显示指定的标签页
void ShowTabPage(int index)
{
    // 隐藏所有页面
    ShowWindow(g_hSingleFilePage, SW_HIDE);
    ShowWindow(g_hConfigPage, SW_HIDE);

    // 显示选中的页面
    switch (index)
    {
    case 0: // 单文件制作
        ShowWindow(g_hSingleFilePage, SW_SHOW);
        ShowWindow(g_hPrePage, SW_HIDE);
        ShowWindow(g_hRuntimePage, SW_HIDE);
        ShowWindow(g_hPostPage, SW_HIDE);
        break;
    case 1: // 配置文件生成器
        ShowWindow(g_hConfigPage, SW_SHOW);
        // 默认显示第一个子标签页
        TabCtrl_SetCurSel(g_hConfigTabCtrl, 0);
        // 显示第一个子页面
        ShowWindow(g_hPrePage, SW_SHOW);
        ShowWindow(g_hRuntimePage, SW_HIDE);
        ShowWindow(g_hPostPage, SW_HIDE);
        break;
    }
}

// 向日志添加信息
void AppendToLog(const wstring &message)
{
    HWND hEdit = g_hLogEdit;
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
	HWND hEdit = g_hLogEdit;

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


// 获取控件文本
std::wstring GetControlText(int controlId)
{
    if (g_Controls.count(controlId) == 0)
        return L"";

    HWND hControl = g_Controls[controlId];
    int length = GetWindowTextLength(hControl);
    if (length == 0)
        return L"";

    std::vector<wchar_t> buffer(length + 1);
    GetWindowText(hControl, buffer.data(), length + 1);
    return std::wstring(buffer.data());
}

// 保存配置到文件
void SaveConfigToFile(HWND hwnd)
{
    // 创建INI文件内容
    std::wstringstream configContent;

    // PRE 节区
    configContent << L"[PRE]\n";
    configContent << L"EXEC=" << GetControlText(ID_PRE_EXEC_EDIT) << L"\n";
    configContent << L"KILL=" << GetControlText(ID_PRE_KILL_EDIT) << L"\n";
    configContent << L"MOVE=" << GetControlText(ID_PRE_MOVE_EDIT) << L"\n";
    configContent << L"DEL=" << GetControlText(ID_PRE_DEL_EDIT) << L"\n";
    configContent << L"WEB=" << GetControlText(ID_PRE_WEB_EDIT) << L"\n\n";

    // RUNTIME 节区
    configContent << L"[RUNTIME]\n";
    configContent << L"MAINEXE=" << GetControlText(ID_RUNTIME_MAINEXE_EDIT) << L"\n";

    // 复选框状态
    auto icoChecked = (SendMessage(g_Controls[ID_RUNTIME_ICO_CHECK], BM_GETCHECK, 0, 0) == BST_CHECKED);
    auto menuChecked = (SendMessage(g_Controls[ID_RUNTIME_STARTMENU_CHECK], BM_GETCHECK, 0, 0) == BST_CHECKED);

    configContent << L"ICO=" << (icoChecked ? L"1" : L"0") << L"\n";
    configContent << L"STARTMEMU=" << (menuChecked ? L"1" : L"0") << L"\n";
    configContent << L"RELEASEPATH=" << GetControlText(ID_RUNTIME_EDIT_RELEASEPATH) << L"\n\n";

    // POST 节区
    configContent << L"[POST]\n";
    configContent << L"EXEC=" << GetControlText(ID_POST_EXEC_EDIT) << L"\n";
    configContent << L"KILL=" << GetControlText(ID_POST_KILL_EDIT) << L"\n";
    configContent << L"MOVE=" << GetControlText(ID_POST_MOVE_EDIT) << L"\n";
    configContent << L"DEL=" << GetControlText(ID_POST_DEL_EDIT) << L"\n";
    configContent << L"WEB=" << GetControlText(ID_POST_WEB_EDIT) << L"\n";

    // 获取完整的 wstring 内容
    std::wstring wContent = configContent.str();

    try {
        wstring filePath = L"config.ini";

        // 将 wstring 转换为 UTF-8 编码的 string
        int size_needed = WideCharToMultiByte(CP_UTF8, 0, wContent.c_str(), static_cast<int>(wContent.length()),
            nullptr, 0, nullptr, nullptr);
        std::string utf8Content(size_needed, 0);
        WideCharToMultiByte(CP_UTF8, 0, wContent.c_str(), static_cast<int>(wContent.length()),
            utf8Content.data(), size_needed, nullptr, nullptr);

        // 以二进制模式打开文件
        std::ofstream outFile(std::filesystem::path(filePath), std::ios::binary);
        if (!outFile) {
            std::wstring errorMsg = L"无法创建文件: " + filePath;
            AppendToLog(errorMsg);
            MessageBox(hwnd, errorMsg.c_str(), L"错误", MB_ICONERROR);
            return;
        }

        // 直接写入 UTF-8 内容，不添加BOM
        outFile.write(utf8Content.c_str(), utf8Content.size());
        outFile.close();

        std::wstring successMsg = L"配置已成功保存到: " + filePath;
        AppendToLog(successMsg);
        MessageBox(hwnd, L"配置文件保存成功！", L"成功", MB_ICONINFORMATION);
    }
    catch (const std::exception& e) {
        AppendToLog(L"保存配置文件时发生错误: " + gbkToWstring(e.what()) + L"\r\n");
    }
}

// RAII 辅助结构体
struct ComUninitializer {
    std::function<void()> cleanup;
    ~ComUninitializer() { cleanup(); }
};

struct IUnknownReleaser {
    std::function<void()> cleanup;
    ~IUnknownReleaser() { cleanup(); }
};

struct CoTaskMemFreeGuard {
    std::function<void()> cleanup;
    ~CoTaskMemFreeGuard() { cleanup(); }
};

// 添加文件或文件夹选择对话框函数
std::optional<std::wstring> ShowFileOrFolderDialog(HWND hwndOwner, bool pickFolder)
{
    // 初始化 COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(hr)) {
        AppendToLog(L"COM初始化失败");
        return std::nullopt;
    }

    // 使用智能指针确保 COM 在函数结束时自动反初始化
    auto comUninitializer = std::make_unique<struct ComUninitializer>([] {
        CoUninitialize();
        });

    // 创建 FileOpenDialog 实例
    IFileOpenDialog* pFileOpen = nullptr;
    hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL,
        IID_IFileOpenDialog, reinterpret_cast<void**>(&pFileOpen));

    if (SUCCEEDED(hr)) {
        // 使用智能指针确保 COM 对象被正确释放
        auto dialogReleaser = std::make_unique<struct IUnknownReleaser>([pFileOpen] {
            pFileOpen->Release();
            });

        // 获取和设置对话框选项
        DWORD dwOptions;
        pFileOpen->GetOptions(&dwOptions);

        // 根据参数设置是否允许选择文件夹
        dwOptions |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST;

        // 使用三元运算符简化条件设置
        pickFolder ? (dwOptions |= FOS_PICKFOLDERS) : (dwOptions &= ~FOS_PICKFOLDERS);

        pFileOpen->SetOptions(dwOptions);

        // 显示对话框
        hr = pFileOpen->Show(hwndOwner);

        // 处理对话框结果
        if (SUCCEEDED(hr)) {
            // 获取选择结果
            IShellItem* pItem = nullptr;
            hr = pFileOpen->GetResult(&pItem);

            if (SUCCEEDED(hr)) {
                // 自动管理 IShellItem 资源
                auto itemReleaser = std::make_unique<struct IUnknownReleaser>([pItem] {
                    pItem->Release();
                    });

                // 获取文件路径
                PWSTR pszPath = nullptr;
                hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);

                if (SUCCEEDED(hr)) {
                    // 自动管理 PWSTR 内存
                    auto memFreeGuard = std::make_unique<struct CoTaskMemFreeGuard>([pszPath] {
                        CoTaskMemFree(pszPath);
                        });

                    // 成功获取路径，返回结果
                    return std::wstring(pszPath);
                }
            }
        }
        else if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            // 用户取消选择
            AppendToLog(L"文件选择已取消。");
            return std::nullopt;
        }
    }

    // 如果执行到这里，说明出现了错误
    AppendToLog(L"打开文件对话框失败。");
    return std::nullopt;
}
