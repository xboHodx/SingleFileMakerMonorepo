#include "pch.h"
#include "Binary.h"

#pragma pack(push,1)
struct ICONDIR {
    WORD idReserved; // 必须为 0
    WORD idType; // 1 = 图标
    WORD idCount; // 图标图像数
};

struct ICONDIRENTRY {
    BYTE bWidth; // 宽度（像素）
    BYTE bHeight; // 高度（像素）
    BYTE bColorCount; // 调色板颜色数
    BYTE bReserved; // 必须为 0
    WORD wPlanes; // 色平面
    WORD wBitCount; // 位/像素
    DWORD dwBytesInRes; // 图像数据大小
    DWORD dwImageOffset; // 图像数据在文件中的偏移
};

struct GRPICONDIR {
    WORD idReserved; // 必须为 0
    WORD idType; // 1 = 图标
    WORD idCount; // 图标图像数
};

struct GRPICONDIRENTRY {
    BYTE bWidth;
    BYTE bHeight;
    BYTE bColorCount;
    BYTE bReserved;
    WORD wPlanes;
    WORD wBitCount;
    DWORD dwBytesInRes;
    WORD nID; // 资源 ID（从 1 开始）
};
#pragma pack(pop)

// 下面按字节直接解析文件结构, 前提是本机就是小端 (Windows 全部是小端)
static_assert(std::endian::native == std::endian::little, "ICO 解析假定小端字节序");
static_assert(sizeof(ICONDIR) == 6);
static_assert(sizeof(ICONDIRENTRY) == 16);
static_assert(sizeof(GRPICONDIR) == 6);
static_assert(sizeof(GRPICONDIRENTRY) == 14);

int ChangeIco(const std::wstring& filePath, const std::wstring& icoPath)
{
    // 读取整个 .ico 文件到内存
    std::ifstream ifs(std::filesystem::path(icoPath), std::ios::binary);
    if (!ifs) {
        std::cerr << "无法打开图标文件: " << "\n";
        return 1;
    }
    std::vector<BYTE> icoData((std::istreambuf_iterator<char>(ifs)),
        std::istreambuf_iterator<char>());

    if (icoData.size() < sizeof(ICONDIR)) {
        std::cerr << "图标文件不正确或过小。\n";
        return 1;
    }

    // 解析 ICONDIR (bit_cast 取代 reinterpret_cast, 不再依赖指针对齐)
    const ICONDIR iconDir = sfm::loadLittleEndianObject<ICONDIR>(icoData.data());
    const int count = iconDir.idCount;
    if (count <= 0) {
        std::cerr << "图标文件中没有图像。\n";
        return 1;
    }

    // ICONDIRENTRY 紧随 ICONDIR 之后；先确认条目区完整
    const std::size_t entryBytes = sizeof(ICONDIR) + static_cast<std::size_t>(count) * sizeof(ICONDIRENTRY);
    if (icoData.size() < entryBytes) {
        std::cerr << "图标目录条目不完整。\n";
        return 1;
    }

    auto entryAt = [&icoData](int i) {
        const auto* p = icoData.data() + sizeof(ICONDIR) + static_cast<std::size_t>(i) * sizeof(ICONDIRENTRY);
        return sfm::loadLittleEndianObject<ICONDIRENTRY>(p);
    };

    // 开始资源更新
    HANDLE hUpdate = BeginUpdateResourceW(filePath.c_str(), FALSE);
    if (!hUpdate) {
        std::cerr << "BeginUpdateResource 失败，错误码: " << GetLastError() << "\n";
        return 1;
    }

    // 1) 向可执行文件中添加/更新 RT_ICON 资源
    for (int i = 0; i < count; i++) {
        const ICONDIRENTRY entry = entryAt(i);
        // 图像数据也必须落在缓冲区里
        if (static_cast<std::size_t>(entry.dwImageOffset) + entry.dwBytesInRes > icoData.size()) {
            std::cerr << "图标图像数据越界: #" << (i + 1) << "\n";
            EndUpdateResourceW(hUpdate, TRUE);
            return 1;
        }

        BYTE* pImage = icoData.data() + entry.dwImageOffset;
        const DWORD cbImage = entry.dwBytesInRes;
        // 资源 ID 从 1 开始
        const WORD iconID = static_cast<WORD>(i + 1);

        if (!UpdateResourceW(
            hUpdate,
            RT_ICON,
            MAKEINTRESOURCEW(iconID),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL),
            pImage,
            cbImage))
        {
            std::cerr << "UpdateResource RT_ICON #" << iconID
                << " 失败, 错误码: " << GetLastError() << "\n";
            EndUpdateResourceW(hUpdate, TRUE);
            return 1;
        }
    }

    // 2) 构建 RT_GROUP_ICON 资源数据
    const std::size_t grpSize = sizeof(GRPICONDIR) + static_cast<std::size_t>(count) * sizeof(GRPICONDIRENTRY);
    std::vector<BYTE> grpData(grpSize);

    const GRPICONDIR grpDir{
        .idReserved = 0,
        .idType = 1,                              // 图标
        .idCount = static_cast<WORD>(count),
    };
    std::memcpy(grpData.data(), &grpDir, sizeof(grpDir));

    for (int i = 0; i < count; i++) {
        const ICONDIRENTRY src = entryAt(i);
        const GRPICONDIRENTRY dst{
            .bWidth = src.bWidth,
            .bHeight = src.bHeight,
            .bColorCount = src.bColorCount,
            .bReserved = src.bReserved,
            .wPlanes = src.wPlanes,
            .wBitCount = src.wBitCount,
            .dwBytesInRes = src.dwBytesInRes,
            .nID = static_cast<WORD>(i + 1),      // 对应上面添加的 RT_ICON 资源 ID
        };
        std::memcpy(grpData.data() + sizeof(GRPICONDIR) + static_cast<std::size_t>(i) * sizeof(dst),
            &dst, sizeof(dst));
    }

    // 3) 向可执行文件中添加/更新 RT_GROUP_ICON 资源
    // 我们将组资源 ID 设为 1，通常这是主图标的 ID
    if (!UpdateResourceW(
        hUpdate,
        RT_GROUP_ICON,
        MAKEINTRESOURCEW(1),
        MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL),
        grpData.data(),
        static_cast<DWORD>(grpSize)))
    {
        std::cerr << "UpdateResource RT_GROUP_ICON 失败, 错误码: "
            << GetLastError() << "\n";
        EndUpdateResourceW(hUpdate, TRUE);
        return 1;
    }

    // 提交更新
    if (!EndUpdateResourceW(hUpdate, FALSE)) {
        std::cerr << "EndUpdateResource 提交失败, 错误码: "
            << GetLastError() << "\n";
        return 1;
    }

    std::cout << "图标已成功替换！\n";
    return 0;
}
