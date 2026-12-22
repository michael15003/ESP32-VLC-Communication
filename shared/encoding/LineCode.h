#pragma once
#include "../protocol/Ascii.h"

#ifndef VLC_MANCHESTER
#define VLC_MANCHESTER 1
#endif

namespace vlc {
static_assert(VLC_MANCHESTER == 0 || VLC_MANCHESTER == 1, "編碼模式錯誤");
constexpr bool useManchester = VLC_MANCHESTER != 0;
constexpr const char* lineName = useManchester ? "MANCHESTER" : "NRZ";
constexpr unsigned slotsPerBit = useManchester ? 2 : 1;
constexpr uint32_t slotMs = bitMs / slotsPerBit;
constexpr unsigned slotsPerByte = frameBits * slotsPerBit;

// 光學邏輯 1 表示 LED 亮。0 編為 10，1 編為 01。
inline int manchesterLevel(int logical, unsigned half) {
    return half == 0 ? 1 - logical : logical;
}

inline int decodePair(int first, int second) {
    if (first == 1 && second == 0) return 0;
    if (first == 0 && second == 1) return 1;
    return -1;
}

// 時基完全來自接收板。只追蹤位元中央的邊緣，忽略位元邊界的正常跳變。
class ManchesterReceiver {
    enum class Step { seek, firstCenter, edge, secondCenter };
    Step step = Step::seek;
    static constexpr uint32_t quarter = bitMs / 4;
    static constexpr uint32_t tolerance = 90;
    uint32_t lastSample = 0, darkSince = 0, midpoint = 0, start = 0;
    int previous = -1, first = -1;
    uint8_t next = 0;

    Event abandon(Event reason) {
        step = Step::seek;
        previous = -1;
        return reason;
    }
public:
    uint8_t value = 0, index = 0;
    int decoded = -1, phaseError = 0;
    uint32_t elapsed = 0;

    Event feed(uint32_t now, int level) {
        const bool gap = now - lastSample > 40;
        lastSample = now;
        const int old = previous;
        previous = level;
        if (step == Step::seek) {
            if (level == 0 && (old != 0 || gap)) darkSince = now;
            // 首個起始位為暗到亮。連續位元組之間也有停止後半與起始前半的暗態。
            if (gap || old != 0 || level != 1 || now - darkSince < 300)
                return Event::none;
            start = midpoint = now;
            next = value = 0;
            first = 0;
            phaseError = 0;
            step = Step::secondCenter;
            return Event::none;
        }

        elapsed = now - start;
        if (gap || level < 0) return abandon(Event::timeout);
        const uint32_t age = now - midpoint;
        if (step == Step::firstCenter) {
            if (age >= bitMs - quarter) {
                first = level;
                step = Step::edge;
            }
            return Event::none;
        }
        if (step == Step::edge) {
            if (age > bitMs + tolerance) return abandon(Event::badCode);
            if (old != level) {
                if (age < bitMs - tolerance) return abandon(Event::badCode);
                phaseError = int(age) - int(bitMs);
                midpoint = now;
                if (level == 0) darkSince = now;
                step = Step::secondCenter;
            }
            return Event::none;
        }
        if (level != old) return abandon(next == 0 ? Event::falseStart : Event::badCode);
        if (age < quarter) return Event::none;

        decoded = decodePair(first, level);
        if (decoded < 0) return abandon(Event::badCode);
        index = next++;
        if (index == 9) {
            step = Step::seek;
            return decoded == 0 ? Event::complete : abandon(Event::badStop);
        }
        if (index != 0) value = uint8_t((value << 1) | decoded);
        step = Step::firstCenter;
        return Event::sample;
    }
};

#if VLC_MANCHESTER
using LineReceiver = ManchesterReceiver;
#else
using LineReceiver = Receiver;
#endif
} // namespace vlc
