#include "pch.h"
#include "ConfigParser.h"

std::vector<std::wstring> ConfigParser::tokensplit(std::wstring s, const std::wstring& tokens) {
    std::wstring tmp;
    std::vector<std::wstring> svec;

    for (wchar_t wc : s) {
        if (tokens.find(wc) == std::wstring::npos) {
            tmp += wc;
        }
        else if (!tmp.empty()) {
            svec.emplace_back(tmp);
            tmp.clear();
        }
    }

    if (!tmp.empty()) {
        svec.emplace_back(tmp);
    }

    return svec;
}

std::string ConfigParser::wstringToString(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();

    int size_needed = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size_needed == 0) {
        throw std::runtime_error("WideCharToMultiByte failed");
    }

    std::string str(size_needed, 0);
    if (WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &str[0], size_needed, nullptr, nullptr) == 0) {
        throw std::runtime_error("WideCharToMultiByte failed");
    }

    str.resize(size_needed - 1);
    return str;
}

// 将 string 转换为 wstring (假设 string 是 UTF-8 编码)
std::wstring ConfigParser::stringToWstring(const std::string& str) {
    if (str.empty()) return std::wstring();

    int size_needed = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    if (size_needed == 0) {
        throw std::runtime_error("MultiByteToWideChar failed");
    }

    std::wstring wstr(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &wstr[0], size_needed);
    wstr.resize(size_needed - 1); // 移除 null 终止符
    return wstr;
}


std::wstring ConfigParser::expandEnvWindows(const std::wstring& pathWithEnv) {
    DWORD len = ExpandEnvironmentStringsW(pathWithEnv.c_str(), nullptr, 0);
    if (len == 0) {
        throw std::runtime_error("ExpandEnvironmentStringsW failed");
    }

    std::wstring buffer(len, L'\0');
    DWORD ret = ExpandEnvironmentStringsW(pathWithEnv.c_str(), &buffer[0], len);
    if (ret == 0 || ret > len) {
        throw std::runtime_error("ExpandEnvironmentStringsW failed");
    }

    buffer.resize(ret - 1);
    return buffer;
}

std::wstring getSelfExeDir() {
    wchar_t exePath[MAX_PATH] = { 0 };
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0) {
        throw std::runtime_error("GetModuleFileNameW failed");
    }

    std::wstring path(exePath);
    size_t pos = path.find_last_of(L"\\/");
    if (pos != std::wstring::npos) {
        path = path.substr(0, pos);
    }
    return path;
}

std::wstring replaceSVar(const std::wstring& input) {
    std::wstring output = input;
    const std::wstring sVar = L"%S%";
    std::wstring exeDir;

    try {
        exeDir = getSelfExeDir();
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to get executable directory: " << ConfigParser::stringToWstring(e.what()) << std::endl;
        return output; // 返回原始字符串
    }

    size_t pos = 0;
    while ((pos = output.find(sVar, pos)) != std::wstring::npos) {
        output.replace(pos, sVar.length(), exeDir);
        pos += exeDir.length();
    }

    return output;
}

std::wstring ConfigParser::expandEnvWithS(const std::wstring& input) {
    std::wstring replaced = replaceSVar(input);
    try {
        return expandEnvWindows(replaced);
    }
    catch (const std::exception& e) {
        std::wcerr << L"expandEnvWindows failed: " << stringToWstring(std::string(e.what())) << std::endl;
        return replaced; // 返回替换%S%后的结果，尽量不抛异常
    }
}

bool ConfigParser::load(const std::wstring& rawPath) {
    std::wstring filename;
    try {
        filename = expandEnvWithS(rawPath);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in load: " << stringToWstring(std::string(e.what())) << std::endl;
        return false;
    }
    std::ifstream file{std::filesystem::path(filename)};
    if (!file) {
        std::wcerr << L"Failed to open config file: " << filename << std::endl;
        return false;
    }

    std::string line, current_section;
    while (std::getline(file, line)) {
        // 去掉注释
        size_t commentPos = line.find_first_of("#;");
        if (commentPos != std::string::npos)
            line = line.substr(0, commentPos);

        trim(line);
        if (line.empty()) continue;

        // 处理 section
        if (line.front() == '[' && line.back() == ']') {
            current_section = line.substr(1, line.length() - 2);
            trim(current_section);
            continue;
        }

        // 处理 key=value
        size_t equalPos = line.find('=');
        if (equalPos == std::string::npos) continue;

        std::string key = line.substr(0, equalPos);
        std::string value = line.substr(equalPos + 1);
        trim(key);
        trim(value);

        std::string full_key = current_section.empty() ? key : current_section + "." + key;
        config_[full_key] = value;
    }

    return true;
}


std::string ConfigParser::get(const std::string& key, const std::string& default_value) const {
    auto it = config_.find(key);
    return it != config_.end() ? it->second : default_value;
}

int ConfigParser::getInt(const std::string& key, int default_value) const {
    try {
        return std::stoi(get(key));
    }
    catch (const std::exception& e) {
        std::cerr << "getInt conversion failed for key '" << key << "': " << e.what() << std::endl;
        return default_value;
    }
}

std::string ConfigParser::getString(const std::string& key, std::string default_value) const {
    try {
        return get(key);
    }
    catch (const std::exception& e) {
        std::cerr << "getString exception for key '" << key << "': " << e.what() << std::endl;
        return default_value;
    }
}

bool ConfigParser::getBool(const std::string& key, bool default_value) const {
    std::string val = get(key);
    std::ranges::transform(val, val.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (val == "1" || val == "true" || val == "yes") return true;
    if (val == "0" || val == "false" || val == "no") return false;
    return default_value;
}


// 新增：获取 wstring 值
std::wstring ConfigParser::getWstring(const std::string& key, const std::wstring& default_value) const {
    auto it = config_.find(key);
    if (it != config_.end()) {
        try {
            return stringToWstring(it->second);  // 将 UTF-8 string 转换为 wstring
        }
        catch (const std::exception& e) {
            std::wcerr << L"Error converting string to wstring for key '" << stringToWstring(key) << L"': "
                << stringToWstring(std::string(e.what())) << std::endl;
            return default_value;
        }
    }
    return default_value;
}

void ConfigParser::trim(std::string& s) {
    s.erase(0, s.find_first_not_of(" \t\r\n"));
    s.erase(s.find_last_not_of(" \t\r\n") + 1);
}


//--------------------执行部分--------------------//


bool startFile(const std::wstring& rawInput) {
    std::wstring input = rawInput;

    bool wait = false;
    bool silent = false;
    bool runAsAdmin = false;

    // 解析前导符号，顺序敏感
    // [$][!][*]path[|]args
    while (!input.empty()) {
        wchar_t c = input[0];
        if (c == L'$') {
            wait = true;
            input.erase(0, 1);
        }
        else if (c == L'!') {
            silent = true;
            input.erase(0, 1);
        }
        else if (c == L'*') {
            runAsAdmin = true;
            input.erase(0, 1);
        }
        else {
            break;
        }
    }

    size_t pipePos = input.find(L'|');
    std::wstring pathWithEnv = (pipePos != std::wstring::npos) ? input.substr(0, pipePos) : input;
    std::wstring params = (pipePos != std::wstring::npos) ? input.substr(pipePos + 1) : L"";

    std::wstring path;
    try {
        path = ConfigParser::expandEnvWithS(pathWithEnv);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in path: " << ConfigParser::stringToWstring(std::string(e.what())) << std::endl;
        return false;
    }

    SHELLEXECUTEINFOW shExInfo = { 0 };
    shExInfo.cbSize = sizeof(SHELLEXECUTEINFOW);
    shExInfo.fMask = SEE_MASK_NOCLOSEPROCESS;
    shExInfo.hwnd = nullptr;
    shExInfo.lpVerb = runAsAdmin ? L"runas" : L"open";
    shExInfo.lpFile = path.c_str();
    shExInfo.lpParameters = params.empty() ? nullptr : params.c_str();
    shExInfo.lpDirectory = nullptr;
    shExInfo.nShow = silent ? SW_HIDE : SW_SHOWNORMAL;

    if (!ShellExecuteExW(&shExInfo)) {
        DWORD err = GetLastError();
        std::wcerr << L"ShellExecuteExW failed with error " << err << L"\n";
        return false;
    }

    if (wait && shExInfo.hProcess) {
        WaitForSingleObject(shExInfo.hProcess, INFINITE);
    }

    if (shExInfo.hProcess) {
        CloseHandle(shExInfo.hProcess);
    }

    return true;
}

bool ConfigParser::startFile(const std::wstring& rawInput) {
    std::wstring input = rawInput;

    bool wait = false;
    bool silent = false;
    bool runAsAdmin = false;

    // 解析前导符号，顺序敏感
    while (!input.empty()) {
        wchar_t c = input[0];
        if (c == L'$') {
            wait = true;
            input.erase(0, 1);
        }
        else if (c == L'!') {
            silent = true;
            input.erase(0, 1);
        }
        else if (c == L'*') {
            runAsAdmin = true;
            input.erase(0, 1);
        }
        else {
            break;
        }
    }

    // 分割路径和参数，格式 path|args
    size_t pipePos = input.find(L'|');
    std::wstring pathWithEnv;
    std::wstring params;
    if (pipePos != std::wstring::npos) {
        pathWithEnv = input.substr(0, pipePos);
        params = input.substr(pipePos + 1);
    }
    else {
        pathWithEnv = input;
        params.clear();
    }

    // 展开环境变量
    std::wstring path = expandEnvWithS(pathWithEnv);

    // 准备 SHELLEXECUTEINFOW 结构体
    SHELLEXECUTEINFOW shExInfo = { 0 };
    shExInfo.cbSize = sizeof(SHELLEXECUTEINFOW);
    shExInfo.fMask = SEE_MASK_NOCLOSEPROCESS;
    shExInfo.hwnd = nullptr;
    shExInfo.lpVerb = runAsAdmin ? L"runas" : L"open";
    shExInfo.lpFile = path.c_str();

    // 参数为空时传 nullptr，避免空字符串参数带来的潜在问题
    shExInfo.lpParameters = params.empty() ? nullptr : params.c_str();
    shExInfo.lpDirectory = nullptr;
    shExInfo.nShow = silent ? SW_HIDE : SW_SHOWNORMAL;

    if (!ShellExecuteExW(&shExInfo)) {
        DWORD err = GetLastError();
        std::wcerr << L"ShellExecuteExW failed with error " << err << L"\n";
        return false;
    }

    if (wait && shExInfo.hProcess) {
        WaitForSingleObject(shExInfo.hProcess, INFINITE);
        CloseHandle(shExInfo.hProcess);
    }
    else if (shExInfo.hProcess) {
        CloseHandle(shExInfo.hProcess);
    }

    return true;
}

bool ConfigParser::killProcessByName(const std::wstring& rawFileName) {
    std::wstring fileName;
    try {
        fileName = expandEnvWithS(rawFileName);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in killProcessByName: " << stringToWstring(std::string(e.what())) << std::endl;
        return false;
    }

    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        std::wcerr << L"CreateToolhelp32Snapshot failed, error: " << GetLastError() << L"\n";
        return false;
    }

    PROCESSENTRY32W pe = { 0 };
    pe.dwSize = sizeof(pe);

    bool result = false;
    if (Process32FirstW(hSnapshot, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, fileName.c_str()) == 0) {
                HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hProcess) {
                    if (TerminateProcess(hProcess, 1)) {
                        std::wcout << L"Killed process " << pe.szExeFile << L" (PID " << pe.th32ProcessID << L")\n";
                        result = true;
                    }
                    else {
                        std::wcerr << L"Failed to terminate process " << pe.szExeFile << L" (PID " << pe.th32ProcessID << L") error: " << GetLastError() << L"\n";
                    }
                    CloseHandle(hProcess);
                }
                else {
                    std::wcerr << L"Failed to open process " << pe.szExeFile << L" (PID " << pe.th32ProcessID << L") error: " << GetLastError() << L"\n";
                }
            }
        } while (Process32NextW(hSnapshot, &pe));
    }
    else {
        std::wcerr << L"Process32FirstW failed, error: " << GetLastError() << L"\n";
    }

    CloseHandle(hSnapshot);
    return result;
}

bool ConfigParser::moveFileOrFolder(const std::wstring& rawSrc, const std::wstring& rawDest) {
    std::wstring src, dest;

    try {
        src = expandEnvWithS(rawSrc);
        dest = expandEnvWithS(rawDest);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in moveFileOrFolder: " << stringToWstring(std::string(e.what())) << std::endl;
        return false;
    }

    DWORD attrDest = GetFileAttributesW(dest.c_str());
    if (attrDest != INVALID_FILE_ATTRIBUTES && (attrDest & FILE_ATTRIBUTE_DIRECTORY)) {
        size_t pos = src.find_last_of(L"\\/");
        std::wstring filename = (pos == std::wstring::npos) ? src : src.substr(pos + 1);

        if (!dest.ends_with(L'\\') && !dest.ends_with(L'/')) {
            dest += L"\\";
        }
        dest += filename;
    }

    if (!MoveFileExW(src.c_str(), dest.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING)) {
        DWORD err = GetLastError();
        std::wcerr << L"MoveFileExW failed with error " << err << L" for source: " << src << L" to dest: " << dest << L"\n";
        return false;
    }

    return true;
}

bool ConfigParser::removeDirectoryRecursive(const std::wstring& path) {
    WIN32_FIND_DATAW ffd;
    HANDLE hFind = INVALID_HANDLE_VALUE;

    std::wstring searchPath = path;
    if (!searchPath.ends_with(L'\\') && !searchPath.ends_with(L'/')) {
        searchPath += L"\\";
    }
    searchPath += L"*";

    hFind = FindFirstFileW(searchPath.c_str(), &ffd);
    if (hFind == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND) {
            // 文件夹为空或不存在
            return true;
        }
        std::wcerr << L"FindFirstFileW failed with error " << err << L"\n";
        return false;
    }

    do {
        std::wstring name = ffd.cFileName;
        if (name == L"." || name == L"..")
            continue;

        std::wstring fullPath = path + L"\\" + name;

        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!removeDirectoryRecursive(fullPath)) {
                FindClose(hFind);
                return false;
            }
        }
        else {
            if (!DeleteFileW(fullPath.c_str())) {
                DWORD err = GetLastError();
                std::wcerr << L"DeleteFileW failed with error " << err << L" for " << fullPath << L"\n";
                FindClose(hFind);
                return false;
            }
        }
    } while (FindNextFileW(hFind, &ffd) != 0);

    FindClose(hFind);

    if (!RemoveDirectoryW(path.c_str())) {
        DWORD err = GetLastError();
        std::wcerr << L"RemoveDirectoryW failed with error " << err << L" for " << path << L"\n";
        return false;
    }

    return true;
}

bool ConfigParser::deleteFileOrFolder(const std::wstring& rawPath) {
    std::wstring path;
    try {
        path = expandEnvWithS(rawPath);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in deleteFileOrFolder: " << stringToWstring(std::string(e.what())) << std::endl;
        return false;
    }

    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) {
        std::wcerr << L"Path does not exist: " << path << L"\n";
        return false;
    }

    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        return removeDirectoryRecursive(path);
    }
    else {
        if (!DeleteFileW(path.c_str())) {
            DWORD err = GetLastError();
            std::wcerr << L"DeleteFileW failed with error " << err << L" for " << path << L"\n";
            return false;
        }
        return true;
    }
}

bool ConfigParser::openWebPage(const std::wstring& url) {
    std::wstring expandedUrl;
    try {
        expandedUrl = expandEnvWithS(url);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in openWebPage: " << stringToWstring(std::string(e.what())) << std::endl;
        return false;
    }

    HINSTANCE result = ShellExecuteW(nullptr, L"open", expandedUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)result <= 32) {
        std::wcerr << L"ShellExecuteW failed with code " << (INT_PTR)result << L" for URL: " << expandedUrl << L"\n";
        return false;
    }
    return true;
}

bool ConfigParser::isProcessRunning(const std::wstring& wexeName) {
    std::string exeName;
    try {
        exeName = wstringToString(wexeName);
    }
    catch (const std::exception& e) {
        std::cerr << "wstringToString failed in isProcessRunning: " << e.what() << std::endl;
        return false;
    }

    auto extractFilename = [](const std::string& path) -> std::string {
        size_t lastSlashPos = path.find_last_of("/\\");
        return (lastSlashPos != std::string::npos) ? path.substr(lastSlashPos + 1) : path;
        };

    std::string exeFileName = extractFilename(exeName);

    std::wstring wexeFileName;
    try {
        wexeFileName = stringToWstring(exeFileName);
    }
    catch (const std::exception& e) {
        std::cerr << "stringToWstring failed in isProcessRunning: " << e.what() << std::endl;
        return false;
    }

    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        std::cerr << "CreateToolhelp32Snapshot failed, error: " << GetLastError() << std::endl;
        return false;
    }

    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(PROCESSENTRY32);

    if (Process32First(hSnapshot, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, wexeFileName.c_str()) == 0) {
                CloseHandle(hSnapshot);
                return true;
            }
        } while (Process32Next(hSnapshot, &pe));
    }
    else {
        std::cerr << "Process32First failed, error: " << GetLastError() << std::endl;
    }

    CloseHandle(hSnapshot);
    return false;
}

bool ConfigParser::addToDesktop(const std::wstring& rawFilePath) {
    HRESULT hres;
    IShellLink* psl = nullptr;
    WCHAR szDesktopPath[MAX_PATH];

    std::wstring filePath;
    try {
        filePath = expandEnvWithS(rawFilePath);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in addToDesktop: " << stringToWstring(std::string(e.what())) << std::endl;
        return false;
    }

    if (FAILED(SHGetFolderPathW(NULL, CSIDL_DESKTOP, NULL, SHGFP_TYPE_CURRENT, szDesktopPath))) {
        std::cerr << "Failed to get desktop path." << std::endl;
        return false;
    }

    hres = CoInitialize(NULL);
    if (FAILED(hres)) {
        std::cerr << "CoInitialize failed." << std::endl;
        return false;
    }

    hres = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLink, (void**)&psl);
    if (SUCCEEDED(hres)) {
        hres = psl->SetPath(filePath.c_str());
        if (FAILED(hres)) {
            std::cerr << "SetPath failed." << std::endl;
            psl->Release();
            CoUninitialize();
            return false;
        }

        IPersistFile* ppf = nullptr;
        hres = psl->QueryInterface(IID_IPersistFile, (void**)&ppf);
        if (SUCCEEDED(hres)) {
            size_t lastSlash = filePath.find_last_of(L"\\");
            std::wstring fileName = (lastSlash != std::wstring::npos) ? filePath.substr(lastSlash + 1) : filePath;
            std::wstring shortcutPath = std::wstring(szDesktopPath) + L"\\" + fileName + L".lnk";

            hres = ppf->Save(shortcutPath.c_str(), TRUE);
            ppf->Release();
            if (FAILED(hres)) {
                std::cerr << "Save failed for desktop shortcut." << std::endl;
            }
        }
        else {
            std::cerr << "QueryInterface for IPersistFile failed." << std::endl;
            psl->Release();
            CoUninitialize();
            return false;
        }
        psl->Release();
    }
    else {
        std::cerr << "CoCreateInstance failed." << std::endl;
        CoUninitialize();
        return false;
    }

    CoUninitialize();
    return SUCCEEDED(hres);
}

bool ConfigParser::addToStartMenu(const std::wstring& rawFilePath) {
    HRESULT hres = CoInitialize(NULL);
    if (FAILED(hres)) {
        std::cerr << "CoInitialize failed." << std::endl;
        return false;
    }

    WCHAR szProgramsPath[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL, SHGFP_TYPE_CURRENT, szProgramsPath))) {
        std::cerr << "Failed to get Programs folder path." << std::endl;
        CoUninitialize();
        return false;
    }

    IShellLink* psl = nullptr;
    hres = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
        IID_IShellLinkW, (void**)&psl);
    if (FAILED(hres)) {
        std::cerr << "CoCreateInstance failed." << std::endl;
        CoUninitialize();
        return false;
    }

    std::wstring filePath;
    try {
        filePath = expandEnvWithS(rawFilePath);
    }
    catch (const std::exception& e) {
        std::wcerr << L"Failed to expand environment variables in addToStartMenu: " << stringToWstring(std::string(e.what())) << std::endl;
        psl->Release();
        CoUninitialize();
        return false;
    }

    hres = psl->SetPath(filePath.c_str());
    if (FAILED(hres)) {
        std::cerr << "SetPath failed." << std::endl;
        psl->Release();
        CoUninitialize();
        return false;
    }

    IPersistFile* ppf = nullptr;
    hres = psl->QueryInterface(IID_IPersistFile, (void**)&ppf);
    if (FAILED(hres)) {
        std::cerr << "QueryInterface for IPersistFile failed." << std::endl;
        psl->Release();
        CoUninitialize();
        return false;
    }

    size_t lastSlash = filePath.find_last_of(L"\\");
    std::wstring fileName = (lastSlash != std::wstring::npos) ? filePath.substr(lastSlash + 1) : filePath;

    size_t lastDot = fileName.find_last_of(L'.');
    if (lastDot != std::wstring::npos) {
        fileName = fileName.substr(0, lastDot);
    }

    std::wstring shortcutPath = std::wstring(szProgramsPath) + L"\\" + fileName + L".lnk";

    hres = ppf->Save(shortcutPath.c_str(), TRUE);
    if (FAILED(hres)) {
        std::cerr << "Failed to save shortcut to start menu." << std::endl;
        ppf->Release();
        psl->Release();
        CoUninitialize();
        return false;
    }

    ppf->Release();
    psl->Release();
    CoUninitialize();

    return true;
}

//--------------------综合部分--------------------//

bool ConfigParser::preScript(ConfigParser& cp) {
    try {
        std::wstring cmds;
        std::vector<std::wstring> cmdlst;

        std::cout << "启动文件\n";
        cmds = cp.getWstring("PRE.EXEC", L"");
        std::wcerr << cmds << L'\n';
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.startFile(cmd)) {
                std::wcerr << L"Failed to start file: " << cmd << std::endl;
            }
        }

        std::cout << "杀死进程\n";
        cmds = cp.getWstring("PRE.KILL", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.killProcessByName(cmd)) {
                std::wcerr << L"Failed to kill process: " << cmd << std::endl;
            }
        }

        std::cout << "移动文件\n";
        cmds = cp.getWstring("PRE.MOVE", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            auto pos = cp.tokensplit(cmd, L">");
            if (pos.size() < 2) {
                std::wcerr << L"Invalid PRE.MOVE command (missing '>'): " << cmd << std::endl;
                continue;
            }
            if (!cp.moveFileOrFolder(pos[0], pos[1])) {
                std::wcerr << L"Failed to move file or folder: " << pos[0] << L" -> " << pos[1] << std::endl;
            }
        }

        std::cout << "删除文件夹\n";
        cmds = cp.getWstring("PRE.DEL", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.deleteFileOrFolder(cmd)) {
                std::wcerr << L"Failed to delete file or folder: " << cmd << std::endl;
            }
        }

        std::cout << "打开网页\n";
        cmds = cp.getWstring("PRE.WEB", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.openWebPage(cmd)) {
                std::wcerr << L"Failed to open web page: " << cmd << std::endl;
            }
        }

        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Exception in preScript: " << e.what() << std::endl;
        return false;
    }
}

bool ConfigParser::postScript(ConfigParser& cp) {
    try {
        std::wstring cmds;
        std::vector<std::wstring> cmdlst;

        std::cout << "启动文件\n";
        cmds = cp.getWstring("POST.EXEC", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.startFile(cmd)) {
                std::wcerr << L"Failed to start file: " << cmd << std::endl;
            }
        }

        std::cout << "杀死进程\n";
        cmds = cp.getWstring("POST.KILL", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.killProcessByName(cmd)) {
                std::wcerr << L"Failed to kill process: " << cmd << std::endl;
            }
        }

        std::cout << "移动文件\n";
        cmds = cp.getWstring("POST.MOVE", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            auto pos = cp.tokensplit(cmd, L">");
            if (pos.size() < 2) {
                std::wcerr << L"Invalid POST.MOVE command (missing '>'): " << cmd << std::endl;
                continue;
            }
            if (!cp.moveFileOrFolder(pos[0], pos[1])) {
                std::wcerr << L"Failed to move file or folder: " << pos[0] << L" -> " << pos[1] << std::endl;
            }
        }

        std::cout << "删除文件夹\n";
        cmds = cp.getWstring("POST.DEL", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.deleteFileOrFolder(cmd)) {
                std::wcerr << L"Failed to delete file or folder: " << cmd << std::endl;
            }
        }

        std::cout << "打开网页\n";
        cmds = cp.getWstring("POST.WEB", L"");
        cmdlst = cp.tokensplit(cmds, L",");
        for (const auto& cmd : cmdlst) {
            std::wcout << cmd << L'\n';
            if (!cp.openWebPage(cmd)) {
                std::wcerr << L"Failed to open web page: " << cmd << std::endl;
            }
        }

        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Exception in postScript: " << e.what() << std::endl;
        return false;
    }
}

bool ConfigParser::runtimeScript(ConfigParser& cp) {
    std::wstring wmainexe = cp.getWstring("RUNTIME.MAINEXE", L"");

    if (wmainexe.empty()) {
        std::wcerr << L"RUNTIME.MAINEXE is empty." << std::endl;
        return false;
    }

    if (cp.getWstring("RUNTIME.ICO", L"") == L"1") {
        if (!ConfigParser::addToDesktop(wmainexe)) {
            std::wcerr << L"Failed to add to desktop." << std::endl;
        }
    }

    if (cp.getWstring("RUNTIME.STARTMEMU", L"") == L"1") {
        if (!ConfigParser::addToStartMenu(wmainexe)) {
            std::wcerr << L"Failed to add to start menu." << std::endl;
        }
    }

    if (!cp.startFile(wmainexe)) {
        std::wcerr << L"Failed to start main executable: " << wmainexe << std::endl;
        return false;
    }

    Sleep(2000);

    while (cp.isProcessRunning(wmainexe)) {
        Sleep(3000);
    }

    return true;
}

// 示例
//int main() {
//    //system("chcp 65001");
//    ConfigParser cp;
//    cp.load(L"%S%\\config.ini");
//
//    cp.preScript(cp);
//
//    cp.runtimeScript(cp);
//
//    cp.postScript(cp);
//
//
//    return 0;
//}