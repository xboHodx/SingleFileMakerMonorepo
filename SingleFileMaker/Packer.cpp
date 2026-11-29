#include "pch.h"
#include "Packer.h"
#include "GbkAndWstring.h"
#include "LOG.h"
#include "Binary.h"

namespace fs = std::filesystem;

Packer::Packer(wstring folder, wstring output)
	: folderPath(std::move(folder)), outputFile(std::move(output))
{
}

Packer::~Packer(){
	LOG(L"文件打包完成\r\n");
}

wstring Packer::sanitizePath(wstring path) {
	// 如果文件夹路径最后有\，则去掉
	if (path.ends_with(L'\\') || path.ends_with(L'/'))
		path.pop_back();
	return path;
} 

void Packer::writeHeader(std::ofstream& out, uint32_t fileCount) {
	// 写入固定魔数，便于以后识别格式 // 14 字节, 不含结尾 '\0'
	constexpr std::string_view marker = MARKER_TAR;
	static_assert(marker.size() == 14);
	out.write(marker.data(), static_cast<std::streamsize>(marker.size()));
	sfm::writeLittle(out, fileCount);
}

void Packer::writeFileEntry(std::ofstream& out, const FileEntry& file)
{
	std::string relativePathUTF8 = wstringToGbk(file.relativePath);

	// 写入文件相对路径(含名)长度和相对路径(含名)
	uint32_t nameLen = static_cast<uint32_t>(relativePathUTF8.size());
	sfm::writeLittle(out, nameLen);
	out.write(relativePathUTF8.c_str(), nameLen);

	// 打开文件读取数据
	std::ifstream in(std::filesystem::path(file.fullPath), std::ios::binary);
	if (!in) {
		LOG(L"无法打开文件: " + file.fullPath + L"\r\n");
		return;
	}

	// 获取文件大小
	in.seekg(0, std::ios::end);
	uint64_t fileSize = static_cast<uint64_t>(in.tellg());
	in.seekg(0, std::ios::beg);
	// 写入文件大小(8字节)
	sfm::writeLittle(out, fileSize);

	// 以4096字节位缓冲区读取并写入文件数据
	constexpr size_t bufferSize = 4096;
	vector<char> buffer(bufferSize);
	while (in) {
		in.read(buffer.data(), bufferSize);
		std::streamsize bytesRead = in.gcount();
		if (bytesRead > 0)
			out.write(buffer.data(), bytesRead);
	}
	in.close();
}

void Packer::packFolder() {
	// 如果文件夹路径最后有\，则去掉
	folderPath = sanitizePath(std::move(folderPath));
		
	// 获取指定文件夹下的所有文件条目
	vector<FileEntry> files;
	EnumerateFiles(folderPath, files);

	// 打开输出文件
	std::ofstream out(std::filesystem::path(outputFile), std::ios::binary);
	if (!out) {
		LOG(L"无法打开输出文件: " + outputFile + L"\r\n");
		return;
	}

	// 写入文件数量和固定魔数
	writeHeader(out, static_cast<uint32_t>(files.size()));

	// 遍历所有文件，写入每个文件的文件名、大小以及内容
	for (const auto& file : files) {
		LOG(L"正在打包: " + file.relativePath + L"\r\n");
		writeFileEntry(out, file);
	}

	out.close();
	LOG(L"文件打包完成: " + outputFile + L"\r\n");
}

void Packer::EnumerateFiles(const wstring& directory, vector<FileEntry>& files) {
	for (const auto& entry : fs::recursive_directory_iterator(directory)) {
		if (entry.is_regular_file()) {
			std::ifstream in(std::filesystem::path(entry.path()), std::ios::binary);
			if (!in) {
				LOG(L"无法打开文件: " + entry.path().wstring() + L"\r\n");
				continue;
			}

			FileEntry fe;
			fe.fullPath = entry.path().wstring();
			fe.relativePath = fs::relative(entry.path(), directory).wstring();
			files.push_back(fe);
		}
	}

	// 按相对路径排序: 目录遍历顺序依赖文件系统, 排序后同样的输入才每次生成同样的归档
	std::ranges::sort(files, std::less{}, &FileEntry::relativePath);
}
	//// 构建搜索路径，例如 "C:\MyFolder\*\"
	//wstring searchPath = baseDir + relativeDir + L"\\*";
	//WIN32_FIND_DATAW findData;
	//HANDLE hFind = FindFirstFileW(searchPath.c_str(), &findData);

	//if (hFind == INVALID_HANDLE_VALUE)
	//	return;

	//do {
	//	wstring name = findData.cFileName;

	//	//忽略 . (当前目录) 和 .. (上级目录)
	//	if (name == L"." || name == L"..")
	//		continue;

	//	// FILE_ATTRIBUTE_DIRECTORY 是 dwFileAttributes 的一个位, 所以要用 & 而不是 &&
	//	if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
	//		EnumerateFiles(baseDir, relativeDir + L"\\" + name, files);
	//	}
	//	else {
	//		FileEntry entry;
	//		entry.fullPath = baseDir + relativeDir + L"\\" + name;
	//		entry.relativePath = relativeDir + L"\\" + name;

	//		// 如果 relativeDir 为空，则可能会在文件名之前带有一个"\"
	//		if (!entry.relativePath.empty() && entry.relativePath[0] == L'\\')
	//			entry.relativePath.erase(0, 1);
	//		files.push_back(entry);
	//	}
	//} while (FindNextFileW(hFind, &findData));

	//FindClose(hFind); // 防止句柄泄漏
