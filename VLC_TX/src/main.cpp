#include <Arduino.h>
#include <string.h>
#include <protocol/Packet.h>
#include <encoding/LineCode.h>

constexpr int ledPin = 18;
vlc::Frame frame;
uint8_t line[vlc::maxPayload + 7];
unsigned used = 0, position = 0;
uint8_t nextSeq = 0;
bool invalid = false, busy = false;
uint32_t due = 0, idleSince = 0, waitMs = 1000;

void setup() {
    pinMode(ledPin, OUTPUT);
    digitalWrite(ledPin, LOW);
    Serial.begin(115200);
    idleSince = millis();
    Serial.printf("TX READY P5 mode=%s | 每行 1 至 32 個可列印 ASCII 字元，按 Enter 送出\n", vlc::lineName);
}

// 指令只影響這一包。故障只在發射板產生，接收板不會得到錯位位置。
bool preparePacket() {
    frame.options = vlc::Options();
    unsigned skip = 0, errors = 0;
    if (used >= 2 && line[0] == '!' && line[1] == '!') skip = 1;
    else if (used >= 5 && !memcmp(line, "!fix ", 5)) {
        skip = 5;
        frame.options.fec = true;
        errors = 1;
    } else if (used >= 5 && !memcmp(line, "!raw ", 5)) {
        skip = 5;
        frame.options.fec = false;
        errors = 1;
    } else if (used >= 5 && !memcmp(line, "!two ", 5)) {
        skip = 5;
        frame.options.fec = true;
        errors = 2;
    } else if (used >= 5 && !memcmp(line, "!off ", 5)) {
        skip = 5;
        frame.options.fec = false;
    } else if (used >= 7 && !memcmp(line, "!plain ", 7)) {
        skip = 7;
        frame.options.useXor = false;
    }
    if (!frame.encode(nextSeq, line + skip, used - skip)) return false;
    // 位置 3 對應原始位元組最高位，雙錯再翻位置 5。
    if (errors == 1) frame.bytes[7] ^= frame.options.fec ? 0x04 : 0x80;
    if (errors == 2) frame.bytes[7] ^= 0x14;
    Serial.printf("TX_PACKET=START seq=%u len=%u mode=%s fec=%u xor=%u inject=%u first=0x%02X bytes=%u\n",
                  unsigned(nextSeq), unsigned(frame.bytes[6]), vlc::lineName,
                  unsigned(frame.options.fec), unsigned(frame.options.useXor), errors,
                  unsigned(frame.options.transform(line[skip])), frame.size);
    return true;
}

// 一行一包。忙碌時拒絕新的一整行，避免長時間等待後送出半行。
void readLine() {
    for (int n = 0; n < 16 && Serial.available(); ++n) {
        const int c = Serial.read();
        if (c < 0) break;
        if (c == '\r' || c == '\n') {
            if (invalid || (used && (busy || !preparePacket()))) Serial.println("DROP=INPUT_OR_BUSY");
            else if (used) {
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
        if (position == frame.size * vlc::slotsPerByte || now - due > vlc::slotMs / 4) {
            digitalWrite(ledPin, LOW);
            const bool done = position == frame.size * vlc::slotsPerByte;
            Serial.printf("TX_PACKET=%s seq=%u t=%lu mode=%s\n", done ? "DONE" : "ABORT",
                          unsigned(frame.bytes[5]), (unsigned long)now, vlc::lineName);
            busy = false;
            idleSince = now;
            waitMs = vlc::packetGap;
        } else {
            const unsigned offset = position / vlc::slotsPerByte;
            const unsigned i = (position / vlc::slotsPerBit) % vlc::frameBits;
            const unsigned half = position % vlc::slotsPerBit;
            const unsigned bit = vlc::symbol(frame.bytes[offset], i);
            const unsigned level = vlc::useManchester ? vlc::manchesterLevel(bit, half) : bit;
            digitalWrite(ledPin, level ? HIGH : LOW);
            Serial.printf("TX=%u i=%u seq=%u offset=%u byte=0x%02X t=%lu mode=%s half=%u led=%u\n", bit, i,
                          unsigned(frame.bytes[5]), offset, unsigned(frame.bytes[offset]),
                          (unsigned long)now, vlc::lineName, half, level);
            ++position;
            due += vlc::slotMs;
        }
    }
    readLine();
    delay(1);
}
