#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <ostream>
#include <type_traits>

// 归档格式里的整数统一按小端读写。
// 旧实现用 reinterpret_cast<char*>(&value) 直接读写对象字节, 这里改用
// std::bit_cast + std::endian, 把字节序和类型双关都写成显式的。
namespace sfm {

template <std::integral T>
std::array<std::byte, sizeof(T)> toLittleEndianBytes(T value) noexcept {
    auto bytes = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
    if constexpr (std::endian::native == std::endian::big)
        std::ranges::reverse(bytes);
    return bytes;
}

template <std::integral T>
T fromLittleEndianBytes(std::array<std::byte, sizeof(T)> bytes) noexcept {
    if constexpr (std::endian::native == std::endian::big)
        std::ranges::reverse(bytes);
    return std::bit_cast<T>(bytes);
}

template <std::integral T>
void writeLittle(std::ostream& out, T value) {
    const auto bytes = toLittleEndianBytes(value);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

template <std::integral T>
T readLittle(std::istream& in) {
    std::array<std::byte, sizeof(T)> bytes{};
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return fromLittleEndianBytes<T>(bytes);
}

// 从一段内存读出一个无填充的 POD 结构 (ICO/版本资源都是小端格式)。
// 只在本机就是小端时成立, 由调用方 static_assert 保证。
template <class T>
T loadLittleEndianObject(const void* src) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    std::array<std::byte, sizeof(T)> bytes{};
    std::memcpy(bytes.data(), src, sizeof(T));
    return std::bit_cast<T>(bytes);
}

} // namespace sfm
