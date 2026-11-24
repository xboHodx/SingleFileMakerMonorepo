#include "pch.h"
#include "DeCompressor.h"

#include "LOG.h"
#include "GbkAndWstring.h"

static std::mutex m;

// 资源处理的RAII包装器
template<typename T, void(*Deleter)(T)>
class AutoResource {
private:
    T resource;
    bool valid;

public:
    AutoResource() : resource(nullptr), valid(false) {}

    explicit AutoResource(T handle) : resource(handle), valid(handle != nullptr) {}

    ~AutoResource() {
        if (valid && resource) {
            Deleter(resource);
        }
    }

    AutoResource(const AutoResource&) = delete;
    AutoResource& operator=(const AutoResource&) = delete;

    AutoResource(AutoResource&& other) noexcept : resource(other.resource), valid(other.valid) {
        other.valid = false;
        other.resource = nullptr;
    }

    AutoResource& operator=(AutoResource&& other) noexcept {
        if (this != &other) {
            if (valid && resource) {
                Deleter(resource);
            }
            resource = other.resource;
            valid = other.valid;
            other.valid = false;
            other.resource = nullptr;
        }
        return *this;
    }

    T get() const { return resource; }
    operator T() const { return resource; }

    T* operator&() {
        valid = false;
        return &resource;
    }

    bool isValid() const { return valid && resource != nullptr; }
};

// 文件句柄包装器
class FileHandle {
private:
    HANDLE handle;
    bool deleteOnClose;

public:
    FileHandle() : handle(INVALID_HANDLE_VALUE), deleteOnClose(false) {}

    explicit FileHandle(HANDLE h, bool deleteFlag = false)
        : handle(h), deleteOnClose(deleteFlag) {}

    ~FileHandle() {
        if (handle != INVALID_HANDLE_VALUE) {
            if (deleteOnClose) {
                FILE_DISPOSITION_INFO fdi;
                fdi.DeleteFile = TRUE;
                SetFileInformationByHandle(
                    handle,
                    FileDispositionInfo,
                    &fdi,
                    sizeof(FILE_DISPOSITION_INFO));
            }
            CloseHandle(handle);
        }
    }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    FileHandle(FileHandle&& other) noexcept
        : handle(other.handle), deleteOnClose(other.deleteOnClose) {
        other.handle = INVALID_HANDLE_VALUE;
    }

    FileHandle& operator=(FileHandle&& other) noexcept {
        if (this != &other) {
            if (handle != INVALID_HANDLE_VALUE) {
                if (deleteOnClose) {
                    FILE_DISPOSITION_INFO fdi;
                    fdi.DeleteFile = TRUE;
                    SetFileInformationByHandle(
                        handle,
                        FileDispositionInfo,
                        &fdi,
                        sizeof(FILE_DISPOSITION_INFO));
                }
                CloseHandle(handle);
            }
            handle = other.handle;
            deleteOnClose = other.deleteOnClose;
            other.handle = INVALID_HANDLE_VALUE;
        }
        return *this;
    }

    HANDLE get() const { return handle; }
    operator HANDLE() const { return handle; }

    bool isValid() const { return handle != INVALID_HANDLE_VALUE; }

    void setDeleteOnClose(bool flag) { deleteOnClose = flag; }
};

// 创建包装函数，忽略 CloseDecompressor 的返回值
inline void CloseDecompressorWrapper(DECOMPRESSOR_HANDLE handle) {
    CloseDecompressor(handle);  // 忽略返回值
}

// 使用包装函数
using DecompressorHandle = AutoResource<DECOMPRESSOR_HANDLE, CloseDecompressorWrapper>;

// 解压缩文件函数
void DecompressFile(const std::wstring& inputFileName, const std::wstring& outputFileName, const int& cmpAlgo) {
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
        std::wcerr << L"无法打开输入文件: " << inputFileName << std::endl;
        throw std::runtime_error("无法打开输入文件");
    }

    // 获取文件大小
    LARGE_INTEGER fileSize;
    if (!GetFileSizeEx(inputFile, &fileSize) || fileSize.QuadPart > 0xFFFFFFFF) {
        std::wcerr << L"无法获取文件大小或文件大于4GB" << std::endl;
        throw std::runtime_error("文件大小获取失败或文件过大");
    }

    DWORD inputFileSize = fileSize.LowPart;

    // 读取输入文件内容
    std::vector<BYTE> compressedBuffer(inputFileSize);
    DWORD bytesRead;
    if (!ReadFile(inputFile, compressedBuffer.data(), inputFileSize, &bytesRead, NULL) ||
        bytesRead != inputFileSize) {
        std::wcerr << L"读取文件失败: " << inputFileName << std::endl;
        throw std::runtime_error("文件读取失败");
    }

    // 创建输出文件
    FileHandle decompressedFile(CreateFile(
        outputFileName.c_str(),
        GENERIC_WRITE | DELETE,
        0,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL), true);  // 初始设置为删除，成功后取消

    if (!decompressedFile.isValid()) {
        std::wcerr << L"无法创建输出文件: " << outputFileName << std::endl;
        throw std::runtime_error("无法创建输出文件");
    }

    // 创建解压缩器
    DecompressorHandle decompressor;
    if (!CreateDecompressor(cmpAlgo, NULL, &decompressor)) {
        std::wcerr << L"创建解压缩器失败: " << GetLastError() << std::endl;
        throw std::runtime_error("创建解压缩器失败");
    }

    // 查询解压缩缓冲区大小
    SIZE_T decompressedBufferSize;
    SIZE_T decompressedDataSize;

    BOOL success = Decompress(
        decompressor,
        compressedBuffer.data(),
        inputFileSize,
        NULL,
        0,
        &decompressedBufferSize);

    if (!success && GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
        std::cerr << "计算解压缩缓冲区大小失败: " << GetLastError() << std::endl;
        throw std::runtime_error("计算解压缩缓冲区大小失败");
    }

    // 分配解压缩缓冲区
    std::vector<BYTE> decompressedBuffer(decompressedBufferSize);

    // 执行解压缩
    auto startTime = GetTickCount64();

    success = Decompress(
        decompressor,
        compressedBuffer.data(),
        inputFileSize,
        decompressedBuffer.data(),
        decompressedBufferSize,
        &decompressedDataSize);

    if (!success) {
        std::wcerr << L"解压缩数据失败: " << GetLastError() << std::endl;
        throw std::runtime_error("解压缩数据失败");
    }

    auto endTime = GetTickCount64();
    double timeDuration = (endTime - startTime) / 1000.0;

    // 写入解压缩数据
    DWORD bytesWritten;
    success = WriteFile(
        decompressedFile,
        decompressedBuffer.data(),
        static_cast<DWORD>(decompressedDataSize),
        &bytesWritten,
        NULL);

    if (!success || bytesWritten != decompressedDataSize) {
        std::wcerr << L"写入解压缩数据失败: " << GetLastError() << std::endl;
        throw std::runtime_error("写入解压缩数据失败");
    }

    // 取消删除标记
    decompressedFile.setDeleteOnClose(false);

    // 输出结果
    std::lock_guard<std::mutex> lock(m);
    std::wcout << L"压缩文件大小: " << inputFileSize
        << L"; 解压后大小: " << decompressedDataSize << std::endl;
    std::wcout << L"解压缩时间(不包括I/O): " << timeDuration << L" 秒" << std::endl;
    std::wcout << L"文件解压缩完成。" << std::endl;
}

bool decompressor(const std::wstring& inputFileName, const std::wstring& outputFileName, const int& cmpAlgo)
{
    try {
        DecompressFile(inputFileName, outputFileName, cmpAlgo);
        return true;
    }
    catch (const std::exception& e) {
        LOG(L"解压缩失败: " + gbkToWstring(e.what()));
        std::cerr << "错误: " << e.what() << '\n' << std::endl;
        return false;
    }
}