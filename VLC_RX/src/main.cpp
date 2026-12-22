#include <Arduino.h>
#include <protocol/Packet.h>

constexpr int photoPin = 34;
vlc::Filter filter;
vlc::Receiver receiver;
vlc::Parser parser;
vlc::SequenceTracker tracker;
uint32_t previous = 0, lastReport = 0;

void setup() {
    Serial.begin(115200);
    pinMode(photoPin, INPUT);
    analogReadResolution(12);
    Serial.println("RX READY P3 | 等待光學前導碼");
}

void report(vlc::Result result, uint32_t now) {
    using vlc::Result;
    if (result == Result::none) return;
    if (result == Result::complete) {
        const vlc::Order order = tracker.accept(parser.seq);
        const char* status = order == vlc::Order::gap ? "GAP" :
                             order == vlc::Order::repeat ? "REPEAT" :
                             order == vlc::Order::first ? "FIRST" : "NEXT";
        char text[vlc::maxPayload + 1] = {};
        for (unsigned i = 0; i < parser.len; ++i) {
            const uint8_t c = parser.data[i];
            text[i] = (c >= 32 && c <= 126) ? char(c) : '.';
        }
        Serial.printf("RX_PACKET=OK seq=%u len=%u crc=PASS order=%s t=%lu text=%s\n",
                      unsigned(parser.seq), unsigned(parser.len), status,
                      (unsigned long)now, text);
        return;
    }
    const char* reason = result == Result::badSync ? "SYNC" :
                         result == Result::badVersion ? "VERSION" :
                         result == Result::badLength ? "LENGTH" :
                         result == Result::badCrc ? "CRC" : "TIMEOUT";
    Serial.printf("RX_PACKET=%s crc=%s t=%lu\n", reason,
                  result == Result::badCrc ? "FAIL" : "NA", (unsigned long)now);
}

void loop() {
    const uint32_t now = millis();
    if (now - previous < vlc::sampleMs) {
        delay(1);
        return;
    }
    if (now - previous > 100) filter = vlc::Filter();
    previous = now;
    report(parser.tick(now), now);
    const uint16_t raw = analogRead(photoPin);
    const int bit = filter.push(raw);
    const vlc::Event event = receiver.feed(now, bit);
    if (event == vlc::Event::none && now - lastReport < 1000) return;
    lastReport = now;
    unsigned minAdc = 4095, maxAdc = 0;
    for (auto x : filter.ring) {
        if (x < minAdc) minAdc = x;
        if (x > maxAdc) maxAdc = x;
    }
    if (filter.used == filter.count) {
        Serial.printf("RX=%d i=%d raw=%u avg=%.2f min=%u max=%u t=%lu\n",
                      bit, event == vlc::Event::none || event == vlc::Event::timeout
                           ? -1 : int(receiver.index),
                      unsigned(raw), filter.sum / float(filter.count), minAdc,
                      maxAdc, (unsigned long)now);
    }
    if (event == vlc::Event::complete) {
        report(parser.feed(receiver.value, now), now);
    } else if (event != vlc::Event::none && event != vlc::Event::sample) {
        parser.reset();
        const char* reason = event == vlc::Event::falseStart ? "START" :
                             event == vlc::Event::badStop ? "STOP" : "TIMEOUT";
        Serial.printf("RX_ERR=%s duration=%lu\n", reason, (unsigned long)receiver.elapsed);
    }
}
