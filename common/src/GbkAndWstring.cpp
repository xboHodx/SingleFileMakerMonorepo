#include "sfm_prelude.h"
#include "GbkAndWstring.h"

//std::string wstringToUtf8(const std::wstring& wstr) { 
//	int size = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
//	if (size <= 1) return "";
//	std::string result(size - 1, '\0');
//	WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, result.data(), size - 1, nullptr, nullptr);
//	return result;
//}

std::string wstringToGbk(const std::wstring& wstr) {
	int size = WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, NULL, 0, NULL, NULL);
	if (size == 0) {
		throw std::runtime_error("WideCharToMultiByte failed.");
	}
	std::string str(size, 0);
	WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, &str[0], size, NULL, NULL);

	return str;
}

std::wstring gbkToWstring(const std::string& str) {
	int size = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, nullptr, 0);
	std::wstring result(size, 0);
	MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, &result[0], size);
	result.pop_back(); // 去除末尾 null 字符
	return result;
}