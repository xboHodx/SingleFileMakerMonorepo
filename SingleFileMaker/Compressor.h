#pragma once
#include "pch.h"

bool compressor(const std::wstring& inputFile, const std::wstring& outputFile, const int &cmpAlgo);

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

    // 禁止拷贝构造和拷贝赋值，防止资源重复释放
    AutoResource(const AutoResource&) = delete; // 禁止拷贝构造函数
    AutoResource& operator=(const AutoResource&) = delete; // 禁止拷贝赋值运算符

    // 移动构造
    AutoResource(AutoResource&& other) noexcept : resource(other.resource), valid(other.valid) {
        other.valid = false;
        other.resource = nullptr;
    }

    // 移动赋值
    AutoResource& operator=(AutoResource&& other) noexcept {
        if (this != &other) {
            if (valid && resource) { // 先释放自身当前资源
                Deleter(resource);
            }
            resource = other.resource; // 再接管other资源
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