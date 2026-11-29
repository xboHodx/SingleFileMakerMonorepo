#include "sfm_prelude.h"
#include "Crc32.h"

namespace {

consteval std::array<std::uint32_t, 256> makeCrc32Table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit)
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        table[i] = c;
    }
    return table;
}

inline constexpr auto kCrc32Table = makeCrc32Table();

} // namespace

namespace sfm {

std::uint32_t crc32Update(std::uint32_t state, std::span<const std::uint8_t> data) noexcept
{
    for (const std::uint8_t byte : data)
        state = kCrc32Table[(state ^ byte) & 0xFFu] ^ (state >> 8);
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
