#include "sfm_prelude.h"
#include "AES_128_ECB.h"
#include "LOG.h"

using namespace std;

#define AES_BLOCK_SIZE 16
#define BUFFER_BLOCKS 1024  // 每块读取1024个AES_BLOCK_SIZE大小，即16KB
#define BUFFER_SIZE (BUFFER_BLOCKS * AES_BLOCK_SIZE)

// S盒
static const unsigned char S_BOX[16][16] = {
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
};

// 逆S盒
static const unsigned char N_S_BOX[16][16] = {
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
};

// 预先计算的乘法查表
// 256字节数组，乘以0x09的结果
static const unsigned char mul9[256] = {

    0, 9, 18, 27, 36, 45, 54, 63, 72, 65, 90, 83, 108, 101, 126, 119, 144, 153, 130, 139, 180, 189, 166, 175, 216, 209, 202, 195, 252, 245, 238, 231, 59, 50, 41, 32, 31, 22, 13, 4, 115, 122, 97, 104, 87, 94, 69, 76, 171, 162, 185, 176, 143, 134, 157, 148, 227, 234, 241, 248, 199, 206, 213, 220, 118, 127, 100, 109, 82, 91, 64, 73, 62, 55, 44, 37, 26, 19, 8, 1, 230, 239, 244, 253, 194, 203, 208, 217, 174, 167, 188, 181, 138, 131, 152, 145, 77, 68, 95, 86, 105, 96, 123, 114, 5, 12, 23, 30, 33, 40, 51, 58, 221, 212, 207, 198, 249, 240, 235, 226, 149, 156, 135, 142, 177, 184, 163, 170, 236, 229, 254, 247, 200, 193, 218, 211, 164, 173, 182, 191, 128, 137, 146, 155, 124, 117, 110, 103, 88, 81, 74, 67, 52, 61, 38, 47, 16, 25, 2, 11, 215, 222, 197, 204, 243, 250, 225, 232, 159, 150, 141, 132, 187, 178, 169, 160, 71, 78, 85, 92, 99, 106, 113, 120, 15, 6, 29, 20, 43, 34, 57, 48, 154, 147, 136, 129, 190, 183, 172, 165, 210, 219, 192, 201, 246, 255, 228, 237, 10, 3, 24, 17, 46, 39, 60, 53, 66, 75, 80, 89, 102, 111, 116, 125, 161, 168, 179, 186, 133, 140, 151, 158, 233, 224, 251, 242, 205, 196, 223, 214, 49, 56, 35, 42, 21, 28, 7, 14, 121, 112, 107, 98, 93, 84, 79, 70
};
// 256字节数组，乘以0x0b的结果
static const unsigned char mul11[256] = {
    0, 11, 22, 29, 44, 39, 58, 49, 88, 83, 78, 69, 116, 127, 98, 105, 176, 187, 166, 173, 156, 151, 138, 129, 232, 227, 254, 245, 196, 207, 210, 217, 123, 112, 109, 102, 87, 92, 65, 74, 35, 40, 53, 62, 15, 4, 25, 18, 203, 192, 221, 214, 231, 236, 241, 250, 147, 152, 133, 142, 191, 180, 169, 162, 246, 253, 224, 235, 218, 209, 204, 199, 174, 165, 184, 179, 130, 137, 148, 159, 70, 77, 80, 91, 106, 97, 124, 119, 30, 21, 8, 3, 50, 57, 36, 47, 141, 134, 155, 144, 161, 170, 183, 188, 213, 222, 195, 200, 249, 242, 239, 228, 61, 54, 43, 32, 17, 26, 7, 12, 101, 110, 115, 120, 73, 66, 95, 84, 247, 252, 225, 234, 219, 208, 205, 198, 175, 164, 185, 178, 131, 136, 149, 158, 71, 76, 81, 90, 107, 96, 125, 118, 31, 20, 9, 2, 51, 56, 37, 46, 140, 135, 154, 145, 160, 171, 182, 189, 212, 223, 194, 201, 248, 243, 238, 229, 60, 55, 42, 33, 16, 27, 6, 13, 100, 111, 114, 121, 72, 67, 94, 85, 1, 10, 23, 28, 45, 38, 59, 48, 89, 82, 79, 68, 117, 126, 99, 104, 177, 186, 167, 172, 157, 150, 139, 128, 233, 226, 255, 244, 197, 206, 211, 216, 122, 113, 108, 103, 86, 93, 64, 75, 34, 41, 52, 63, 14, 5, 24, 19, 202, 193, 220, 215, 230, 237, 240, 251, 146, 153, 132, 143, 190, 181, 168, 163
};
// 256字节数组，乘以0x0d的结果
static const unsigned char mul13[256] = {
    0, 13, 26, 23, 52, 57, 46, 35, 104, 101, 114, 127, 92, 81, 70, 75, 208, 221, 202, 199, 228, 233, 254, 243, 184, 181, 162, 175, 140, 129, 150, 155, 187, 182, 161, 172, 143, 130, 149, 152, 211, 222, 201, 196, 231, 234, 253, 240, 107, 102, 113, 124, 95, 82, 69, 72, 3, 14, 25, 20, 55, 58, 45, 32, 109, 96, 119, 122, 89, 84, 67, 78, 5, 8, 31, 18, 49, 60, 43, 38, 189, 176, 167, 170, 137, 132, 147, 158, 213, 216, 207, 194, 225, 236, 251, 246, 214, 219, 204, 193, 226, 239, 248, 245, 190, 179, 164, 169, 138, 135, 144, 157, 6, 11, 28, 17, 50, 63, 40, 37, 110, 99, 116, 121, 90, 87, 64, 77, 218, 215, 192, 205, 238, 227, 244, 249, 178, 191, 168, 165, 134, 139, 156, 145, 10, 7, 16, 29, 62, 51, 36, 41, 98, 111, 120, 117, 86, 91, 76, 65, 97, 108, 123, 118, 85, 88, 79, 66, 9, 4, 19, 30, 61, 48, 39, 42, 177, 188, 171, 166, 133, 136, 159, 146, 217, 212, 195, 206, 237, 224, 247, 250, 183, 186, 173, 160, 131, 142, 153, 148, 223, 210, 197, 200, 235, 230, 241, 252, 103, 106, 125, 112, 83, 94, 73, 68, 15, 2, 21, 24, 59, 54, 33, 44, 12, 1, 22, 27, 56, 53, 34, 47, 100, 105, 126, 115, 80, 93, 74, 71, 220, 209, 198, 203, 232, 229, 242, 255, 180, 185, 174, 163, 128, 141, 154, 151
};
// 256字节数组，乘以0x0e的结果
static const unsigned char mul14[256] = {
    0, 14, 28, 18, 56, 54, 36, 42, 112, 126, 108, 98, 72, 70, 84, 90, 224, 238, 252, 242, 216, 214, 196, 202, 144, 158, 140, 130, 168, 166, 180, 186, 219, 213, 199, 201, 227, 237, 255, 241, 171, 165, 183, 185, 147, 157, 143, 129, 59, 53, 39, 41, 3, 13, 31, 17, 75, 69, 87, 89, 115, 125, 111, 97, 173, 163, 177, 191, 149, 155, 137, 135, 221, 211, 193, 207, 229, 235, 249, 247, 77, 67, 81, 95, 117, 123, 105, 103, 61, 51, 33, 47, 5, 11, 25, 23, 118, 120, 106, 100, 78, 64, 82, 92, 6, 8, 26, 20, 62, 48, 34, 44, 150, 152, 138, 132, 174, 160, 178, 188, 230, 232, 250, 244, 222, 208, 194, 204, 65, 79, 93, 83, 121, 119, 101, 107, 49, 63, 45, 35, 9, 7, 21, 27, 161, 175, 189, 179, 153, 151, 133, 139, 209, 223, 205, 195, 233, 231, 245, 251, 154, 148, 134, 136, 162, 172, 190, 176, 234, 228, 246, 248, 210, 220, 206, 192, 122, 116, 102, 104, 66, 76, 94, 80, 10, 4, 22, 24, 50, 60, 46, 32, 236, 226, 240, 254, 212, 218, 200, 198, 156, 146, 128, 142, 164, 170, 184, 182, 12, 2, 16, 30, 52, 58, 40, 38, 124, 114, 96, 110, 68, 74, 88, 86, 55, 57, 43, 37, 15, 1, 19, 29, 71, 73, 91, 85, 127, 113, 99, 109, 215, 217, 203, 197, 239, 225, 243, 253, 167, 169, 187, 181, 159, 145, 131, 141
};


unsigned char mul(unsigned char a, unsigned char b);

static const unsigned char rcon[10] = {
    0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1B,0x36
};

static unsigned char xtime(unsigned char x) {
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


// Galois multiplication
unsigned char mul(unsigned char a, unsigned char b) {
    unsigned char p = 0;
    for (int counter = 0; counter < 8; counter++) {
        if (b & 1)
            p ^= a;
        bool hi_bit_set = (a & 0x80);
        a <<= 1;
        if (hi_bit_set)
            a ^= 0x1b;
        b >>= 1;
    }
    return p;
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
        while (q.empty() && !finished) {
            cv.wait(lk);
        }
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
    unsigned char roundKeys[176];
    KeyExpansion(key, roundKeys);

    EncryptJob job;
    while (inputQueue.pop(job)) {
        vector<unsigned char>& data = job.data;
        size_t blocks = data.size() / AES_BLOCK_SIZE;

        vector<unsigned char> cipher(data.size());

        for (size_t i = 0; i < blocks; ++i) {
            Cipher(&data[i * AES_BLOCK_SIZE], &cipher[i * AES_BLOCK_SIZE], roundKeys);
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
                while (cache.count(nextIndex)) {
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
    unsigned char roundKeys[176];
    KeyExpansion(key, roundKeys);

    DecryptJob job;
    while (inputQueue.pop(job)) {
        vector<unsigned char>& cipherData = job.cipher;
        size_t blocks = cipherData.size() / AES_BLOCK_SIZE;

        vector<unsigned char> plain(cipherData.size());

        for (size_t i = 0; i < blocks; ++i) {
            InvCipher(&cipherData[i * AES_BLOCK_SIZE], &plain[i * AES_BLOCK_SIZE], roundKeys);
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

                    while (cache.count(nextIndex)) {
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

        vector<thread> workers;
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

        thread writer(WriteWorker, ref(resultQueue), ref(fout), totalBlocks);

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

        vector<thread> workers;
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

        thread writer(WriteDecryptWorker_Stream, ref(resultQueue), ref(fout), totalBlocks);

        for (auto& t : workers) t.join();
        resultQueue.setFinished();
        writer.join();

        fin.close();
        fout.close();

		LOG(L"解密完成.\r\n");
    }

    return true;
}