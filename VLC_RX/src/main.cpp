#include <Arduino.h>
#include <protocol/Packet.h>
#include <encoding/LineCode.h>

constexpr int photoPin = 34;
vlc::Filter filter;
vlc::LineReceiver receiver;
vlc::Parser parser;
vlc::SequenceTracker tracker;
uint32_t previous = 0, lastReport = 0;

void setup() {
    Serial.begin(115200);
    pinMode(photoPin, INPUT);
    analogReadResolution(12);
    Serial.printf("RX READY P5 mode=%s | 等待光學前導碼\n", vlc::lineName);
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
        Serial.printf("RX_PACKET=OK seq=%u len=%u crc=%s order=%s t=%lu mode=%s fec=%u xor=%u corrected=%u text=%s\n",
                      unsigned(parser.seq), unsigned(parser.len), vlc::enableCrc ? "PASS" : "OFF",
                      status, (unsigned long)now, vlc::lineName, unsigned(parser.options.fec),
                      unsigned(parser.options.useXor), parser.corrected, text);
        return;
    }
    const char* reason = result == Result::badSync ? "SYNC" :
                         result == Result::badVersion ? "VERSION" :
                         result == Result::badLength ? "LENGTH" :
                         result == Result::badPadding ? "PADDING" :
                         result == Result::badCrc ? "CRC" : "TIMEOUT";
    if (result == Result::badCrc) {
        Serial.printf("RX_PACKET=CRC crc=FAIL t=%lu mode=%s fec=%u xor=%u corrected=%u\n",
                      (unsigned long)now, vlc::lineName, unsigned(parser.options.fec),
                      unsigned(parser.options.useXor), parser.corrected);
    } else Serial.printf("RX_PACKET=%s crc=NA t=%lu mode=%s\n", reason, (unsigned long)now, vlc::lineName);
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
        const bool valid = event == vlc::Event::sample || event == vlc::Event::complete;
#if VLC_MANCHESTER
        const int decoded = valid ? receiver.decoded : -1;
        const int phase = receiver.phaseError;
#else
        const int decoded = valid ? bit : -1;
#endif
        Serial.printf("RX=%d i=%d light=%d raw=%u avg=%.2f min=%u max=%u t=%lu mode=%s",
                      decoded, valid ? int(receiver.index) : -1, bit, unsigned(raw),
                      filter.sum / float(filter.count), minAdc, maxAdc,
                      (unsigned long)now, vlc::lineName);
#if VLC_MANCHESTER
        if (valid && receiver.index > 0) Serial.printf(" phase_ms=%d", phase);
#endif
        Serial.println("");
    }
    if (event == vlc::Event::complete) {
        report(parser.feed(receiver.value, now), now);
    } else if (event != vlc::Event::none && event != vlc::Event::sample) {
        parser.reset();
        const char* reason = event == vlc::Event::falseStart ? "START" :
                             event == vlc::Event::badCode ? "MANCHESTER" :
                             event == vlc::Event::badStop ? "STOP" : "TIMEOUT";
        Serial.printf("RX_ERR=%s duration=%lu mode=%s\n", reason, (unsigned long)receiver.elapsed, vlc::lineName);
    }
}
