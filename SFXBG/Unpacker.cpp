#include "pch.h"
#include "Unpacker.h"

#include "LOG.h"
#include "GbkAndWstring.h"
#include "Binary.h"

namespace fs = std::filesystem;

#define MARKER_TAR "----MY-TAR----"

Unpacker::Unpacker(std::wstring inputFile, std::wstring outputFolder)
    : inputFilePath(std::move(inputFile)), outputFolderPath(std::move(outputFolder))
{
}

Unpacker::~Unpacker()
{
    LOG(L"文件解包完成\r\n");
}

std::wstring Unpacker::sanitizePath(std::wstring path)
{
    if (path.ends_with(L'\\') || path.ends_with(L'/'))
        path.pop_back();
    return path;
}

void Unpacker::unpack()
{
    inputFilePath = sanitizePath(std::move(inputFilePath));
    outputFolderPath = sanitizePath(std::move(outputFolderPath));

    std::ifstream in(std::filesystem::path(inputFilePath), std::ios::binary);
    if (!in) {
        LOG(L"无法打开打包文件:" + inputFilePath + L"\r\n");
        return;
    }

    // 读取魔数 (14 字节, 不含结尾 '\0')
    constexpr std::string_view kMarker = MARKER_TAR;
    std::array<char, kMarker.size()> marker{};
    in.read(marker.data(), static_cast<std::streamsize>(marker.size()));
    if (memcmp(marker.data(), kMarker.data(), marker.size()) != 0) {
        LOG(L"打包文件格式错误！魔数不匹配！\r\n");
        return; 
    }

    // 读取文件数量
    const uint32_t fileCount = sfm::readLittle<uint32_t>(in);
	LOG(std::format(L"待解包文件数: {}\r\n", fileCount));

    for (uint32_t i = 0; i < fileCount; ++i) {
        // 读取文件名长度
        const uint32_t nameLen = sfm::readLittle<uint32_t>(in);

        // 读取文件名
        std::vector<char> nameBuf(nameLen);
        in.read(nameBuf.data(), nameLen);
        std::string relativePathUTF8(nameBuf.begin(), nameBuf.end());
        std::wstring relativePath = gbkToWstring(relativePathUTF8);

        // 读取文件大小
        const uint64_t fileSize = sfm::readLittle<uint64_t>(in);

        // 生成输出路径
        fs::path outputPath = fs::path(outputFolderPath) / relativePath;
        fs::create_directories(outputPath.parent_path());

		LOG(std::format(L"正在解包: {} 大小: {}字节\r\n", relativePath, fileSize));

        // 写入文件
        std::ofstream out(std::filesystem::path(outputPath), std::ios::binary);
        if (!out) {
			LOG(L"无法创建文件: " + outputPath.wstring() + L"\r\n");
            in.seekg(fileSize, std::ios::cur);
            continue;
        }

        constexpr size_t bufferSize = 4 * 1024 * 1024;
        std::vector<char> buffer(bufferSize);
        uint64_t remaining = fileSize;
        while (remaining > 0) {
            size_t toRead = std::min(bufferSize, remaining);
            in.read(buffer.data(), toRead);
            out.write(buffer.data(), in.gcount());
            remaining -= in.gcount();
        }
        out.close();
    }

    in.close();
	LOG(L"解包完成！\r\n");
}
