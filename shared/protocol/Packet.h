#pragma once
#include <stdint.h>
#include "Ascii.h"

namespace vlc {
constexpr uint8_t preamble = 0x55, syncA = 0xD3, syncB = 0x91, version = 1;
constexpr uint8_t maxPayload = 32, overhead = 8;
constexpr uint32_t byteMs = frameBits * bitMs;
constexpr uint32_t interByteTimeout = byteMs + 1500;
constexpr uint32_t packetGap = 2500;
static_assert(byteMs + packetGap > interByteTimeout, "封包間隔須足以清除截斷訊框");

// CRC-8，最高位先，初值與輸出互斥或均為零，無反射。
inline uint8_t updateCrc(uint8_t crc, uint8_t data) {
    crc ^= data;
    for (int i = 0; i < 8; ++i)
        crc = uint8_t((crc << 1) ^ ((crc & 0x80) ? 0x07 : 0));
    return crc;
}

inline uint8_t crc8(const uint8_t* data, unsigned size) {
    uint8_t crc = 0;
    for (unsigned i = 0; i < size; ++i) crc = updateCrc(crc, data[i]);
    return crc;
}

struct Frame {
    uint8_t bytes[maxPayload + overhead] = {};
    unsigned size = 0;
    bool encode(uint8_t seq, const uint8_t* data, unsigned len) {
        size = 0;
        if (!data || len == 0 || len > maxPayload) return false;
        bytes[0] = bytes[1] = preamble;
        bytes[2] = syncA;
        bytes[3] = syncB;
        bytes[4] = version;
        bytes[5] = seq;
        bytes[6] = uint8_t(len);
        for (unsigned i = 0; i < len; ++i) bytes[7 + i] = data[i];
        bytes[7 + len] = crc8(bytes + 4, 3 + len);
        size = overhead + len;
        return true;
    }
};

enum class Result { none, complete, badSync, badVersion, badLength, badCrc, timeout };
enum class State { idle, preamble2, syncFirst, syncSecond, header, sequence, length, payload, check };

class Parser {
    State state = State::idle;
    uint32_t last = 0;
    uint8_t received = 0, crc = 0;
    Result reject(Result why, uint8_t b) {
        // 失敗位元組也可能是下一個前導碼的第一個位元組。
        state = b == preamble ? State::preamble2 : State::idle;
        return why;
    }
public:
    // 只有 complete 事件允許上層使用本次資料。
    uint8_t seq = 0, len = 0;
    uint8_t data[maxPayload] = {};
    void reset() { state = State::idle; }
    Result tick(uint32_t now) {
        if (state != State::idle && now - last >= interByteTimeout) {
            reset();
            return Result::timeout;
        }
        return Result::none;
    }
    Result feed(uint8_t b, uint32_t now) {
        const Result expired = tick(now);
        last = now;
        switch (state) {
        case State::idle:
            if (b == preamble) state = State::preamble2;
            return expired;
        case State::preamble2:
            if (b != preamble) return reject(Result::badSync, b);
            state = State::syncFirst;
            break;
        case State::syncFirst:
            if (b == preamble) break;
            if (b != syncA) return reject(Result::badSync, b);
            state = State::syncSecond;
            break;
        case State::syncSecond:
            if (b != syncB) return reject(Result::badSync, b);
            state = State::header;
            break;
        case State::header:
            if (b != version) return reject(Result::badVersion, b);
            crc = updateCrc(0, b);
            state = State::sequence;
            break;
        case State::sequence:
            seq = b;
            crc = updateCrc(crc, b);
            state = State::length;
            break;
        case State::length:
            if (!b || b > maxPayload) return reject(Result::badLength, b);
            len = b;
            received = 0;
            crc = updateCrc(crc, b);
            state = State::payload;
            break;
        case State::payload:
            data[received++] = b;
            crc = updateCrc(crc, b);
            if (received == len) state = State::check;
            break;
        case State::check:
            reset();
            return b == crc ? Result::complete : Result::badCrc;
        }
        return Result::none;
    }
};

enum class Order { first, next, gap, repeat };
struct SequenceTracker {
    bool seen = false;
    uint8_t last = 0;
    Order accept(uint8_t seq) {
        const uint8_t delta = uint8_t(seq - last);
        const Order order = !seen ? Order::first : delta == 0 ? Order::repeat :
                            delta == 1 ? Order::next : Order::gap;
        seen = true;
        last = seq;
        return order;
    }
};
} // namespace vlc
