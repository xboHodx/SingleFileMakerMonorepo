#include "sfm_prelude.h"
#include "AES_128_ECB.h"
#include "LOG.h"

using namespace std;

inline constexpr int AES_BLOCK_SIZE = 16;
inline constexpr int BUFFER_BLOCKS = 1024;  // 每块读取1024个AES_BLOCK_SIZE大小，即16KB
inline constexpr int BUFFER_SIZE = BUFFER_BLOCKS * AES_BLOCK_SIZE;

// S盒
inline constexpr std::array<std::array<unsigned char, 16>, 16> S_BOX = {{
    {0x63,0x7C,0x77,0x7B,0xF2,0x6B,0x6F,0xC5,0x30,0x01,0x67,0x2B,0xFE,0xD7,0xAB,0x76},
    {0xCA,0x82,0xC9,0x7D,0xFA,0x59,0x47,0xF0,0xAD,0xD4,0xA2,0xAF,0x9C,0xA4,0x72,0xC0},
    {0xB7,0xFD,0x93,0x26,0x36,0x3F,0xF7,0xCC,0x34,0xA5,0xE5,0xF1,0x71,0xD8,0x31,0x15},
    {0x04,0xC7,0x23,0xC3,0x18,0x96,0x05,0x9A,0x07,0x12,0x80,0xE2,0xEB,0x27,0xB2,0x75},
    {0x09,0x83,0x2C,0x1A,0x1B,0x6E,0x5A,0xA0,0x52,0x3B,0xD6,0xB3,0x29,0xE3,0x2F,0x84},
    {0x53,0xD1,0x00,0xED,0x20,0xFC,0xB1,0x5B,0x6A,0xCB,0xBE,0x39,0x4A,0x4C,0x58,0xCF},
    {0xD0,0xEF,0xAA,0xFB,0x43,0x4D,0x33,0x85,0x45,0xF9,0x02,0x7F,0x50,0x3C,0x9F,0xA8},
    {0x51,0xA3,0x40,0x8F,0x92,0x9D,0x38,0xF5,0xBC,0xB6,0xDA,0x21,0x10,0xFF,0xF3,0xD2},
    {0xCD,0x0C,0x13,0xEC,0x5F,0x97,0x44,0x17,0xC4,0xA7,0x7E,0x3D,0x64,0x5D,0x19,0x73},
    {0x60,0x81,0x4F,0xDC,0x22,0x2A,0x90,0x88,0x46,0xEE,0xB8,0x14,0xDE,0x5E,0x0B,0xDB},
    {0xE0,0x32,0x3A,0x0A,0x49,0x06,0x24,0x5C,0xC2,0xD3,0xAC,0x62,0x91,0x95,0xE4,0x79},
    {0xE7,0xC8,0x37,0x6D,0x8D,0xD5,0x4E,0xA9,0x6C,0x56,0xF4,0xEA,0x65,0x7A,0xAE,0x08},
    {0xBA,0x78,0x25,0x2E,0x1C,0xA6,0xB4,0xC6,0xE8,0xDD,0x74,0x1F,0x4B,0xBD,0x8B,0x8A},
    {0x70,0x3E,0xB5,0x66,0x48,0x03,0xF6,0x0E,0x61,0x35,0x57,0xB9,0x86,0xC1,0x1D,0x9E},
    {0xE1,0xF8,0x98,0x11,0x69,0xD9,0x8E,0x94,0x9B,0x1E,0x87,0xE9,0xCE,0x55,0x28,0xDF},
    {0x8C,0xA1,0x89,0x0D,0xBF,0xE6,0x42,0x68,0x41,0x99,0x2D,0x0F,0xB0,0x54,0xBB,0x16}
}};

// 逆S盒
inline constexpr std::array<std::array<unsigned char, 16>, 16> N_S_BOX = {{
    {0x52,0x09,0x6A,0xD5,0x30,0x36,0xA5,0x38,0xBF,0x40,0xA3,0x9E,0x81,0xF3,0xD7,0xFB},
    {0x7C,0xE3,0x39,0x82,0x9B,0x2F,0xFF,0x87,0x34,0x8E,0x43,0x44,0xC4,0xDE,0xE9,0xCB},
    {0x54,0x7B,0x94,0x32,0xA6,0xC2,0x23,0x3D,0xEE,0x4C,0x95,0x0B,0x42,0xFA,0xC3,0x4E},
    {0x08,0x2E,0xA1,0x66,0x28,0xD9,0x24,0xB2,0x76,0x5B,0xA2,0x49,0x6D,0x8B,0xD1,0x25},
    {0x72,0xF8,0xF6,0x64,0x86,0x68,0x98,0x16,0xD4,0xA4,0x5C,0xCC,0x5D,0x65,0xB6,0x92},
    {0x6C,0x70,0x48,0x50,0xFD,0xED,0xB9,0xDA,0x5E,0x15,0x46,0x57,0xA7,0x8D,0x9D,0x84},
    {0x90,0xD8,0xAB,0x00,0x8C,0xBC,0xD3,0x0A,0xF7,0xE4,0x58,0x05,0xB8,0xB3,0x45,0x06},
    {0xD0,0x2C,0x1E,0x8F,0xCA,0x3F,0x0F,0x02,0xC1,0xAF,0xBD,0x03,0x01,0x13,0x8A,0x6B},
    {0x3A,0x91,0x11,0x41,0x4F,0x67,0xDC,0xEA,0x97,0xF2,0xCF,0xCE,0xF0,0xB4,0xE6,0x73},
    {0x96,0xAC,0x74,0x22,0xE7,0xAD,0x35,0x85,0xE2,0xF9,0x37,0xE8,0x1C,0x75,0xDF,0x6E},
    {0x47,0xF1,0x1A,0x71,0x1D,0x29,0xC5,0x89,0x6F,0xB7,0x62,0x0E,0xAA,0x18,0xBE,0x1B},
    {0xFC,0x56,0x3E,0x4B,0xC6,0xD2,0x79,0x20,0x9A,0xDB,0xC0,0xFE,0x78,0xCD,0x5A,0xF4},
    {0x1F,0xDD,0xA8,0x33,0x88,0x07,0xC7,0x31,0xB1,0x12,0x10,0x59,0x27,0x80,0xEC,0x5F},
    {0x60,0x51,0x7F,0xA9,0x19,0xB5,0x4A,0x0D,0x2D,0xE5,0x7A,0x9F,0x93,0xC9,0x9C,0xEF},
    {0xA0,0xE0,0x3B,0x4D,0xAE,0x2A,0xF5,0xB0,0xC8,0xEB,0xBB,0x3C,0x83,0x53,0x99,0x61},
    {0x17,0x2B,0x04,0x7E,0xBA,0x77,0xD6,0x26,0xE1,0x69,0x14,0x63,0x55,0x21,0x0C,0x7D}
}};

// GF(2^8) 乘法 (AES 的不可约多项式 0x11B)
constexpr unsigned char gmul(unsigned char a, unsigned char b) noexcept {
    unsigned char product = 0;
    for (int bit = 0; bit < 8; ++bit) {
        if (b & 1)
            product ^= a;
        const bool highBit = (a & 0x80) != 0;
        a = static_cast<unsigned char>(a << 1);
        if (highBit)
            a ^= 0x1B;
        b = static_cast<unsigned char>(b >> 1);
    }
    return product;
}

// 编译期生成"乘以常数"的查表, 取代 4 张手写的 256 字节表
consteval std::array<unsigned char, 256> makeMulTable(unsigned char factor) {
    std::array<unsigned char, 256> table{};
    for (std::size_t i = 0; i < table.size(); ++i)
        table[i] = gmul(static_cast<unsigned char>(i), factor);
    return table;
}

inline constexpr auto mul9  = makeMulTable(0x09);
inline constexpr auto mul11 = makeMulTable(0x0B);
inline constexpr auto mul13 = makeMulTable(0x0D);
inline constexpr auto mul14 = makeMulTable(0x0E);

inline constexpr std::array<unsigned char, 10> rcon = {
    0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1B,0x36
};

constexpr unsigned char xtime(unsigned char x) {
    return (x << 1) ^ ((x & 0x80) ? 0x1B : 0x00);
}

// Key expansion for AES-128
void KeyExpansion(const unsigned char* key, unsigned char* roundKeys) {
    memcpy(roundKeys, key, AES_BLOCK_SIZE);

    unsigned char temp[4];
    int i = AES_BLOCK_SIZE;
    int rconIndex = 0;

    while (i < 176) {
        for (int j = 0; j < 4; j++) {
            temp[j] = roundKeys[i - 4 + j];
        }

        if (i % 16 == 0) {
            unsigned char t = temp[0];
            temp[0] = temp[1];
            temp[1] = temp[2];
            temp[2] = temp[3];
            temp[3] = t;

            for (int j = 0; j < 4; j++) {
                temp[j] = S_BOX[temp[j] >> 4][temp[j] & 0x0F];
            }

            temp[0] ^= rcon[rconIndex++];
        }

        for (int j = 0; j < 4; j++) {
            roundKeys[i] = roundKeys[i - 16] ^ temp[j];
            i++;
        }
    }
}

void AddRoundKey(unsigned char state[4][4], const unsigned char* roundKey) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            state[j][i] ^= roundKey[i * 4 + j];
        }
    }
}

void SubBytes(unsigned char state[4][4]) {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            state[i][j] = S_BOX[state[i][j] >> 4][state[i][j] & 0x0F];
}

void InvSubBytes(unsigned char state[4][4]) {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            state[i][j] = N_S_BOX[state[i][j] >> 4][state[i][j] & 0x0F];
}

void ShiftRows(unsigned char state[4][4]) {
    unsigned char temp;

    temp = state[1][0];
    state[1][0] = state[1][1];
    state[1][1] = state[1][2];
    state[1][2] = state[1][3];
    state[1][3] = temp;

    temp = state[2][0];
    unsigned char temp2 = state[2][1];
    state[2][0] = state[2][2];
    state[2][1] = state[2][3];
    state[2][2] = temp;
    state[2][3] = temp2;

    temp = state[3][3];
    state[3][3] = state[3][2];
    state[3][2] = state[3][1];
    state[3][1] = state[3][0];
    state[3][0] = temp;
}

void InvShiftRows(unsigned char state[4][4]) {
    unsigned char temp;

    temp = state[1][3];
    state[1][3] = state[1][2];
    state[1][2] = state[1][1];
    state[1][1] = state[1][0];
    state[1][0] = temp;

    temp = state[2][0];
    unsigned char temp2 = state[2][1];
    state[2][0] = state[2][2];
    state[2][1] = state[2][3];
    state[2][2] = temp;
    state[2][3] = temp2;

    temp = state[3][0];
    state[3][0] = state[3][1];
    state[3][1] = state[3][2];
    state[3][2] = state[3][3];
    state[3][3] = temp;
}

void MixColumns(unsigned char state[4][4]) {
    unsigned char tmp[4];
    for (int i = 0; i < 4; i++) {
        tmp[0] = xtime(state[0][i]) ^ xtime(state[1][i]) ^ state[1][i] ^ state[2][i] ^ state[3][i];
        tmp[1] = state[0][i] ^ xtime(state[1][i]) ^ xtime(state[2][i]) ^ state[2][i] ^ state[3][i];
        tmp[2] = state[0][i] ^ state[1][i] ^ xtime(state[2][i]) ^ xtime(state[3][i]) ^ state[3][i];
        tmp[3] = xtime(state[0][i]) ^ state[0][i] ^ state[1][i] ^ state[2][i] ^ xtime(state[3][i]);
        for (int j = 0; j < 4; j++) {
            state[j][i] = tmp[j];
        }
    }
}

// 优化后的InvMixColumns函数
void InvMixColumns(unsigned char state[4][4]) {
    unsigned char temp[4];
    for (int c = 0; c < 4; c++) {
        temp[0] = mul14[state[0][c]] ^ mul11[state[1][c]] ^ mul13[state[2][c]] ^ mul9[state[3][c]];
        temp[1] = mul9[state[0][c]] ^ mul14[state[1][c]] ^ mul11[state[2][c]] ^ mul13[state[3][c]];
        temp[2] = mul13[state[0][c]] ^ mul9[state[1][c]] ^ mul14[state[2][c]] ^ mul11[state[3][c]];
        temp[3] = mul11[state[0][c]] ^ mul13[state[1][c]] ^ mul9[state[2][c]] ^ mul14[state[3][c]];
        for (int i = 0; i < 4; i++) {
            state[i][c] = temp[i];
        }
    }
}


void Cipher(const unsigned char* input, unsigned char* output, const unsigned char* roundKeys) {
    unsigned char state[4][4];
    for (int i = 0; i < AES_BLOCK_SIZE; i++) {
        state[i % 4][i / 4] = input[i];
    }

    AddRoundKey(state, roundKeys);

    for (int round = 1; round <= 9; round++) {
        SubBytes(state);
        ShiftRows(state);
        MixColumns(state);
        AddRoundKey(state, roundKeys + round * AES_BLOCK_SIZE);
    }

    SubBytes(state);
    ShiftRows(state);
    AddRoundKey(state, roundKeys + 10 * AES_BLOCK_SIZE);

    for (int i = 0; i < AES_BLOCK_SIZE; i++) {
        output[i] = state[i % 4][i / 4];
    }
}

void InvCipher(const unsigned char* input, unsigned char* output, const unsigned char* roundKeys) {
    unsigned char state[4][4];
    for (int i = 0; i < AES_BLOCK_SIZE; i++) {
        state[i % 4][i / 4] = input[i];
    }

    AddRoundKey(state, roundKeys + 10 * AES_BLOCK_SIZE);

    for (int round = 9; round >= 1; round--) {
        InvShiftRows(state);
        InvSubBytes(state);
        AddRoundKey(state, roundKeys + round * AES_BLOCK_SIZE);
        InvMixColumns(state);
    }

    InvShiftRows(state);
    InvSubBytes(state);
    AddRoundKey(state, roundKeys);

    for (int i = 0; i < AES_BLOCK_SIZE; i++) {
        output[i] = state[i % 4][i / 4];
    }
}

// ---------------------------------------------------------------------------
// AES-NI 硬件加速
// 运行时用 CPUID 判断: 有 AES-NI 就一次并行处理 8 个块, 没有就退回上面的标量实现。
// 用函数级 target("aes") 而不是全局 -maes: 未开启该指令集的构建也能编译通过,
// 只是在没有 AES-NI 的机器上永远不会执行到这些函数。
// ---------------------------------------------------------------------------
#if defined(__GNUC__) || defined(_MSC_VER)
#  if defined(_MSC_VER)
#    include <intrin.h>
#    define SFM_AESNI_TARGET
#  else
#    define SFM_AESNI_TARGET __attribute__((target("aes"))) // 只对被该属性修饰的函数启用 x86 的 AES-NI 指令集扩展（相当于只给单个函数加上 -maes 编译选项）
#  endif
#  include <wmmintrin.h>

namespace aesni {

// CPUID.1:ECX[25] = AES-NI
inline bool available() noexcept {
#  if defined(_MSC_VER)
    int regs[4] = {};
    __cpuid(regs, 1);
    return (regs[2] & (1 << 25)) != 0;
#  else
    return __builtin_cpu_supports("aes") != 0;
#  endif
}

struct RoundKeys {
    __m128i enc[11];
    __m128i dec[11];
};

SFM_AESNI_TARGET
inline __m128i expandStep(__m128i key, __m128i assist) noexcept {
    assist = _mm_shuffle_epi32(assist, _MM_SHUFFLE(3, 3, 3, 3));
    key = _mm_xor_si128(key, _mm_slli_si128(key, 4));
    key = _mm_xor_si128(key, _mm_slli_si128(key, 4));
    key = _mm_xor_si128(key, _mm_slli_si128(key, 4));
    return _mm_xor_si128(key, assist);
}

SFM_AESNI_TARGET
inline RoundKeys expandRoundKeys(const unsigned char* key) noexcept {
    RoundKeys rk{};
    rk.enc[0] = _mm_loadu_si128(reinterpret_cast<const __m128i*>(key));
    rk.enc[1] = expandStep(rk.enc[0], _mm_aeskeygenassist_si128(rk.enc[0], 0x01));
    rk.enc[2] = expandStep(rk.enc[1], _mm_aeskeygenassist_si128(rk.enc[1], 0x02));
    rk.enc[3] = expandStep(rk.enc[2], _mm_aeskeygenassist_si128(rk.enc[2], 0x04));
    rk.enc[4] = expandStep(rk.enc[3], _mm_aeskeygenassist_si128(rk.enc[3], 0x08));
    rk.enc[5] = expandStep(rk.enc[4], _mm_aeskeygenassist_si128(rk.enc[4], 0x10));
    rk.enc[6] = expandStep(rk.enc[5], _mm_aeskeygenassist_si128(rk.enc[5], 0x20));
    rk.enc[7] = expandStep(rk.enc[6], _mm_aeskeygenassist_si128(rk.enc[6], 0x40));
    rk.enc[8] = expandStep(rk.enc[7], _mm_aeskeygenassist_si128(rk.enc[7], 0x80));
    rk.enc[9] = expandStep(rk.enc[8], _mm_aeskeygenassist_si128(rk.enc[8], 0x1B));
    rk.enc[10] = expandStep(rk.enc[9], _mm_aeskeygenassist_si128(rk.enc[9], 0x36));

    // 等价逆密码: 轮密钥反序, 中间 9 轮先做 InvMixColumns (aesimc)
    rk.dec[0] = rk.enc[10];
    for (int i = 1; i <= 9; ++i)
        rk.dec[i] = _mm_aesimc_si128(rk.enc[10 - i]);
    rk.dec[10] = rk.enc[0];
    return rk;
}

// 一次并行 8 个块, 让 AESENC 的流水线吃满; 尾部不足 8 块用单块路径
SFM_AESNI_TARGET
inline void encryptBlocks(const RoundKeys& rk, const unsigned char* in,
                          unsigned char* out, std::size_t blocks) noexcept {
    const auto* src = reinterpret_cast<const __m128i*>(in);
    auto* dst = reinterpret_cast<__m128i*>(out);

    std::size_t i = 0;
    for (; i + 8 <= blocks; i += 8) {
        __m128i b0 = _mm_loadu_si128(src + i + 0);
        __m128i b1 = _mm_loadu_si128(src + i + 1);
        __m128i b2 = _mm_loadu_si128(src + i + 2);
        __m128i b3 = _mm_loadu_si128(src + i + 3);
        __m128i b4 = _mm_loadu_si128(src + i + 4);
        __m128i b5 = _mm_loadu_si128(src + i + 5);
        __m128i b6 = _mm_loadu_si128(src + i + 6);
        __m128i b7 = _mm_loadu_si128(src + i + 7);

        b0 = _mm_xor_si128(b0, rk.enc[0]);
        b1 = _mm_xor_si128(b1, rk.enc[0]);
        b2 = _mm_xor_si128(b2, rk.enc[0]);
        b3 = _mm_xor_si128(b3, rk.enc[0]);
        b4 = _mm_xor_si128(b4, rk.enc[0]);
        b5 = _mm_xor_si128(b5, rk.enc[0]);
        b6 = _mm_xor_si128(b6, rk.enc[0]);
        b7 = _mm_xor_si128(b7, rk.enc[0]);

        for (int r = 1; r <= 9; ++r) {
            b0 = _mm_aesenc_si128(b0, rk.enc[r]);
            b1 = _mm_aesenc_si128(b1, rk.enc[r]);
            b2 = _mm_aesenc_si128(b2, rk.enc[r]);
            b3 = _mm_aesenc_si128(b3, rk.enc[r]);
            b4 = _mm_aesenc_si128(b4, rk.enc[r]);
            b5 = _mm_aesenc_si128(b5, rk.enc[r]);
            b6 = _mm_aesenc_si128(b6, rk.enc[r]);
            b7 = _mm_aesenc_si128(b7, rk.enc[r]);
        }

        b0 = _mm_aesenclast_si128(b0, rk.enc[10]);
        b1 = _mm_aesenclast_si128(b1, rk.enc[10]);
        b2 = _mm_aesenclast_si128(b2, rk.enc[10]);
        b3 = _mm_aesenclast_si128(b3, rk.enc[10]);
        b4 = _mm_aesenclast_si128(b4, rk.enc[10]);
        b5 = _mm_aesenclast_si128(b5, rk.enc[10]);
        b6 = _mm_aesenclast_si128(b6, rk.enc[10]);
        b7 = _mm_aesenclast_si128(b7, rk.enc[10]);

        _mm_storeu_si128(dst + i + 0, b0);
        _mm_storeu_si128(dst + i + 1, b1);
        _mm_storeu_si128(dst + i + 2, b2);
        _mm_storeu_si128(dst + i + 3, b3);
        _mm_storeu_si128(dst + i + 4, b4);
        _mm_storeu_si128(dst + i + 5, b5);
        _mm_storeu_si128(dst + i + 6, b6);
        _mm_storeu_si128(dst + i + 7, b7);
    }

    for (; i < blocks; ++i) {
        __m128i b = _mm_loadu_si128(src + i);
        b = _mm_xor_si128(b, rk.enc[0]);
        for (int r = 1; r <= 9; ++r)
            b = _mm_aesenc_si128(b, rk.enc[r]);
        b = _mm_aesenclast_si128(b, rk.enc[10]);
        _mm_storeu_si128(dst + i, b);
    }
}

SFM_AESNI_TARGET
inline void decryptBlocks(const RoundKeys& rk, const unsigned char* in,
                          unsigned char* out, std::size_t blocks) noexcept {
    const auto* src = reinterpret_cast<const __m128i*>(in);
    auto* dst = reinterpret_cast<__m128i*>(out);

    std::size_t i = 0;
    for (; i + 8 <= blocks; i += 8) {
        __m128i b0 = _mm_loadu_si128(src + i + 0);
        __m128i b1 = _mm_loadu_si128(src + i + 1);
        __m128i b2 = _mm_loadu_si128(src + i + 2);
        __m128i b3 = _mm_loadu_si128(src + i + 3);
        __m128i b4 = _mm_loadu_si128(src + i + 4);
        __m128i b5 = _mm_loadu_si128(src + i + 5);
        __m128i b6 = _mm_loadu_si128(src + i + 6);
        __m128i b7 = _mm_loadu_si128(src + i + 7);

        b0 = _mm_xor_si128(b0, rk.dec[0]);
        b1 = _mm_xor_si128(b1, rk.dec[0]);
        b2 = _mm_xor_si128(b2, rk.dec[0]);
        b3 = _mm_xor_si128(b3, rk.dec[0]);
        b4 = _mm_xor_si128(b4, rk.dec[0]);
        b5 = _mm_xor_si128(b5, rk.dec[0]);
        b6 = _mm_xor_si128(b6, rk.dec[0]);
        b7 = _mm_xor_si128(b7, rk.dec[0]);

        for (int r = 1; r <= 9; ++r) {
            b0 = _mm_aesdec_si128(b0, rk.dec[r]);
            b1 = _mm_aesdec_si128(b1, rk.dec[r]);
            b2 = _mm_aesdec_si128(b2, rk.dec[r]);
            b3 = _mm_aesdec_si128(b3, rk.dec[r]);
            b4 = _mm_aesdec_si128(b4, rk.dec[r]);
            b5 = _mm_aesdec_si128(b5, rk.dec[r]);
            b6 = _mm_aesdec_si128(b6, rk.dec[r]);
            b7 = _mm_aesdec_si128(b7, rk.dec[r]);
        }

        b0 = _mm_aesdeclast_si128(b0, rk.dec[10]);
        b1 = _mm_aesdeclast_si128(b1, rk.dec[10]);
        b2 = _mm_aesdeclast_si128(b2, rk.dec[10]);
        b3 = _mm_aesdeclast_si128(b3, rk.dec[10]);
        b4 = _mm_aesdeclast_si128(b4, rk.dec[10]);
        b5 = _mm_aesdeclast_si128(b5, rk.dec[10]);
        b6 = _mm_aesdeclast_si128(b6, rk.dec[10]);
        b7 = _mm_aesdeclast_si128(b7, rk.dec[10]);

        _mm_storeu_si128(dst + i + 0, b0);
        _mm_storeu_si128(dst + i + 1, b1);
        _mm_storeu_si128(dst + i + 2, b2);
        _mm_storeu_si128(dst + i + 3, b3);
        _mm_storeu_si128(dst + i + 4, b4);
        _mm_storeu_si128(dst + i + 5, b5);
        _mm_storeu_si128(dst + i + 6, b6);
        _mm_storeu_si128(dst + i + 7, b7);
    }

    for (; i < blocks; ++i) {
        __m128i b = _mm_loadu_si128(src + i);
        b = _mm_xor_si128(b, rk.dec[0]);
        for (int r = 1; r <= 9; ++r)
            b = _mm_aesdec_si128(b, rk.dec[r]);
        b = _mm_aesdeclast_si128(b, rk.dec[10]);
        _mm_storeu_si128(dst + i, b);
    }
}

} // namespace aesni

#else

// 既不是 GCC 也不是 MSVC: 只保留标量实现
namespace aesni {
struct RoundKeys {};
inline bool available() noexcept { return false; }
inline RoundKeys expandRoundKeys(const unsigned char*) noexcept { return {}; }
inline void encryptBlocks(const RoundKeys&, const unsigned char*, unsigned char*, std::size_t) noexcept {}
inline void decryptBlocks(const RoundKeys&, const unsigned char*, unsigned char*, std::size_t) noexcept {}
} // namespace aesni

#endif

// PKCS7填充
void PKCS7Pad(vector<unsigned char>& data) {
    size_t pad_len = AES_BLOCK_SIZE - (data.size() % AES_BLOCK_SIZE);
    data.insert(data.end(), pad_len, (unsigned char)pad_len);
}

// 移除PKCS7填充，返回是否成功
bool PKCS7Unpad(vector<unsigned char>& data) {
    if (data.empty()) return false;
    unsigned char pad_len = data.back();
    if (pad_len == 0 || pad_len > AES_BLOCK_SIZE) return false;
    if (data.size() < pad_len) return false;
    for (size_t i = data.size() - pad_len; i < data.size(); i++) {
        if (data[i] != pad_len) return false;
    }
    data.resize(data.size() - pad_len);
    return true;
}

// 把UTF-8密钥转成16字节密钥（截断或补0）
void ProcessKey(const string& keyStr, unsigned char* key16) {
    const unsigned char* raw = (const unsigned char*)keyStr.c_str();
    size_t len = keyStr.size();
    if (len > 128) len = 128;

    memset(key16, 0, 16);
    for (size_t i = 0; i < len && i < 16; i++) {
        key16[i] = raw[i];
    }
}

// 线程安全队列
template<typename T>
class ThreadSafeQueue {
    queue<T> q;
    mutex mtx;
    condition_variable cv;
    bool finished = false;
public:
    void push(T val) {
        {
            unique_lock<mutex> lk(mtx);
            q.push(move(val));
        }
        cv.notify_one();
    }
    bool pop(T& val) {
        unique_lock<mutex> lk(mtx);
        cv.wait(lk, [this] { return !q.empty() || finished; });
        if (q.empty() && finished) return false;
        val = move(q.front());
        q.pop();
        return true;
    }
    void setFinished() {
        {
            unique_lock<mutex> lk(mtx);
            finished = true;
        }
        cv.notify_all();
    }
};

// 加密任务结构
struct EncryptJob {
    size_t index;
    vector<unsigned char> data;
};

// 加密结果结构
struct EncryptResult {
    size_t index;
    vector<unsigned char> cipher;
};

// 多线程加密函数
void EncryptWorker(ThreadSafeQueue<EncryptJob>& inputQueue, ThreadSafeQueue<EncryptResult>& outputQueue,
    const unsigned char* key) {
    const bool useNi = aesni::available();
    aesni::RoundKeys niKeys{};
    unsigned char roundKeys[176] = {};
    if (useNi)
        niKeys = aesni::expandRoundKeys(key);
    else
        KeyExpansion(key, roundKeys);

    EncryptJob job;
    while (inputQueue.pop(job)) {
        vector<unsigned char>& data = job.data;
        size_t blocks = data.size() / AES_BLOCK_SIZE;

        vector<unsigned char> cipher(data.size());

        if (useNi) {
            aesni::encryptBlocks(niKeys, data.data(), cipher.data(), blocks);
        }
        else {
            for (size_t i = 0; i < blocks; ++i) {
                Cipher(&data[i * AES_BLOCK_SIZE], &cipher[i * AES_BLOCK_SIZE], roundKeys);
            }
        }
        outputQueue.push(EncryptResult{ job.index, move(cipher) });
    }
}

// 写线程，按顺序写入文件（加密版）
void WriteWorker(ThreadSafeQueue<EncryptResult>& outputQueue, ofstream& fout, size_t totalBlocks) {
    size_t nextIndex = 0;
    map<size_t, vector<unsigned char>> cache;

    EncryptResult res;
    while (nextIndex < totalBlocks) {
        if (outputQueue.pop(res)) {
            if (res.index == nextIndex) {
                fout.write((char*)res.cipher.data(), res.cipher.size());
                ++nextIndex;
                while (cache.contains(nextIndex)) {
                    fout.write((char*)cache[nextIndex].data(), cache[nextIndex].size());
                    cache.erase(nextIndex);
                    ++nextIndex;
                }
            }
            else {
                cache[res.index] = move(res.cipher);
            }
        }
    }
}

// 解密任务结构
struct DecryptJob {
    size_t index;
    vector<unsigned char> cipher;
};

// 解密结果结构
struct DecryptResult {
    size_t index;
    vector<unsigned char> plain;
};

// 多线程解密函数
void DecryptWorker(ThreadSafeQueue<DecryptJob>& inputQueue, ThreadSafeQueue<DecryptResult>& outputQueue,
    const unsigned char* key) {
    const bool useNi = aesni::available();
    aesni::RoundKeys niKeys{};
    unsigned char roundKeys[176] = {};
    if (useNi)
        niKeys = aesni::expandRoundKeys(key);
    else
        KeyExpansion(key, roundKeys);

    DecryptJob job;
    while (inputQueue.pop(job)) {
        vector<unsigned char>& cipherData = job.cipher;
        size_t blocks = cipherData.size() / AES_BLOCK_SIZE;

        vector<unsigned char> plain(cipherData.size());

        if (useNi) {
            aesni::decryptBlocks(niKeys, cipherData.data(), plain.data(), blocks);
        }
        else {
            for (size_t i = 0; i < blocks; ++i) {
                InvCipher(&cipherData[i * AES_BLOCK_SIZE], &plain[i * AES_BLOCK_SIZE], roundKeys);
            }
        }
        outputQueue.push(DecryptResult{ job.index, move(plain) });
    }
}

// 写线程，流式写入，最后一个块去除PKCS7填充
void WriteDecryptWorker_Stream(ThreadSafeQueue<DecryptResult>& outputQueue, ofstream& fout, size_t totalBlocks) {
    size_t nextIndex = 0;
    map<size_t, vector<unsigned char>> cache;
    bool lastBlockWritten = false;

    while (!lastBlockWritten) {
        DecryptResult res;
        if (outputQueue.pop(res)) {
            if (res.index == nextIndex) {
                if (nextIndex < totalBlocks - 1) {
                    fout.write((char*)res.plain.data(), res.plain.size());
                    ++nextIndex;

                    while (cache.contains(nextIndex)) {
                        if (nextIndex < totalBlocks - 1) {
                            fout.write((char*)cache[nextIndex].data(), cache[nextIndex].size());
                            cache.erase(nextIndex);
                            ++nextIndex;
                        }
                        else {
                            vector<unsigned char>& lastBlock = cache[nextIndex];
                            if (!PKCS7Unpad(lastBlock)) {
                                LOG(L"Error: Invalid PKCS7 padding on last block.\r\n");
                                throw("Error: Invalid PKCS7 padding on last block.");
                            }
                            fout.write((char*)lastBlock.data(), lastBlock.size());
                            cache.erase(nextIndex);
                            ++nextIndex;
                            lastBlockWritten = true;
                            break;
                        }
                    }
                }
                else {
                    vector<unsigned char>& lastBlock = res.plain;
                    if (!PKCS7Unpad(lastBlock)) {
						LOG(L"Error: Invalid PKCS7 padding on last block.\r\n");
						throw("Error: Invalid PKCS7 padding on last block.");
                    }
                    fout.write((char*)lastBlock.data(), lastBlock.size());
                    ++nextIndex;
                    lastBlockWritten = true;
                }
            }
            else {
                cache[res.index] = move(res.plain);
            }
        }
    }
}

bool encryptor(const std::wstring& inputFile, const std::wstring& outputFile, const std::string& secretKey)
{
    unsigned char key[16];
    ProcessKey(secretKey, key);

    {
        ifstream fin(std::filesystem::path(inputFile), ios::binary);
        if (!fin) {
			LOG(L"Error: Cannot open input file: " + inputFile + L"\r\n");
            return false;
        }

        ofstream fout(std::filesystem::path(outputFile), ios::binary);
        if (!fout) {
            LOG(L"Error: Cannot open output file: " + outputFile + L"\r\n");
            return false;
        }

        ThreadSafeQueue<EncryptJob> jobQueue;
        ThreadSafeQueue<EncryptResult> resultQueue;

        unsigned int threadCount = thread::hardware_concurrency();
        if (threadCount == 0) threadCount = 4;

        vector<jthread> workers;
        for (unsigned int i = 0; i < threadCount; ++i) {
            workers.emplace_back(EncryptWorker, ref(jobQueue), ref(resultQueue), key);
        }

        size_t chunkIndex = 0;
        vector<unsigned char> buffer(BUFFER_SIZE);

        bool eofReached = false;

        while (!eofReached) {
            fin.read((char*)buffer.data(), BUFFER_SIZE);
            size_t bytesRead = fin.gcount();
            if (bytesRead == 0) break;

            vector<unsigned char> dataChunk(buffer.begin(), buffer.begin() + bytesRead);

            if (bytesRead < BUFFER_SIZE) {
                PKCS7Pad(dataChunk);
                eofReached = true;
            }
            else {
                size_t remainder = bytesRead % AES_BLOCK_SIZE;
                if (remainder != 0) {
                    size_t pad = AES_BLOCK_SIZE - remainder;
                    dataChunk.insert(dataChunk.end(), pad, 0);
                }
            }

            jobQueue.push(EncryptJob{ chunkIndex++, move(dataChunk) });
        }

        size_t totalBlocks = chunkIndex;
        jobQueue.setFinished();

        jthread writer(WriteWorker, ref(resultQueue), ref(fout), totalBlocks);

        for (auto& t : workers) t.join();
        resultQueue.setFinished();
        writer.join();

        fin.close();
        fout.close();

		LOG(L"Encryption completed successfully.\r\n");
    }

    return true;
}

// ---- decrypt side (shared with the SFX stub) ----
bool decryptor(const std::wstring& inputFile, const std::wstring& outputFile, const std::string& secretKey)
{
    unsigned char key[16];
    ProcessKey(secretKey, key);

    {
        ifstream fin(std::filesystem::path(inputFile), ios::binary);
        if (!fin) {
			LOG(L"错误: 不能打开文件: " + inputFile + L"\r\n");
            return false;
        }
        { string head; getline(fin, head); }

        ofstream fout(std::filesystem::path(outputFile), ios::binary);
        if (!fout) {
			LOG(L"错误: 不能打开文件: " + outputFile + L"\r\n");
            return false;
        }

        ThreadSafeQueue<DecryptJob> jobQueue;
        ThreadSafeQueue<DecryptResult> resultQueue;

        unsigned int threadCount = thread::hardware_concurrency();
        if (threadCount == 0) threadCount = 4;

        vector<jthread> workers;
        for (unsigned int i = 0; i < threadCount; ++i) {
            workers.emplace_back(DecryptWorker, ref(jobQueue), ref(resultQueue), key);
        }

        size_t chunkIndex = 0;
        vector<unsigned char> buffer(BUFFER_SIZE);

        bool eofReached = false;

        while (!eofReached) {
            fin.read((char*)buffer.data(), BUFFER_SIZE);
            size_t bytesRead = fin.gcount();
            if (bytesRead == 0) break;

            if (bytesRead % AES_BLOCK_SIZE != 0) {
				LOG(L"Error: Ciphertext length is not multiple of block size.\r\n");
                // worker 线程已在跑, 先关闭队列让它们退出; 否则析构时 join 会永久阻塞
                jobQueue.setFinished();
                return false;
            }

            vector<unsigned char> cipherChunk(buffer.begin(), buffer.begin() + bytesRead);

            jobQueue.push(DecryptJob{ chunkIndex++, move(cipherChunk) });

            if (bytesRead < BUFFER_SIZE) {
                eofReached = true;
            }
        }

        size_t totalBlocks = chunkIndex;
        jobQueue.setFinished();

        jthread writer(WriteDecryptWorker_Stream, ref(resultQueue), ref(fout), totalBlocks);

        for (auto& t : workers) t.join();
        resultQueue.setFinished();
        writer.join();

        fin.close();
        fout.close();

		LOG(L"解密完成.\r\n");
    }

    return true;
}