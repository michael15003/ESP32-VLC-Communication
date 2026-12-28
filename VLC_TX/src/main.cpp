#include <Arduino.h>
#include <string.h>
#include <protocol/Packet.h>
#include <encoding/LineCode.h>

#include <runtime/Runtime.h>

constexpr int ledPin = 18;
vlc::Runtime rt(Serial, "TX", vlc::slotMs * 1000);
vlc::Frame frame;
uint8_t line[vlc::maxPayload + 7];
unsigned used = 0, position = 0;
uint8_t nextSeq = 0;
bool invalid = false, active = false;
std::atomic<bool> busy{false};
uint32_t idleSince = 0, waitMs = 1000, due = 0;
#if VLC_EXEC
QueueHandle_t jobs = nullptr;
#endif

// 指令只影響這一包。故障只在發射板產生，接收板不會得到錯位位置。
bool preparePacket() {
    vlc::Frame packet;
    packet.options = vlc::Options();
    unsigned skip = 0, errors = 0;
    if (used >= 2 && line[0] == '!' && line[1] == '!') skip = 1;
    else if (used >= 5 && !memcmp(line, "!fix ", 5)) {
        skip = 5;
        packet.options.fec = true;
        errors = 1;
    } else if (used >= 5 && !memcmp(line, "!raw ", 5)) {
        skip = 5;
        packet.options.fec = false;
        errors = 1;
    } else if (used >= 5 && !memcmp(line, "!two ", 5)) {
        skip = 5;
        packet.options.fec = true;
        errors = 2;
    } else if (used >= 5 && !memcmp(line, "!off ", 5)) {
        skip = 5;
        packet.options.fec = false;
    } else if (used >= 7 && !memcmp(line, "!plain ", 7)) {
        skip = 7;
        packet.options.useXor = false;
    }
    if (!packet.encode(nextSeq, line + skip, used - skip)) return false;
    // 位置 3 對應原始位元組最高位，雙錯再翻位置 5。
    if (errors == 1) packet.bytes[7] ^= packet.options.fec ? 0x04 : 0x80;
    if (errors == 2) packet.bytes[7] ^= 0x14;
    // 只有 InputTask 接受文字。發送中拒絕下一行，避免修改進行中的訊框。
    busy.store(true);
#if VLC_EXEC
    if (xQueueSend(jobs, &packet, 0) != pdTRUE) {
        ++rt.queueFull;
        busy.store(false);
        return false;
    }
#else
    frame = packet;
    active = true;
    position = 0;
    due = millis();
#endif
    rt.emit("TX_PACKET=START seq=%u len=%u mode=%s fec=%u xor=%u inject=%u first=0x%02X bytes=%u\n",
                  unsigned(nextSeq), unsigned(packet.bytes[6]), vlc::lineName,
                  unsigned(packet.options.fec), unsigned(packet.options.useXor), errors,
                  unsigned(packet.options.transform(line[skip])), packet.size);
    return true;
}

// 一行一包。忙碌時拒絕新的一整行，避免長時間等待後送出半行。
void readLine() {
    for (int n = 0; n < 16 && Serial.available(); ++n) {
        const int c = Serial.read();
        if (c < 0) break;
        if (c == '\r' || c == '\n') {
            if (invalid || (used && (busy || !preparePacket()))) rt.emit("DROP=INPUT_OR_BUSY\n");
            else if (used) ++nextSeq;
            invalid = false;
            used = 0;
        } else if (busy || used >= sizeof(line) || c < 32 || c > 126) {
            invalid = true;
        } else if (!invalid) {
            line[used++] = uint8_t(c);
        }
    }
}

void finishPacket(uint32_t now, bool done) {
    digitalWrite(ledPin, LOW);
    rt.emit("TX_PACKET=%s seq=%u t=%lu mode=%s\n", done ? "DONE" : "ABORT",
            unsigned(frame.bytes[5]), (unsigned long)now, vlc::lineName);
    active = false;
    idleSince = now;
    waitMs = vlc::packetGap;
    busy.store(false);
}

// 每次喚醒最多輸出一個時槽，不快速補送已錯過的光訊號。
void transmit(uint32_t now, unsigned ticks) {
#if VLC_EXEC
    if (!active && ticks && xQueueReceive(jobs, &frame, 0) == pdTRUE) {
        active = true;
        position = 0;
    }
#else
    if (int32_t(now - due) < 0) return;
#endif
    if (!active || now - idleSince < waitMs) return;
    if (position == 0) {
        if (!ticks) return;
        due = now;
    }
    const int32_t error = int32_t(now - due);
    const int32_t limit = vlc::slotMs / 4;
    if (ticks != 1 || error > limit || error < -limit) {
        finishPacket(now, false);
        return;
    }
    rt.observe(micros(), position == 0);
    if (position == frame.size * vlc::slotsPerByte) {
        finishPacket(now, true);
        return;
    }
    const unsigned offset = position / vlc::slotsPerByte;
    const unsigned i = (position / vlc::slotsPerBit) % vlc::frameBits;
    const unsigned half = position % vlc::slotsPerBit;
    const unsigned bit = vlc::symbol(frame.bytes[offset], i);
    const unsigned level = vlc::useManchester ? vlc::manchesterLevel(bit, half) : bit;
    digitalWrite(ledPin, level ? HIGH : LOW);
    rt.emit("TX=%u i=%u seq=%u offset=%u byte=0x%02X t=%lu mode=%s half=%u led=%u\n",
            bit, i, unsigned(frame.bytes[5]), offset, unsigned(frame.bytes[offset]),
            (unsigned long)now, vlc::lineName, half, level);
    ++position;
    due += vlc::slotMs;
}

#if VLC_EXEC
void inputTask(void*) {
    rt.waitReady();
    for (;;) {
        readLine();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void txTask(void*) {
    rt.waitReady();
    for (;;) {
        const unsigned ticks = rt.ticks();
        transmit(millis(), ticks);
    }
}
#endif

void setup() {
    pinMode(ledPin, OUTPUT);
    digitalWrite(ledPin, LOW);
    Serial.begin(115200);
    idleSince = millis();
#if VLC_EXEC
    jobs = xQueueCreate(1, sizeof(vlc::Frame));
    const char* err = jobs ? rt.start(txTask, "TxTask", inputTask, "InputTask") : "TX_QUEUE";
    if (err) {
        Serial.printf("TX_INIT_FAIL=%s\n", err);
        for (;;) delay(1000);
    }
#endif
    rt.emit("TX READY P6 mode=%s RTOS=%s | 每行 1 至 32 個 ASCII 字元，按 Enter 送出\n",
            vlc::lineName, vlc::schedule);
}

void loop() {
#if VLC_EXEC
    delay(1000);
#else
    transmit(millis(), 1);
    readLine();
    delay(1);
#endif
    rt.stats(millis());
}
