#pragma once
#include <stdint.h>
#include "Ascii.h"
#include "../encoding/Protection.h"

namespace vlc {
constexpr uint8_t preamble = 0x55, syncA = 0xD3, syncB = 0x91;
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
    uint8_t bytes[7 + 2 * (maxPayload + 1)] = {};
    unsigned size = 0;
    Options options;

    void appendBody(uint8_t b) {
        if (options.fec) {
            bytes[size++] = hammingEncode(b >> 4);
            bytes[size++] = hammingEncode(b & 15);
        } else bytes[size++] = b;
    }

    bool encode(uint8_t seq, const uint8_t* data, unsigned len) {
        size = 0;
        if (!data || len == 0 || len > maxPayload) return false;
        bytes[0] = bytes[1] = preamble;
        bytes[2] = syncA;
        bytes[3] = syncB;
        bytes[4] = options.flags();
        bytes[5] = seq;
        bytes[6] = uint8_t(len);
        size = 7;
        uint8_t crc = crc8(bytes + 4, 3);
        for (unsigned i = 0; i < len; ++i) {
            const uint8_t b = options.transform(data[i]);
            crc = updateCrc(crc, b);
            appendBody(b);
        }
        if (enableCrc) appendBody(crc);
        return true;
    }
};

enum class Result { none, complete, badSync, badVersion, badLength, badPadding, badCrc, timeout };
enum class State { idle, preamble2, syncFirst, syncSecond, header, sequence, length, payload, check };

class Parser {
    State state = State::idle;
    uint32_t last = 0;
    uint8_t received = 0, crc = 0;
    bool haveHigh = false;
    uint8_t highNibble = 0;
    Result finish() {
        reset();
        for (unsigned i = 0; i < len; ++i) data[i] = options.transform(data[i]);
        return Result::complete;
    }
    Result reject(Result why, uint8_t b) {
        // 失敗位元組也可能是下一個前導碼的第一個位元組。
        state = b == preamble ? State::preamble2 : State::idle;
        return why;
    }
public:
    // 只有 complete 事件允許上層使用本次資料。
    Options options;
    unsigned corrected = 0;
    uint8_t seq = 0, len = 0;
    uint8_t data[maxPayload] = {};
    State stage() const { return state; }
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
        // 以線上的位元組更新逾時，每兩個碼字才交給封包狀態機一次。
        if ((state == State::payload || state == State::check) && options.fec) {
            if (b & 0x80) return reject(Result::badPadding, b);
            const uint8_t nibble = hammingDecode(b, corrected);
            if (!haveHigh) {
                highNibble = nibble;
                haveHigh = true;
                return Result::none;
            }
            b = uint8_t((highNibble << 4) | nibble);
            haveHigh = false;
        }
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
            corrected = 0;
            haveHigh = false;
            state = State::header;
            break;
        case State::header:
            options.fec = (b & 1) != 0;
            options.useXor = (b & 2) != 0;
            if (b != options.flags()) return reject(Result::badVersion, b);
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
            if (received == len) {
                if (!enableCrc) return finish();
                state = State::check;
            }
            break;
        case State::check:
            if (b == crc) return finish();
            reset();
            return Result::badCrc;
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
