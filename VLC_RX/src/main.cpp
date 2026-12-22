#include <Arduino.h>
#include <protocol/Ascii.h>

constexpr int photoPin = 34;
vlc::Filter filter;
vlc::Receiver receiver;
char text[65] = {};
unsigned used = 0;
uint32_t lastByte = 0, previous = 0, lastReport = 0;

void setup() {
    Serial.begin(115200);
    pinMode(photoPin, INPUT);
    analogReadResolution(12);
    Serial.println("RX READY | 等待光訊號");
}

void loop() {
    const uint32_t now = millis();
    if (now - previous < vlc::sampleMs) {
        delay(1);
        return;
    }
    if (now - previous > 100) filter = vlc::Filter();
    previous = now;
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
        const uint8_t c = receiver.value;
        if (used == sizeof(text) - 1 || now - lastByte > 6500) used = 0;
        lastByte = now;
        text[used++] = (c >= 32 && c <= 126) ? char(c) : '.';
        text[used] = 0;
        Serial.printf("RX_OK=0x%02X duration=%lu text=%s\n", unsigned(c),
                      (unsigned long)receiver.elapsed, text);
    } else if (event != vlc::Event::none && event != vlc::Event::sample) {
        used = 0;
        const char* reason = event == vlc::Event::falseStart ? "START" :
                             event == vlc::Event::badStop ? "STOP" : "TIMEOUT";
        Serial.printf("RX_ERR=%s duration=%lu\n", reason, (unsigned long)receiver.elapsed);
    }
}
