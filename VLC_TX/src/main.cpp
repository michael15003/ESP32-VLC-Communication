#include <Arduino.h>
#include <protocol/Packet.h>

constexpr int ledPin = 18;
vlc::Frame frame;
uint8_t line[vlc::maxPayload];
unsigned used = 0, position = 0;
uint8_t nextSeq = 0;
bool invalid = false, busy = false;
uint32_t due = 0, idleSince = 0, waitMs = 1000;

void setup() {
    pinMode(ledPin, OUTPUT);
    digitalWrite(ledPin, LOW);
    Serial.begin(115200);
    idleSince = millis();
    Serial.println("TX READY P3 | 每行 1 至 32 個可列印 ASCII 字元，按 Enter 送出");
}

// 一行一包。忙碌時拒絕新的一整行，避免長時間等待後送出半行。
void readLine() {
    for (int n = 0; n < 16 && Serial.available(); ++n) {
        const int c = Serial.read();
        if (c < 0) break;
        if (c == '\r' || c == '\n') {
            if (invalid) Serial.println("DROP=INPUT_OR_BUSY");
            else if (used && !busy && frame.encode(nextSeq, line, used)) {
                Serial.printf("TX_PACKET=START seq=%u len=%u\n", unsigned(nextSeq), used);
                ++nextSeq;
                position = 0;
                busy = true;
                due = millis();
            }
            invalid = false;
            used = 0;
        } else if (busy || used >= sizeof(line) || c < 32 || c > 126) {
            invalid = true;
        } else if (!invalid) {
            line[used++] = uint8_t(c);
        }
    }
}

void loop() {
    const uint32_t now = millis();
    if (busy && int32_t(now - due) >= 0 && now - idleSince >= waitMs) {
        if (position == 0) due = now;
        if (position == frame.size * vlc::frameBits || now - due > vlc::bitMs / 4) {
            digitalWrite(ledPin, LOW);
            const bool done = position == frame.size * vlc::frameBits;
            Serial.printf("TX_PACKET=%s seq=%u t=%lu\n", done ? "DONE" : "ABORT",
                          unsigned(frame.bytes[5]), (unsigned long)now);
            busy = false;
            idleSince = now;
            waitMs = vlc::packetGap;
        } else {
            const unsigned offset = position / vlc::frameBits;
            const unsigned i = position % vlc::frameBits;
            const unsigned bit = vlc::symbol(frame.bytes[offset], i);
            digitalWrite(ledPin, bit ? HIGH : LOW);
            Serial.printf("TX=%u i=%u seq=%u offset=%u byte=0x%02X t=%lu\n", bit, i,
                          unsigned(frame.bytes[5]), offset, unsigned(frame.bytes[offset]),
                          (unsigned long)now);
            ++position;
            due += vlc::bitMs;
        }
    }
    readLine();
    delay(1);
}
