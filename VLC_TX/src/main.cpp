#include <Arduino.h>
#include <protocol/Ascii.h>

constexpr int ledPin = 18;
constexpr unsigned capacity = 128;
uint8_t pending[capacity];
unsigned head = 0, queued = 0;
uint32_t due = 0, dropped = 0;
uint8_t indexTx = 0, byteTx = 0;
bool busy = false;

void setup() {
    pinMode(ledPin, OUTPUT);
    digitalWrite(ledPin, LOW);
    Serial.begin(115200);
    due = millis() + 1000;
#ifdef VLC_RAW_ASCII
    Serial.println("TX READY | 傳送完整 ASCII，包含 CR/LF");
#else
    Serial.println("TX READY | 輸入 ASCII，忽略 CR/LF");
#endif
}

void loop() {
    const uint32_t now = millis();
    if (int32_t(now - due) >= 0) {
        if (busy && indexTx == vlc::frameBits) {
            busy = false;
            Serial.printf("TX_DONE=0x%02X\n", unsigned(byteTx));
        }
        if (!busy && queued) {
            byteTx = pending[head];
            head = (head + 1) % capacity;
            --queued;
            indexTx = 0;
            busy = true;
            due = now;
        }
        if (busy) {
            const unsigned bit = vlc::symbol(byteTx, indexTx);
            digitalWrite(ledPin, bit ? HIGH : LOW);
            Serial.printf("TX=%u i=%u byte=0x%02X t=%lu\n", bit, unsigned(indexTx),
                          unsigned(byteTx), (unsigned long)now);
            ++indexTx;
            due += vlc::bitMs;
        } else {
            due = now;
        }
    }
    // 限制每輪讀取量，以免長輸入拖慢 LED 排程。
    for (int n = 0; n < 16 && Serial.available(); ++n) {
        int c = Serial.read();
        if (c < 0) break;
#ifndef VLC_RAW_ASCII
        if (c == '\r' || c == '\n') continue;
#endif
        if (queued == capacity || c > 127) {
            ++dropped;
            continue;
        }
        pending[(head + queued++) % capacity] = uint8_t(c);
    }
    if (dropped && Serial.availableForWrite() >= 48) {
        Serial.printf("DROP=%lu FULL/非ASCII\n", (unsigned long)dropped);
        dropped = 0;
    }
    delay(1);
}
