#pragma once
#include <stdint.h>

namespace vlc {
constexpr uint32_t bitMs = 500;
constexpr uint8_t frameBits = 10;
constexpr uint32_t sampleMs = 5;
constexpr uint16_t lowAdc = 3900, highAdc = 4000;

inline uint8_t symbol(uint8_t value, uint8_t index) {
    if (index == 0) return 1;
    if (index >= 9) return 0;
    return (value >> (8 - index)) & 1;
}

// 20 點滑動平均。合計值直接比門檻，保留小數精度。
struct Filter {
    static constexpr unsigned count = 20;
    uint16_t ring[count] = {};
    unsigned pos = 0, used = 0;
    uint32_t sum = 0;
    int bit = -1;
    int push(uint16_t raw) {
        sum -= ring[pos];
        sum += raw;
        ring[pos] = raw;
        pos = (pos + 1) % count;
        if (used < count) ++used;
        if (used == count) {
            if (sum < lowAdc * count) bit = 1;
            else if (sum > highAdc * count) bit = 0;
        }
        return bit;
    }
};

enum class Event { none, sample, complete, falseStart, badStop, badCode, timeout };

class Receiver {
    bool active = false, dark = false;
    uint32_t darkSince = 0, start = 0;
    uint8_t next = 0;
    void reset(uint32_t now, int bit) {
        active = false;
        dark = (bit == 0);
        darkSince = now;
    }
public:
    uint8_t value = 0, index = 0;
    uint32_t elapsed = 0;
    // 只使用本板時間。無號相減可跨越 millis 回捲。
    Event feed(uint32_t now, int bit) {
        if (!active) {
            if (bit == 0) {
                if (!dark) darkSince = now;
                dark = true;
            } else {
                if (bit == 1 && dark && now - darkSince >= 100) {
                    active = true;
                    start = now;
                    value = next = 0;
                }
                dark = false;
            }
            return Event::none;
        }
        elapsed = now - start;
        const uint32_t due = bitMs / 2 + next * bitMs;
        if (elapsed < due) return Event::none;
        // 漏掉中央取樣窗時丟棄，不用一筆讀值補多個位元。
        if (elapsed > due + bitMs / 4 || bit < 0) {
            reset(now, bit);
            return Event::timeout;
        }
        index = next++;
        if (index == 0 && !bit) {
            reset(now, bit);
            return Event::falseStart;
        }
        if (index == 9) {
            reset(now, bit);
            return bit ? Event::badStop : Event::complete;
        }
        if (index) value = uint8_t((value << 1) | bit);
        return Event::sample;
    }
};
} // namespace vlc
