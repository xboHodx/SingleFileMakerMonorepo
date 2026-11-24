#pragma once
#include "pch.h"

#include "ConfigParser.h"

using std::string;
using std::wstring;
using std::ifstream;
using std::ofstream;

class SFX
{
public:
	SFX();
	~SFX();

	static unsigned int crc32(const wstring& filename);
	void cleanupFile(const std::wstring& filename);

	void depackTheSingleFile();
	bool separateSelfToFiles(const std::wstring& configFileName, const std::wstring& outputFileName);
	void readConfigAndHead(const wstring& configFileName, const wstring& mergedFileName);
	void separateFileToChunks(const wstring& mergedFileName, std::vector<wstring> & compressedChunkNames);
	void decompressChunks(std::vector<wstring>& compressedChunkNames, std::vector<wstring> &decompressedChunkNames);
	void spliceChunks(std::vector<wstring>& decompressedChunkNames, wstring& decompressedFileName);


#define MARKER_FILE "-----FILE-----"
#define MARKER_THUNK "-----CHUNK-----\n"

private:
	wstring outputFolder = ConfigParser::expandEnvWindows(L"%temp%\\sfx_temp_output\\");
	ConfigParser configParser;
	string typeStr, hashStr;
	std::filesystem::path nameStr;
	int chunkNum;
	string secretKey = "1";
	int encryptionType = 0;
	int cmpAlgo;
};

