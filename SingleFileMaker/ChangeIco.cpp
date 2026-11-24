#include "pch.h"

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

    // 解析 ICONDIR
    ICONDIR* pIconDir = reinterpret_cast<ICONDIR*>(icoData.data());
    int count = pIconDir->idCount;
    if (count <= 0) {
        std::cerr << "图标文件中没有图像。\n";
        return 1;
    }

    // ICONDIRENTRY 紧随 ICONDIR 之后
    ICONDIRENTRY* pEntries = reinterpret_cast<ICONDIRENTRY*>(icoData.data() + sizeof(ICONDIR));

    // 开始资源更新
    HANDLE hUpdate = BeginUpdateResourceW(filePath.c_str(), FALSE);
    if (!hUpdate) {
        std::cerr << "BeginUpdateResource 失败，错误码: " << GetLastError() << "\n";
        return 1;
    }

    // 1) 向可执行文件中添加/更新 RT_ICON 资源
    for (int i = 0; i < count; i++) {
        BYTE* pImage = icoData.data() + pEntries[i].dwImageOffset;
        DWORD cbImage = pEntries[i].dwBytesInRes;
        // 资源 ID 从 1 开始
        WORD iconID = static_cast<WORD>(i + 1); 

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
    size_t grpSize = sizeof(GRPICONDIR) + count * sizeof(GRPICONDIRENTRY);
    std::vector<BYTE> grpData(grpSize);
    GRPICONDIR* pGrpDir = reinterpret_cast<GRPICONDIR*>(grpData.data());
    pGrpDir->idReserved = 0;
    pGrpDir->idType = 1;         // 图标
    pGrpDir->idCount = (WORD)count;

    GRPICONDIRENTRY* pGrpEntries =
        reinterpret_cast<GRPICONDIRENTRY*>(grpData.data() + sizeof(GRPICONDIR));

    for (int i = 0; i < count; i++) {
        pGrpEntries[i].bWidth = pEntries[i].bWidth;
        pGrpEntries[i].bHeight = pEntries[i].bHeight;
        pGrpEntries[i].bColorCount = pEntries[i].bColorCount;
        pGrpEntries[i].bReserved = pEntries[i].bReserved;
        pGrpEntries[i].wPlanes = pEntries[i].wPlanes;
        pGrpEntries[i].wBitCount = pEntries[i].wBitCount;
        pGrpEntries[i].dwBytesInRes = pEntries[i].dwBytesInRes;
        pGrpEntries[i].nID = (WORD)(i + 1);  // 对应上面添加的 RT_ICON 资源 ID
    }

    // 3) 向可执行文件中添加/更新 RT_GROUP_ICON 资源
    // 我们将组资源 ID 设为 1，通常这是主图标的 ID
    if (!UpdateResourceW(
        hUpdate,
        RT_GROUP_ICON,
        MAKEINTRESOURCEW(1),
        MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL),
        grpData.data(),
        (DWORD)grpSize))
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