#pragma once
#include <stdint.h>

namespace vlc {
// 教學用的固定 XOR 遮罩，無保密或認證能力。
constexpr uint8_t demoMask = 0x5A;
// 僅供對照實驗，TX、RX 必須一致。預設不能由外來封包關閉 CRC。
#ifndef VLC_CRC
#define VLC_CRC 1
#endif
static_assert(VLC_CRC == 0 || VLC_CRC == 1, "CRC 設定須為 0 或 1");
constexpr bool enableCrc = VLC_CRC != 0;
constexpr bool defaultXor = true;
constexpr bool defaultFec = true;

struct Options {
    bool fec = defaultFec, useXor = defaultXor;
    uint8_t flags() const {
        return uint8_t(0x20 | (enableCrc ? 4 : 0) | (useXor ? 2 : 0) | (fec ? 1 : 0));
    }
    uint8_t transform(uint8_t b) const { return useXor ? uint8_t(b ^ demoMask) : b; }
};

// 偶同位。位置由最低位 1 數到 7，資料最高位先放入 3、5、6、7。
inline uint8_t hammingEncode(uint8_t nibble) {
    const unsigned a = (nibble >> 3) & 1, b = (nibble >> 2) & 1;
    const unsigned c = (nibble >> 1) & 1, d = nibble & 1;
    return uint8_t((a ^ b ^ d) | ((a ^ c ^ d) << 1) | (a << 2) |
                   ((b ^ c ^ d) << 3) | (b << 4) | (c << 5) | (d << 6));
}

inline uint8_t hammingDecode(uint8_t word, unsigned& corrected) {
    unsigned syndrome = 0;
    for (unsigned pos = 1; pos <= 7; ++pos)
        if (word & (1u << (pos - 1))) syndrome ^= pos;
    // 非零症候值只代表嘗試修正，仍須通過整包 CRC。
    if (syndrome) {
        word ^= uint8_t(1u << (syndrome - 1));
        ++corrected;
    }
    return uint8_t(((word >> 2 & 1) << 3) | ((word >> 4 & 1) << 2) |
                   ((word >> 5 & 1) << 1) | (word >> 6 & 1));
}
} // namespace vlc
