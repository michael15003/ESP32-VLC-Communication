#pragma once
#include "../protocol/Ascii.h"

namespace vlc {
// 每個計時通知對應一組實際 ADC 轉換，四次讀值不當成四個時槽。
constexpr unsigned burstSize = 4;
inline uint16_t burstMean(uint32_t total) {
    return uint16_t((total + burstSize / 2) / burstSize);
}

class Majority {
    uint8_t history = 0;
public:
    int push(int bit) {
        history = uint8_t(((history << 1) | (bit & 1)) & 31);
        unsigned votes = 0;
        for (uint8_t v = history; v; v >>= 1) votes += v & 1;
        return votes >= 3;
    }
};

// 每 25 ms 留一個平滑後的樣本，搜尋窗需涵蓋 Manchester 最長的同亮度區段。
class AdaptiveFilter {
    static constexpr unsigned bins = 32;
    uint16_t recent[bins] = {};
    unsigned cursor = 0, filled = 0, divider = 0;
    int candidate = 0;
    Majority voter;
    uint16_t centers[frameBits] = {};
    uint32_t trainOn = 0, trainOff = 0;
    unsigned trained = 0, weakSamples = 0;

    void thresholds() {
        // 反相 ADC。上下門檻取光強差的 40% 與 60%。
        low = on + (off - on) * 2 / 5;
        high = off - (off - on) * 2 / 5;
    }
    void search(uint16_t value) {
        if (divider++ == 0) {
            recent[cursor] = value;
            cursor = (cursor + 1) % bins;
            if (filled < bins) ++filled;
        }
        if (divider == 5) divider = 0;
        on = off = value;
        for (unsigned i = 0; i < filled; ++i) {
            if (recent[i] < on) on = recent[i];
            if (recent[i] > off) off = recent[i];
        }
        thresholds();
    }
public:
    static constexpr int minSpan = 96;
    static constexpr unsigned count = Filter::count;
    uint16_t ring[count] = {};
    unsigned used = 0, pos = 0;
    uint32_t sum = 0;
    uint16_t on = 0, off = 0, low = 0, high = 0;
    bool locked = false;
    int span() const { return int(off) - int(on); }

    // 連續 150 ms 可見微弱起伏而未達對比要求，供操作者調整光路。
    bool weakSignal() {
        if (locked || span() < 32 || span() >= minSpan) {
            weakSamples = 0;
            return false;
        }
        if (weakSamples > 30) return false;
        return ++weakSamples == 30;
    }

    int push(uint16_t adc) {
        sum -= ring[pos];
        ring[pos] = adc;
        sum += adc;
        pos = (pos + 1) % count;
        if (used < count) ++used;
        if (used < count) return -1;
        if (!locked) search(uint16_t((sum + count/2) / count));
        if (span() < minSpan) candidate = 0;
        else if (sum < low * count) candidate = 1;
        else if (sum > high * count) candidate = 0;
        return voter.push(candidate);
    }

    // 僅在解碼器確認後半位中心時記錄，包含起始位與停止位。
    void center(unsigned index, int light) {
        const uint16_t level = uint16_t((sum + count/2) / count);
        if (index < frameBits) centers[index] = level;
        if (!locked) return;
        // 用緩慢且有限幅的更新追蹤環境變化，單次離群值不改變門檻。
        uint16_t& ref = light ? on : off;
        const int delta = int(level) - ref;
        if (delta > span()/3 || delta < -span()/3) return;
        const int next = int(ref) + (delta + (delta >= 0 ? 4 : -4)) / 8;
        if (light ? int(off) - next < minSpan : next - int(on) < minSpan) return;
        ref = uint16_t(next);
        thresholds();
    }

    // 只有封包解析器認出的兩個連續 0x55 可以用來校準。每個字元有五亮五暗。
    bool preambleByte(bool second) {
        if (!second) {
            trained = 0;
            trainOn = trainOff = 0;
        }
        for (unsigned i = 0; i < frameBits; ++i) {
            if (i % 2 == 0) trainOn += centers[i];
            else trainOff += centers[i];
        }
        ++trained;
        if (!second) return true;
        if (trained != 2) return false;
        on = uint16_t((trainOn + 5) / 10);
        off = uint16_t((trainOff + 5) / 10);
        if (span() < minSpan) return false;
        thresholds();
        locked = true;
        return true;
    }

    void release() {
        locked = false;
        trained = 0;
        trainOn = trainOff = 0;
        cursor = filled = divider = weakSamples = 0;
        candidate = 0;
        voter = Majority();
    }
};
} // namespace vlc
