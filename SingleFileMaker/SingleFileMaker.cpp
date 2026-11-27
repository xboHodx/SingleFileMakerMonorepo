#include "pch.h"
#include "SingleFileMaker.h"

#include "Packer.h"
#include "Compressor.h"
#include "GbkAndWstring.h"
#include "ThreadPool.h"
#include "AES_128_ECB.h"
#include "LOG.h"
#include "ChangeIco.h"
#include "ChangeVersion.h"

namespace fs = std::filesystem;
using std::string;

SingleFileMaker::SingleFileMaker(const wstring& inputPath, const wstring& outputFile)
	: inputPath(std::move(inputPath)), outputFile(std::move(outputFile))
{
	chunkNum = 32;
	versionParams.resize(8, L"");
}

void SingleFileMaker::makeSingleFile()
{
	Sleep(500);
	if (!icoPath.empty())
	{
		LOG(L"正在修改图标...\r\n");
		ChangeIco(L"SFXBG.exe", icoPath);
	}

	Sleep(500);

	// 修改SFX头的version数据
	if (changeVersionData(L"SFXBG.exe", versionParams)){
		LOG(L"修改SFX头的version数据成功\r\n");
	}
	else {
		LOG(L"修改SFX头的version数据失败\r\n");
		return;
	}

	// 判断文件类型
	try{
		inputIsFile = isFile(inputPath);
	}
	catch (const std::exception& e) {
		LOG(L"错误: " + gbkToWstring(e.what()));
		return;
	}
	wstring archiveToProcess; // 待处理的归档文件

	if (inputIsFile) {
		LOG(L"检测到输入为: 文件\r\n");
		archiveToProcess = inputPath;
	}
	else {
		LOG(L"检测到输入为: 文件夹\r\n");
		archiveToProcess = L"temp_archive.bin";
		Packer packer(inputPath, archiveToProcess);
		packer.packFolder();
	}

	// 计算待处理文件 CRC32 校验码（以16进制字符串形式存储）
	LOG(L"正在计算文件校验和...\r\n");
	unsigned int hashVal = crc32(archiveToProcess);
	std::stringstream ss;
	ss << std::hex << hashVal;
	hashStr = ss.str();
	LOG(L"文件校验和: " + gbkToWstring(hashStr) + L"\r\n");

	// 切分
	vector<wstring> chunkFiles;
	splitFile(archiveToProcess, chunkFiles, true);
	LOG(L"切分完成\r\n");
	LOG(L"============================================\r\n");

	// 压缩各块
	compressChunks(chunkFiles);
	LOG(L"压缩完成\r\n");
	LOG(L"============================================\r\n");

	// 合并压缩块
	wstring finalCompressedFile = L"finalCompressedFile.cmp";
	spliceChunks(chunkFiles, finalCompressedFile);
	wstring theFinalFileToBeSplice = finalCompressedFile;

	// 加密文件
	if (enctyptionType > 0) {
		wstring encryptedFile = finalCompressedFile + L".enc";
		LOG(L"正在加密文件...\r\n");
		if(encryptor(finalCompressedFile, encryptedFile, secretKey)){
			LOG(L"加密完成\r\n");
			cleanupFile(finalCompressedFile);
			theFinalFileToBeSplice = encryptedFile;
		}
		else {
			LOG(L"加密失败\r\n");
			return;
		}
	}

	// 合并文件
	try{
		spliceFiles(theFinalFileToBeSplice);
	}
	catch (const std::exception& e){
		LOG(L"合并文件失败, 错误: " + gbkToWstring(e.what()));
	}


}

SingleFileMaker::~SingleFileMaker() {
	// 删除临时文件

}

void SingleFileMaker::setEncryption(const int& encryptionType, const std::string& secretKey)
{
	this->enctyptionType = encryptionType;
	this->secretKey = secretKey;
}
void SingleFileMaker::setCmpAlgo(const int& algo)
{
	this->cmpAlgo = algo;
}

void SingleFileMaker::setIcoPath(const wstring& path)
{
	this->icoPath = path;
}

void SingleFileMaker::setVersionParams(const int& i, const wstring& wstr)
{
	if (i < 0 || i >= versionParams.size()) {
		LOG(L"版本参数索引越界\r\n");
		return;
	}
	versionParams[i] = wstr;
	LOG(L"设置版本参数成功: 第" + std::to_wstring(i) + L"个参数 = " + wstr + L"\r\n");
}

/////////////
// 其他函数 //
/////////////

bool SingleFileMaker::isFile(const wstring& input) {
	// 判断路径是否存在
	if (!std::filesystem::exists(input)) {
		throw std::runtime_error("未找到文件或文件夹");
	}

	return fs::is_regular_file(input);
}

wstring SingleFileMaker::getBasename(const wstring& path) {
	size_t slashPos = path.find_last_of(L"/\\");
	if (slashPos == wstring::npos)
		return path;
	else
		return path.substr(slashPos + 1);
}

size_t SingleFileMaker::getFileSize(const wstring& filename) {
	std::ifstream in(std::filesystem::path(filename), std::ios::binary | std::ios::ate);
	if (!in)
		return 0;
	return in.tellg();
}

// 清理文件（忽略删除失败情况）
void SingleFileMaker::cleanupFile(const wstring& filename) {
	try {
		fs::remove(filename);
		LOGDEBUG(L"删除文件成功: " + filename + L"\r\n");
	}
	catch (const std::exception& e) {
		LOGDEBUG(L"删除文件失败: " + filename + L"\r\n");
		LOGDEBUG(L"错误: " + gbkToWstring(e.what()) + L"\r\n");
	}
}

/////////////
// 校验模块 //
/////////////

// CRC32 算法实现（简单版本，用于校验）
unsigned int SingleFileMaker::crc32(const std::wstring& filename) {
	std::ifstream file(std::filesystem::path(filename), std::ios::binary);
	if (!file)
		return 0;
	unsigned int crc = 0xFFFFFFFF;
	unsigned int table[256];
	// 构建 CRC32 表
	for (unsigned int i = 0; i < 256; i++) {
		unsigned int c = i;
		for (int j = 0; j < 8; j++) {
			if (c & 1)
				c = 0xEDB88320L ^ (c >> 1);
			else
				c = c >> 1;
		}
		table[i] = c;
	}

	char buffer[4096];
	while (file.read(buffer, sizeof(buffer)) || file.gcount()) { // gcount()返回上一次 read()、getline() 或 get() 等读取操作 实际读取的字节数
		const size_t count = file.gcount();
		for (size_t i = 0; i < count; i++) {
			crc = table[(crc ^ static_cast<unsigned char>(buffer[i])) & 0xFF] ^ (crc >> 8);
		}
	}
	return crc ^ 0xFFFFFFFF;
}

/////////////
// 切分模块 //
/////////////

void SingleFileMaker::splitFile(const wstring& filename, vector<wstring>& chunkFiles, bool showProgress)
{
	std::ifstream in(std::filesystem::path(filename), std::ios::binary);
	if (!in) {
		LOG((L"无法打开待切分文件: " + filename).data());
		return;
	}

	in.seekg(0, std::ios::end);
	uint64_t fileSize = in.tellg();
	in.seekg(0, std::ios::beg);

	uint64_t baseChunkSize = fileSize / chunkNum;
	uint64_t remainder = fileSize % chunkNum;

	LOG((L"文件大小: " + std::to_wstring(fileSize) + L" 字节\r\n").data());

	for (int i = 0; i < chunkNum; i++) {
		wstring s = L"1";
		LOGRPL(L"分割进度: " + s + std::to_wstring(i * 100 / chunkNum) + L"%");

		wstring chunkName = L"chunk_" + std::to_wstring(i) + L".bin";
		chunkFiles.push_back(chunkName);
		std::ofstream out(std::filesystem::path(chunkName), std::ios::binary);
		if (!out){
			LOG((L"无法创建块文件: " + chunkName + L"\r\n").data());
		}
		// 前 remainder 个块多读一个字节
		size_t currentChunkSize = baseChunkSize + (i < remainder ? 1 : 0);
		vector<char> buffer(currentChunkSize);
		in.read(buffer.data(), currentChunkSize);
		out.write(buffer.data(), in.gcount());
		out.close();
	}
	LOGRPL(L"分割进度: 100%\r\n");
	in.close();

	if (!inputIsFile) {
		cleanupFile(filename);
	}
}

/////////////
// 压缩模块 //
/////////////

void SingleFileMaker::compressChunks(std::vector<std::wstring>& chunkFiles)
{
	ThreadPool pool(std::thread::hardware_concurrency()); // 自动根据硬件线程数创建池

	std::vector<std::future<void>> results;

	for (const auto& chunk : chunkFiles) {
		results.emplace_back(
			pool.submit([this, chunk]() {
				std::wstring compressedFile = chunk + L".cmp";
				compressor(chunk, compressedFile, cmpAlgo);
				})
		);
	}

	for (auto& fut : results) {
		fut.get();
	}

	for (auto& chunk : chunkFiles) {
		cleanupFile(chunk);
		chunk += L".cmp";
	}
}

///////////////
//  合并所有  //
///////////////

void SingleFileMaker::spliceAllChunksAndFiles(
	const std::vector<std::wstring>& chunkFiles,
	const std::wstring& theFinalFileToBeSplice)
{
	const std::string FILEMARKER = "-----FILE-----";

	LOG(L"开始多线程读取chunk文件...\r\n");

	// 异步读取所有chunk文件内容到内存
	std::vector<std::future<std::vector<char>>> futures;
	for (const auto& chunkFile : chunkFiles) {
		futures.emplace_back(std::async(std::launch::async, [chunkFile]() -> std::vector<char> {
			std::ifstream in(std::filesystem::path(chunkFile), std::ios::binary);
			if (!in) {
				LOG(L"无法打开压缩块文件: " + chunkFile + L"\r\n");
				return {};
			}
			in.seekg(0, std::ios::end);
			auto size = in.tellg();
			in.seekg(0, std::ios::beg);
			std::vector<char> buffer((size_t)size);
			in.read(buffer.data(), size);
			return buffer;
			}));
	}

	// 打开最终输出文件
	std::ofstream finalOut(std::filesystem::path(outputFile), std::ios::binary);
	if (!finalOut) {
		LOG(L"无法创建最终输出文件: " + theFinalFileToBeSplice + L"\r\n");
		return;
	}

	// 写入SFX头
	{
		wstring SFX = L"SFXBG.exe";
		std::ifstream inSFX(std::filesystem::path(SFX), std::ios::binary);
		if (!inSFX) {
			std::cerr << "无法打开 SFXBG.exe" << std::endl;
			return;
		}
		finalOut << inSFX.rdbuf();
	}

	// 写入FILEMARKER
	finalOut.write(FILEMARKER.c_str(), FILEMARKER.size());

	// 写入config.ini
	{
		wstring CFG = L"config.ini";
		std::ifstream inCFG(std::filesystem::path(CFG), std::ios::binary);
		if (!inCFG) {
			std::cerr << "无法打开 config.ini" << std::endl;
			return;
		}
		finalOut << inCFG.rdbuf();
	}

	// 写入FILEMARKER
	finalOut.write(FILEMARKER.c_str(), FILEMARKER.size());

	// 写入元信息头
	wstring basename = getBasename(inputPath);
	finalOut << "TYPE:" << (inputIsFile ? "FILE" : "DIR")
		<< " NAME:" << fs::path(basename)
		<< " HASH:" << hashStr
		<< " CHUNKS:" << chunkNum
		<< " ENTRYT:" << enctyptionType
		<< " CMPALGO:" << cmpAlgo << '\n';

	// 等待所有chunk读取完成并写入
	std::cout << "写入chunk数据..." << std::endl;

	bool first = true;
	for (size_t i = 0; i < futures.size(); ++i) {
		auto chunkData = futures[i].get();
		if (chunkData.empty()) {
			std::cerr << "chunk文件读取失败，跳过第 " << i << " 个文件" << std::endl;
			continue;
		}
		if (!first) {
			//finalOut.write(MARKER_THUNK.c_str(), MARKER_THUNK.size());
			finalOut.write(MARKER_THUNK, strlen(MARKER_THUNK));
		}
		first = false;

		finalOut.write(chunkData.data(), chunkData.size());

		std::cout << "\r合并进度: " << std::setw(3) << ((i + 1) * 100 / futures.size()) << "%" << std::flush;
	}
	std::cout << std::endl;

	finalOut.close();

	std::cout << "合并完成，输出文件为：" << fs::path(outputFile) << std::endl;

	// 删除chunk文件
	std::cout << "正在删除临时压缩文件..." << std::endl;
	for (const auto& fileName : chunkFiles) {
		cleanupFile(fileName);
	}
	std::cout << "删除完成" << std::endl;

	
}


///////////////
// 合并压缩块 //
///////////////

void SingleFileMaker::spliceChunks(const std::vector<wstring>& chunkFiles, const wstring& finalCompressedFile)
{
	LOG(L"正在合并压缩块...\r\n");

	// 用固定大小的线程池并发读取, 避免每个 chunk 都起一个 std::async 线程
	ThreadPool pool;

	// 用于存储每个chunk的文件内容（异步任务）
	std::vector<std::future<std::vector<char>>> futures;
	futures.reserve(chunkFiles.size());

	// 启动异步读取任务
	for (const auto& chunk : chunkFiles) {
		futures.push_back(pool.submit([chunk]() -> std::vector<char> {
			std::ifstream in(std::filesystem::path(chunk), std::ios::binary | std::ios::ate);
			if (!in) {
				LOG((L"无法打开压缩块文件: " + chunk + L"\r\n").data());
				return {};
			}
			auto size = in.tellg();
			in.seekg(0);

			std::vector<char> buffer(size);
			in.read(buffer.data(), size);
			in.close();
			return buffer;
			}));
	}

	// 打开最终输出文件
	std::ofstream out(std::filesystem::path(finalCompressedFile), std::ios::binary);
	if (!out) {
		LOG((L"无法创建输出压缩文件：" + finalCompressedFile + L"\r\n").data());
		return;
	}

	// 顺序写入各chunk内容，并插入MARKER_THUNK（除第一个）
	for (size_t i = 0; i < chunkFiles.size(); ++i) {
		if (i != 0)
			out << MARKER_THUNK;

		std::vector<char> buffer = futures[i].get();  // 等待并获取每块数据
		if (buffer.empty())
			continue;

		out.write(buffer.data(), buffer.size());

		LOGRPL(L"合并进度: " + std::to_wstring(((i + 1) * 100 / chunkFiles.size())) + L"%");
	}

	out.close();

	LOG(L"\r\n");
	LOG(L"合并完成，输出文件为: " + finalCompressedFile + L"\r\n");

	LOG(L"正在删除合并前的临时压缩文件\r\n");
	for (const auto& fileName : chunkFiles) {
		cleanupFile(fileName);
	}
	LOG(L"删除完成\r\n");
}

/////////////
// 合并文件 //
/////////////

void SingleFileMaker::spliceFiles(const wstring& theFinalFileToBeSplice)
{
	const std::string FILEMARKER = "-----FILE-----";
	std::ofstream finalOut(std::filesystem::path(outputFile), std::ios::binary);

	// 写入SFX头
	wstring SFX = L"SFXBG.exe";
	std::ifstream inSFX(std::filesystem::path(SFX), std::ios::binary);
	if (!inSFX) {
		throw std::runtime_error("无法打开 SFXBG.exe");
	}
	finalOut << inSFX.rdbuf();
	inSFX.close();

	finalOut.write(FILEMARKER.c_str(), FILEMARKER.size());

	// 写入comfig.ini
	wstring CFG = L"config.ini";
	std::ifstream inCFG(std::filesystem::path(CFG), std::ios::binary);
	if (!inCFG) {
		throw std::runtime_error("无法打开 config.ini");
	}
	finalOut << inCFG.rdbuf();
	inCFG.close();

	finalOut.write(FILEMARKER.c_str(), FILEMARKER.size());

	// 写入head
	wstring basename = getBasename(inputPath);
	finalOut << "TYPE:" << (inputIsFile ? "FILE" : "DIR")
		<< " NAME:" << fs::path(basename)
		<< " HASH:" << hashStr
		<< " CHUNKS:" << chunkNum
		<< " ENTRYT:" << enctyptionType
		<< " CMPALGO:" << cmpAlgo << '\n';

	// 写入实际压缩包
	std::ifstream inCMP(std::filesystem::path(theFinalFileToBeSplice), std::ios::binary);
	if (!inCMP) {
		throw std::runtime_error("无法打开 " + wstringToGbk(theFinalFileToBeSplice));
	}
	finalOut << inCMP.rdbuf();
	inCMP.close();

	finalOut.close();

	LOG(L"合并完成，输出文件为: " + outputFile + L"\r\n");
	cleanupFile(theFinalFileToBeSplice);
}
