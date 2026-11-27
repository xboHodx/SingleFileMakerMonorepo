#include "pch.h"
#include "Compressor.h"
#include "GbkAndWstring.h"
#include "LOG.h"

using std::cout;
using std::cerr;
using std::endl;

// 创建包装函数，忽略 CloseCompressor 的返回值
inline void static CloseCompressorWrapper(COMPRESSOR_HANDLE handle) {
    CloseCompressor(handle);  // 忽略返回值
}

// 使用包装函数
using CompressorHandle = AutoResource<COMPRESSOR_HANDLE, CloseCompressorWrapper>;

// 压缩文件函数
void static CompressFile(const std::wstring& inputFileName, const std::wstring& outputFileName, const int& cmpAlgo) {
    // 打开输入文件
    FileHandle inputFile(CreateFile(
        inputFileName.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL));

    if (!inputFile.isValid()) {
        throw std::runtime_error("无法打开输入文件" + wstringToGbk(inputFileName));
    }

    // 获取文件大小
    LARGE_INTEGER fileSize;
    if (!GetFileSizeEx(inputFile, &fileSize) || fileSize.QuadPart > 0xFFFFFFFF) {
        throw std::runtime_error("文件大小获取失败或文件过大" + wstringToGbk(inputFileName));
    }

    DWORD inputFileSize = fileSize.LowPart;

    // 读取输入文件内容
    std::vector<BYTE> inputBuffer(inputFileSize);
    DWORD bytesRead;
    if (!ReadFile(inputFile, inputBuffer.data(), inputFileSize, &bytesRead, NULL) ||
        bytesRead != inputFileSize) {
        throw std::runtime_error("文件读取失败" + wstringToGbk(inputFileName));
    }

    // 创建输出文件
    FileHandle compressedFile(CreateFile(
        outputFileName.c_str(),
        GENERIC_WRITE | DELETE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL), true);  // 初始设置为删除，成功后取消

    if (!compressedFile.isValid()) {
        throw std::runtime_error("无法创建输出文件" + wstringToGbk(outputFileName));
    }

    // 创建压缩器
    CompressorHandle compressor;
    if (!CreateCompressor(cmpAlgo, NULL, &compressor)) {
        throw std::runtime_error("创建压缩器失败" + std::to_string(GetLastError()));
    }

    // 查询压缩缓冲区大小
    SIZE_T compressedBufferSize;
    SIZE_T compressedDataSize;

    BOOL success = Compress(
        compressor,
        inputBuffer.data(),
        inputFileSize,
        NULL,
        0,
        &compressedBufferSize);

    if (!success && GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        throw std::runtime_error("计算压缩缓冲区大小失败" + std::to_string(GetLastError()));
    }

    // 分配压缩缓冲区
    std::vector<BYTE> compressedBuffer(compressedBufferSize);

    // 执行压缩
    auto startTime = GetTickCount64();

    success = Compress(
        compressor,
        inputBuffer.data(),
        inputFileSize,
        compressedBuffer.data(),
        compressedBufferSize,
        &compressedDataSize);

    if (!success) {
        throw std::runtime_error("压缩数据失败" + std::to_string(GetLastError()));
    }

    auto endTime = GetTickCount64();
    double timeDuration = (endTime - startTime) / 1000.0;

    // 写入压缩数据
    DWORD bytesWritten;
    success = WriteFile(
        compressedFile,
        compressedBuffer.data(),
        static_cast<DWORD>(compressedDataSize),
        &bytesWritten,
        NULL);

    if (!success || bytesWritten != compressedDataSize) {
        throw std::runtime_error("写入压缩数据失败" + std::to_string(GetLastError()));
    }

    // 取消删除标记
    compressedFile.setDeleteOnClose(false);

    // 输出结果：osyncstream 保证多线程写同一个流时整段输出不会交错
    std::osyncstream out(std::cout);
    out << "文件压缩完成: " << wstringToGbk(inputFileName) << '\n';
    out << "压缩后大小: " << compressedDataSize << '\n';
    out << "压缩时间(不包括I/O): " << timeDuration << " 秒" << std::endl;
}

bool compressor(const std::wstring &inputFile, const std::wstring &outputFile, const int& cmpAlgo) {
    try {
        CompressFile(inputFile, outputFile, cmpAlgo);
        return 1;
    }
    catch (const std::exception& e) {
		cerr << "压缩失败: " << e.what() << endl;
        return 0;
    }
}