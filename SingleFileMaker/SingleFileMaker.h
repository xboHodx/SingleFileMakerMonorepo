#pragma once
#include "pch.h"

using std::wstring;
using std::vector;
using std::cout;
using std::endl;

class SingleFileMaker
{
public:
	SingleFileMaker(const wstring& inputPath, const wstring& outputFile);
	~SingleFileMaker();
	void setEncryption(const int& encryptionType, const std::string& secretKey);
	void setCmpAlgo(const int& algo);
	void setIcoPath(const wstring &path);
	void setVersionParams(const int &i, const wstring &wstr);

	static bool isFile(const wstring& input);
	static wstring getBasename(const wstring& path);
	static size_t getFileSize(const wstring& filename);
	static unsigned int crc32(const std::wstring& filename);
	void cleanupFile(const wstring& filename);

	void makeSingleFile();
	void splitFile(const wstring& filename, vector<wstring>& chunkFiles, bool showProgress = false);
	void compressChunks(vector<wstring>& chunkFiles);
	void spliceAllChunksAndFiles(const vector<wstring>& chunkFiles, const wstring& theFinalFileToBeSplice);
	void spliceChunks(const vector<wstring> &chunkFiles, const wstring &finalCompressedFile);
	void spliceFiles(const wstring &theFinalFileToBeSplice);

#define MARKER_THUNK "-----CHUNK-----\n"

private:
	wstring inputPath;
	bool inputIsFile;
	int chunkNum;
	wstring outputFile;
	std::string hashStr;
	std::string secretKey = "1";
	int enctyptionType = 0;
	int cmpAlgo = 4;
	wstring icoPath = L"";
	vector<wstring> versionParams;
};

