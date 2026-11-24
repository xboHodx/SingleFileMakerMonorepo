#pragma once
#include "pch.h"

class Unpacker
{
public:
    Unpacker(std::wstring inputFile, std::wstring outputFolder);
    ~Unpacker();

    void unpack();

private:
    std::wstring inputFilePath;
    std::wstring outputFolderPath;

    std::wstring sanitizePath(std::wstring path);
};
