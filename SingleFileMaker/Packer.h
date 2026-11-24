#pragma once
#include "pch.h"

using std::wstring;
using std::vector;

struct FileEntry {
	// 文件条目信息：记录文件的完整路径和相对于目标根目录的相对路径
	std::wstring relativePath;
	std::wstring fullPath;
};

class Packer
{
public:
	Packer(wstring folderPath, wstring outputPath);
	~Packer();

#define MARKER_TAR "----MY-TAR----"

	static void EnumerateFiles(const wstring& directory, vector<FileEntry>& files);
	static wstring sanitizePath(wstring path);
	static void writeHeader(std::ofstream& out, uint32_t fileCount);
	void writeFileEntry(std::ofstream& out, const FileEntry& file);
	void packFolder();

private:
	wstring folderPath;
	wstring outputFile;
};

