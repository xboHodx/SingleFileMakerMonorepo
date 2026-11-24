#pragma once
#include "pch.h"

class ConfigParser {
public:
    bool load(const std::wstring& filename);
    std::string get(const std::string& key, const std::string& default_value = "") const;
    int getInt(const std::string& key, int default_value = 0) const;
    bool getBool(const std::string& key, bool default_value = false) const;
    std::string getString(const std::string& key, std::string default_value) const;

    //分割字符串
    std::vector<std::wstring> tokensplit(std::wstring s, const std::wstring& tokens);

    // 辅助函数：将 wstring 转换为 string (用于输出)
    std::string wstringToString(const std::wstring& wstr);

    // 辅助函数：将 string 转换为 wstring 
    static std::wstring stringToWstring(const std::string& str);
    std::wstring getWstring(const std::string& key, const std::wstring& default_value = L"") const;

    // 展开环境变量
    static std::wstring expandEnvWindows(const std::wstring& pathWithEnv);
    static std::wstring expandEnvWithS(const std::wstring& input);

    // 启动文件函数
    // 参数 path 可能以 $ ! * 混合前导符号开头(顺序敏感)
    // $ 等待启动进程结束（阻塞）
    // ! 静默启动（隐藏窗口）
    // * 以管理员权限启动（需要请求UAC）
    // | 后缀跟着参数
    // [$][!][*]path[|]args
    bool startFile(const std::wstring& rawPathWithFlags);

    // 杀死进程（类似 taskkill /f /im filename）
    bool killProcessByName(const std::wstring& rawFileName);

    bool removeDirectoryRecursive(const std::wstring& path);

    // 移动文件或文件夹
    bool moveFileOrFolder(const std::wstring& rawSrc, const std::wstring& rawDest);

    // 删除文件或文件夹
    bool deleteFileOrFolder(const std::wstring& rawPath);

    // 打开网页，默认浏览器
    bool openWebPage(const std::wstring& url);

    //检测进程
    bool isProcessRunning(const std::wstring& exeName);

    bool addToStartMenu(const std::wstring& filePath);
    bool addToDesktop(const std::wstring& filePath);

    //综合部分
    bool preScript(ConfigParser& cp);
    bool postScript(ConfigParser& cp);
    bool runtimeScript(ConfigParser& cp);
    
private:
    std::map<std::string, std::string> config_;
    static void trim(std::string& s);
};
