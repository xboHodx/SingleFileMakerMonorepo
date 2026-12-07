#include "sfm_prelude.h"
#include "Crc32.h"

namespace {

// 8 张 256 项的表: tables[0] 是基础表, tables[k] 是基础表再右移 k 字节的贡献。
// slice-by-8: 一次吃 8 字节, 用 8 次查表代替 8 轮逐字节迭代。
consteval std::array<std::array<std::uint32_t, 256>, 8> makeCrc32Tables() {
    std::array<std::array<std::uint32_t, 256>, 8> tables{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit)
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        tables[0][i] = c;
    }
    for (std::size_t k = 1; k < tables.size(); ++k)
        for (std::uint32_t i = 0; i < 256; ++i)
            tables[k][i] = (tables[k - 1][i] >> 8) ^ tables[0][tables[k - 1][i] & 0xFFu];
    return tables;
}

inline constexpr auto kCrc32Tables = makeCrc32Tables();

// 按小端读出 4 字节; 编译器会把这一串移位/或识别成单条 32 位 load
constexpr std::uint32_t load32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0])
         | (static_cast<std::uint32_t>(p[1]) << 8)
         | (static_cast<std::uint32_t>(p[2]) << 16)
         | (static_cast<std::uint32_t>(p[3]) << 24);
}

} // namespace

namespace sfm {

std::uint32_t crc32Update(std::uint32_t state, std::span<const std::uint8_t> data) noexcept
{
    const std::uint8_t* p = data.data();
    std::size_t len = data.size();

    // 主体: 每次 8 字节
    while (len >= 8) {
        const std::uint32_t lo = state ^ load32(p);
        const std::uint32_t hi = load32(p + 4);
        state = kCrc32Tables[7][lo & 0xFFu]
              ^ kCrc32Tables[6][(lo >> 8) & 0xFFu]
              ^ kCrc32Tables[5][(lo >> 16) & 0xFFu]
              ^ kCrc32Tables[4][(lo >> 24) & 0xFFu]
              ^ kCrc32Tables[3][hi & 0xFFu]
              ^ kCrc32Tables[2][(hi >> 8) & 0xFFu]
              ^ kCrc32Tables[1][(hi >> 16) & 0xFFu]
              ^ kCrc32Tables[0][(hi >> 24) & 0xFFu];
        p += 8;
        len -= 8;
    }

    // 尾部: 不足 8 字节, 退回逐字节
    while (len-- != 0)
        state = kCrc32Tables[0][(state ^ *p++) & 0xFFu] ^ (state >> 8);

    return state;
}

std::uint32_t crc32(std::span<const std::uint8_t> data) noexcept
{
    return ~crc32Update(0xFFFFFFFFu, data);
}

std::uint32_t crc32File(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return 0;

    std::uint32_t state = 0xFFFFFFFFu;
    std::array<std::uint8_t, 64 * 1024> buffer{};
    while (in) {
        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        const auto count = static_cast<std::size_t>(in.gcount());
        if (count == 0)
            break;
        state = crc32Update(state, std::span<const std::uint8_t>(buffer.data(), count));
    }
    return ~state;
}

} // namespace sfm
