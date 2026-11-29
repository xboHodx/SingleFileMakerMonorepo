#include "pch.h"
#include "ChangeVersion.h"

// wchar_t 字符串 -> UTF-16LE 字节流
static std::vector<std::uint8_t> wchar_to_utf16le_bytes(const std::wstring& text) {
    static_assert(sizeof(wchar_t) == 2, "按 UTF-16 处理, 假定 wchar_t 为 2 字节");
    std::vector<std::uint8_t> bytes;
    bytes.reserve(text.size() * 2);
    for (const wchar_t ch : text) {
        auto unit = std::bit_cast<std::array<std::uint8_t, 2>>(static_cast<std::uint16_t>(ch));
        if constexpr (std::endian::native == std::endian::big)
            std::ranges::reverse(unit);
        bytes.insert(bytes.end(), unit.begin(), unit.end());
    }
    return bytes;
}

// 找出 pattern 在 data 中出现的所有位置
static std::vector<std::size_t> find_all_subsequence(std::span<const std::uint8_t> data,
                                                     std::span<const std::uint8_t> pattern) {
    std::vector<std::size_t> positions;
    if (pattern.empty() || data.size() < pattern.size())
        return positions;
    for (std::size_t i = 0; i + pattern.size() <= data.size(); ++i) {
        if (std::ranges::equal(data.subspan(i, pattern.size()), pattern))
            positions.push_back(i);
    }
    return positions;
}

// 从自身程序二进制中提取version.res数据，分隔符为split.txt内容
bool ExtractVersionResFromSelf(std::vector<uint8_t>& outResData) {
    // 获取自身路径
    wchar_t exePath[MAX_PATH];
    if (!GetModuleFileNameW(NULL, exePath, MAX_PATH)) {
        std::wcerr << L"Failed to get module filename: " << GetLastError() << std::endl;
        return false;
    }

    // 读取自身文件全部内容
    std::ifstream ifs(std::filesystem::path(std::wstring(exePath)), std::ios::binary);
    if (!ifs) {
        std::wcerr << L"Failed to open own executable for reading." << std::endl;
        return false;
    }
    std::vector<uint8_t> exeData((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    ifs.close();

    // 分隔符内容 ASCII 字符串 "__________versioninfo__________"
    const std::string delimiterStr = "__________versioninfo__________";
    const std::span<const std::uint8_t> delimiterBytes(
        reinterpret_cast<const std::uint8_t*>(delimiterStr.data()), delimiterStr.size());

    // 找到最后一个分隔符位置
    const auto positions = find_all_subsequence(exeData, delimiterBytes);
    if (positions.empty()) {
        std::wcerr << L"Delimiter not found in executable." << std::endl;
        return false;
    }
    const std::size_t pos = positions.back();

    const std::size_t versionResStart = pos + delimiterBytes.size();
    if (versionResStart >= exeData.size()) {
        std::wcerr << L"No data after delimiter." << std::endl;
        return false;
    }

    outResData.assign(exeData.begin() + versionResStart, exeData.end());
    return true;
}

// 替换version.res数据中的参数（最多8个）
bool UpdateExeVersionResource(const wchar_t* exePath, std::span<const std::uint8_t> resData) {
    HANDLE hUpdate = BeginUpdateResourceW(exePath, FALSE);
    if (!hUpdate) {
        std::wcerr << L"BeginUpdateResource failed: " << GetLastError() << std::endl;
        return false;
    }

    BOOL result = UpdateResourceW(
        hUpdate,
        RT_VERSION,
        MAKEINTRESOURCE(1),
        MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL),
        const_cast<std::uint8_t*>(resData.data()),
        static_cast<DWORD>(resData.size())
    );

    if (!result) {
        std::wcerr << L"UpdateResource failed: " << GetLastError() << std::endl;
        EndUpdateResourceW(hUpdate, TRUE);
        return false;
    }

    if (!EndUpdateResourceW(hUpdate, FALSE)) {
        std::wcerr << L"EndUpdateResource failed: " << GetLastError() << std::endl;
        return false;
    }

    std::wcout << L"Resource updated successfully for " << exePath << std::endl;
    return true;
}

// 更新目标exe的版本资源
bool UpdateVersionResourceData(std::span<std::uint8_t> data, std::span<const std::wstring> params) {
    if (params.size() > 8) {
        std::wcerr << L"Supports up to 8 parameters only." << std::endl;
        return false;
    }

    // !@! marker in UTF-16LE: 0x21 0x00 0x40 0x00 0x21 0x00
    constexpr auto marker = std::to_array<std::uint8_t>({ 0x21, 0x00, 0x40, 0x00, 0x21, 0x00 });
    const auto positions = find_all_subsequence(data, marker);

    if (positions.size() != 16) {
        std::wcerr << L"Error: Expected 8 pairs of !@! markers (16 total), found " << positions.size() << std::endl;
        return false;
    }

    std::vector<std::vector<std::uint8_t>> paramBytes;
    for (const auto& param : params) {
        paramBytes.push_back(wchar_to_utf16le_bytes(param));
    }

    for (std::size_t i = 0; i < params.size(); ++i) {
        const std::size_t startPos = positions[i * 2];
        const std::size_t endPos = positions[i * 2 + 1];

        if (endPos < startPos) {
            std::wcerr << L"Invalid marker positions." << std::endl;
            return false;
        }

        // Replace markers with UTF-16 space + zero padding
        for (std::size_t j = 0; j < marker.size(); ++j) {
            data[startPos + j] = (j == 0) ? 0x20 : 0x00;
            data[endPos + j] = (j == 0) ? 0x20 : 0x00;
        }

        const std::size_t contentLen = endPos - startPos;
        const auto& paramData = paramBytes[i];
        const std::size_t copyLen = (paramData.size() > contentLen) ? contentLen : paramData.size();

        // Copy param bytes to data buffer
        for (std::size_t p = 0; p < copyLen; ++p) {
            data[startPos + p] = paramData[p];
        }

        // Fill remainder with UTF-16 spaces if any
        for (std::size_t p = copyLen; p < contentLen; p += 2) {
            data[startPos + p] = 0x20;
            if (p + 1 < contentLen) {
                data[startPos + p + 1] = 0x00;
            }
        }
    }

    return true;
}

bool changeVersionData(const std::wstring &targetExe, const std::vector<std::wstring> &params) {
    // 示例参数（最多8个）
    /*std::vector<std::wstring> params = {
        L"Param1",
        L"Param2",
        L"Param3",
        L"Param4",
        L"Param5",
        L"Param6",
        L"Param7",
        L"Param8"
    };*/

    // 从自身二进制中提取version.res数据
    std::vector<uint8_t> versionResData;
    if (!ExtractVersionResFromSelf(versionResData)) {
        std::wcerr << L"Failed to extract version resource from executable." << std::endl;
        system("pause");
        return false;
    }

    // 修改version.res数据中的参数
    if (!UpdateVersionResourceData(versionResData, params)) {
        std::wcerr << L"Failed to update version resource data." << std::endl;
        system("pause");
        return false;
    }

    // 更新目标exe的版本资源
    if (!UpdateExeVersionResource(targetExe.c_str(), versionResData)) {
        std::wcerr << L"Failed to update exe version resource." << std::endl;
        system("pause");
        return false;
    }
    //UpdateExeVersionResource(targetExe.c_str(), versionResData);

    std::wcout << L"Update succeeded." << std::endl;
    return true;
}
