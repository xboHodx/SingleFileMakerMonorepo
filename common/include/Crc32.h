#pragma once
#include <cstdint>
#include <filesystem>
#include <span>

// CRC32 (IEEE 802.3, 反射多项式 0xEDB88320)
// 查表在编译期生成, 两个 exe 共用同一份实现, 不再各抄一遍建表循环。

namespace sfm {

// 流式计算: state 传上一轮返回值; 首次传 0xFFFFFFFF, 最后一次取反。
std::uint32_t crc32Update(std::uint32_t state, std::span<const std::uint8_t> data) noexcept;

// 一次算完
std::uint32_t crc32(std::span<const std::uint8_t> data) noexcept;

// 对整个文件算 CRC32; 打不开返回 0 (与旧实现一致)
std::uint32_t crc32File(const std::filesystem::path& file);

} // namespace sfm
