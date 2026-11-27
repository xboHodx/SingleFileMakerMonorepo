#include "pch.h"

#include "SFX.h"
#include "LOG.h"
#include "DeCompressor.h"
#include "ThreadPool.h"

#include "GbkAndWstring.h"
#include "Unpacker.h"
#include "AES_128_ECB.h"

using std::cout;
using std::endl;
namespace fs = std::filesystem;

SFX::SFX()
{
    system("mkdir %temp%\\sfx_temp_output");
}

SFX::~SFX()
{
    system("rd /s /q %temp%\\sfx_temp_output");
}

///////////

unsigned int SFX::crc32(const wstring& filename)
{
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

////////////

void SFX::cleanupFile(const std::wstring& filename)
{
    try{
		fs::remove(filename);
        LOGDEBUG(L"删除文件成功: " + filename + L"\r\n");
    }
    catch (const std::exception& e){
		LOGDEBUG(L"删除文件失败: " + filename + L"\r\n");
		LOGDEBUG(L"错误: " + gbkToWstring(e.what()) + L"\r\n");
    }
}

void SFX::depackTheSingleFile()
{
    // 分离文件
	wstring configFileName = outputFolder + L"config.ini";
	wstring theThirdFileName = outputFolder + L"theThirdFile.bin.enc";
	bool IsSucceed = separateSelfToFiles(configFileName, theThirdFileName);
	if (!IsSucceed) {
		LOG(L"分离文件失败\r\n");
		return;
	}
	LOG(L"分离文件成功\r\n");

    readConfigAndHead(configFileName, theThirdFileName);

    // 解密
	if (encryptionType > 0){
        LOG(L"文件已加密, 请输入密码: \r\n");
        secretKey = wstringToGbk(ShowInputDialog(nullptr));
		wstring decryptedFileName = outputFolder + L"decryptedFile.bin";

		bool decryptSuc = decryptor(theThirdFileName, decryptedFileName, secretKey);
		if (decryptSuc){
			LOG(L"解密文件成功\r\n");
			cleanupFile(theThirdFileName);
			theThirdFileName = decryptedFileName;
		}
		else{
			LOG(L"解密文件失败\r\n");
			cleanupFile(theThirdFileName);
			return;
		}
	}
    else{
		LOG(L"文件未加密\r\n");
    }

    // 切分
    std::vector<wstring> compressedChunkNames;
    separateFileToChunks(theThirdFileName, compressedChunkNames);

    // 解压
    std::vector<wstring> decompressedChunkNames;
    decompressChunks(compressedChunkNames, decompressedChunkNames);

    // 合并
    wstring decompressedFileName = outputFolder + L"decompressedFile.bin";
	spliceChunks(decompressedChunkNames, decompressedFileName);

	// 计算哈希值
	LOG(L"计算哈希值...\r\n");
    const unsigned int hashVal = crc32(decompressedFileName);
    const std::string hashHex = std::format("{:x}", hashVal);
    LOG(L"哈希值为: " + gbkToWstring(hashHex) + L"\r\n");
    if (hashHex == hashStr) {
		LOG(L"哈希值匹配成功\r\n");
	}
	else {
		LOG(L"哈希值不匹配" + gbkToWstring(hashStr) +  L"\r\n");
		cleanupFile(decompressedFileName);
		return;
    }

    // 解包
    if (typeStr == "DIR"){
        wstring releasePath = ConfigParser::expandEnvWithS(configParser.getWstring("RUNTIME.RELEASEPATH"));
        if (releasePath == L"") releasePath = ConfigParser::expandEnvWithS(L"%temp%");
        if (releasePath.ends_with(L'\\')) releasePath.pop_back();
        wstring outputDir = releasePath + L"\\sfxtmp";
        LOG(outputDir + L"\r\n");

	    Unpacker unpacker(decompressedFileName, outputDir);
	    unpacker.unpack();
	    try{
	    	fs::rename(fs::path(outputDir), releasePath + L"\\" + nameStr.wstring());
	    }
		catch (const std::exception& e) {
            LOG(L"重命名文件夹失败: " + gbkToWstring(e.what()) + L"\r\n");
		}
		cleanupFile(decompressedFileName);
	}
	else if (typeStr == "FILE") {
		// 解包到文件
		fs::rename(fs::path(decompressedFileName), nameStr);
    }
    else {
		LOG(L"未知的类型: " + gbkToWstring(typeStr) + L"\r\n");
	    cleanupFile(decompressedFileName);
    }
    cleanupFile(configFileName);

    // 运行
    configParser.preScript(configParser);

    configParser.runtimeScript(configParser);

    configParser.postScript(configParser);

}

bool SFX::separateSelfToFiles(const std::wstring& configFileName, const std::wstring& outputFileName)
{
	wchar_t selfPath[MAX_PATH];
	GetModuleFileNameW(nullptr, selfPath, MAX_PATH);

	std::ifstream selfFile(std::filesystem::path(selfPath), std::ios::binary);
	if (!selfFile) {
		LOG(L"无法打开自身文件: " + wstring(selfPath) + L"\r\n");
		return false;
	}

	// 分块读取文件内容到缓冲区
	constexpr size_t chunkSize = 4  * 1024 * 1024; // 每次读取 1MB
	std::vector<char> buffer;
	std::vector<char> chunk(chunkSize);

    while (!selfFile.eof()) {
        selfFile.read(chunk.data(), chunkSize);
        buffer.insert(buffer.end(), chunk.begin(), chunk.begin() + selfFile.gcount());
    }
    selfFile.close();

	// 查找文件分隔符
	std::string marker = MARKER_FILE;

    auto findMarker = [&](int i, size_t startOffset = 0) -> size_t {
        if (startOffset >= buffer.size()) {
            throw std::out_of_range("起始位置超出缓冲区范围");
        }

        auto begin = buffer.begin() + startOffset;
        auto end = buffer.end();

        int count = 0;
        while (begin != end) {
            auto it = std::search(begin, end, marker.begin(), marker.end());
            if (it == end) {
                throw std::runtime_error(std::format("未找到正向第 {} 个分隔符", i));
            }

            ++count;
            if (count == i) {
                return std::distance(buffer.begin(), it);
            }

            begin = it + marker.size();  // 继续向后查找
        }

        throw std::runtime_error(std::format("未找到正向第 {} 个分隔符", i));
    };

    try {
        // 查找后两个分隔符
        size_t idx1 = findMarker(2);
        size_t idx2 = findMarker(1, idx1 + marker.size());

        // 输出 config 文件
        std::ofstream configFile(std::filesystem::path(configFileName), std::ios::binary);
        configFile.exceptions(std::ofstream::failbit | std::ofstream::badbit);
        configFile.write(buffer.data() + idx1 + marker.size(), idx2 - (idx1 + marker.size()));
        configFile.close();

        // 输出实际文件
        std::ofstream outputFile(std::filesystem::path(outputFileName), std::ios::binary);
        outputFile.exceptions(std::ofstream::failbit | std::ofstream::badbit);
        outputFile.write(buffer.data() + idx2 + marker.size(), buffer.size() - (idx2 + marker.size()));
        outputFile.close();
    }
    catch (const std::exception& e) {
		LOG(L"分离文件失败: " + gbkToWstring(e.what()) + L"\r\n");
        return false;
    }

	return true;
}


void SFX::readConfigAndHead(const wstring& configFileName, const wstring& mergedFileName)
{
    configParser.load(configFileName);

    std::ifstream in(std::filesystem::path(mergedFileName), std::ios::binary);

    string header, name;
    getline(in, header);
    in.close();
    {
        std::istringstream iss(header);
        string token;
        while (iss >> token) {
            if (token.starts_with("TYPE:"))
                typeStr = token.substr(5);
            else if (token.starts_with("NAME:"))
                name = token.substr(5);
            else if (token.starts_with("HASH:"))
                hashStr = token.substr(5);
            else if (token.starts_with("CHUNKS:"))
                chunkNum = stoi(token.substr(7));
            else if (token.starts_with("ENTRYT:"))
				encryptionType = stoi(token.substr(7));
			else if (token.starts_with("CMPALGO:"))
				cmpAlgo = stoi(token.substr(8));
        }
    }
	nameStr = name.substr(1, name.size() - 2);

    LOG(L"读取到文件类型: " + gbkToWstring(typeStr) + L", 名称: " + nameStr.wstring() +
         L", HASH: " + gbkToWstring(hashStr) + L"\r\n");
}

void SFX::separateFileToChunks(const wstring & mergedFileName, std::vector<wstring> & compressedChunkNames)
{
	ifstream in(std::filesystem::path(mergedFileName), std::ios::binary);

    // 先读取第一行（头信息）并丢弃
	if (encryptionType == 0) { std::string firstLine; std::getline(in, firstLine); }

    constexpr size_t chunkSize = 1024 * 1024; // 每次读取 1MB
    string mergedContent;
    std::vector<char> chunk(chunkSize);

    while (!in.eof()) {
        in.read(chunk.data(), chunkSize);
        mergedContent.insert(mergedContent.end(), chunk.begin(), chunk.begin() + in.gcount());
    }
    in.close();

    const string marker = MARKER_THUNK;
    LOG(L"分割压缩数据...\r\n");

    for (int i = 0; i < chunkNum; i++){
        wstring compressedChunkName = outputFolder + std::format(L"chunk_{}.bin.cmp", i);
		compressedChunkNames.push_back(compressedChunkName);

		size_t markerPos = mergedContent.find(marker);
		if (markerPos == string::npos) {
			markerPos = mergedContent.size();
		}

		// 提取压缩数据
		string chunkContent = mergedContent.substr(0, markerPos);
		mergedContent.erase(0, markerPos + marker.size());

		// 输出压缩数据到文件
		ofstream out(std::filesystem::path(compressedChunkName), std::ios::binary);
		out.write(chunkContent.data(), chunkContent.size());
		out.close();

        LOGDEBUG(L"分割到文件: " + compressedChunkName + L"\r\n");
    }
    LOG(L"分割完成\r\n");

    cleanupFile(mergedFileName);
}

void SFX::decompressChunks(std::vector<wstring>& compressedChunkNames, std::vector<wstring>& decompressedChunkNames)
{
    // 提前分配大小，避免线程间同时修改 vector 导致竞争
	decompressedChunkNames.resize(compressedChunkNames.size());

	ThreadPool pool(std::thread::hardware_concurrency());  // 使用硬件并发线程数

	std::vector<std::future<void>> futures;

	for (size_t i = 0; i < compressedChunkNames.size(); ++i) {
		const wstring& chunk = compressedChunkNames[i];

		futures.emplace_back(pool.submit([&, i, chunk]() {
			wstring decompressedFile = chunk.substr(0, chunk.size() - 4);
			decompressor(chunk, decompressedFile, cmpAlgo);
			decompressedChunkNames[i] = decompressedFile;
			}));
	}

	for (auto& fut : futures) {
		fut.get();  // 等待所有任务完成
	}

	for (const auto& chunk : compressedChunkNames) {
		cleanupFile(chunk);
	}
}

void SFX::spliceChunks(std::vector<wstring>& decompressedChunkNames, wstring& decompressedFileName)
{
    // 用固定大小的线程池并发读取, 避免每个 chunk 都起一个 std::async 线程
    ThreadPool pool;

    // 用于存储每个chunk的文件内容
    std::vector<std::future<std::vector<char>>> futures;
    futures.reserve(decompressedChunkNames.size());

    // 异步读取每个chunk文件内容
    for (auto& chunk : decompressedChunkNames) {
        futures.push_back(pool.submit([chunk]() -> std::vector<char> {
            ifstream in(std::filesystem::path(chunk), std::ios::binary | std::ios::ate);
            if (!in) {
                throw std::runtime_error("Failed to open chunk file");
            }
            auto size = in.tellg();
            in.seekg(0);

            std::vector<char> buffer(size);
            in.read(buffer.data(), size);
            in.close();
            return buffer;
            }));
    }

    // 打开输出文件
    ofstream out(std::filesystem::path(decompressedFileName), std::ios::binary);
    if (!out) {
        throw std::runtime_error("Failed to open output file");
    }

    // 依次等待每个异步任务完成，写入文件并删除源文件
    for (size_t i = 0; i < decompressedChunkNames.size(); ++i) {
        std::vector<char> buffer = futures[i].get(); // 等待并获取数据
        out.write(buffer.data(), buffer.size());

        // 删除临时chunk文件
        cleanupFile(decompressedChunkNames[i]);
    }

    out.close();
}