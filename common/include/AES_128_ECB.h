#pragma once
#include <string>

// 打包端(SingleFileMaker)使用
bool encryptor(const std::wstring& inputFile, const std::wstring& outputFile, const std::string& secretKey);

// 解包端(SFXBG)使用
bool decryptor(const std::wstring& inputFile, const std::wstring& outputFile, const std::string& secretKey);
