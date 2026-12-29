#include <Arduino.h>
#include <protocol/Packet.h>
#include <encoding/LineCode.h>
#include <runtime/Runtime.h>
#include <signal/Adaptive.h>

#ifndef VLC_ADAPTIVE
#define VLC_ADAPTIVE VLC_MANCHESTER
#endif
#if VLC_ADAPTIVE && !VLC_MANCHESTER
#error "自適應校準使用 Manchester 前導碼"
#endif

constexpr int photoPin = 34;
vlc::Runtime rt(Serial, "RX", vlc::sampleMs * 1000);
struct Sample {
    uint32_t stamp, number;
    uint16_t adc, raw;
};
uint32_t sampleNumber = 0, consumed = 0;
#if VLC_EXEC
QueueHandle_t samples = nullptr;
#endif
#if VLC_ADAPTIVE
using FrontEnd = vlc::AdaptiveFilter;
#else
using FrontEnd = vlc::Filter;
#endif
FrontEnd filter;
vlc::LineReceiver receiver;
vlc::Parser parser;
vlc::SequenceTracker tracker;
uint32_t previous = 0, lastReport = 0;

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
        rt.emit("RX_PACKET=OK seq=%u len=%u crc=%s order=%s t=%lu mode=%s fec=%u xor=%u corrected=%u text=%s\n",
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
        rt.emit("RX_PACKET=CRC crc=FAIL t=%lu mode=%s fec=%u xor=%u corrected=%u\n",
                      (unsigned long)now, vlc::lineName, unsigned(parser.options.fec),
                      unsigned(parser.options.useXor), parser.corrected);
    } else rt.emit("RX_PACKET=%s crc=NA t=%lu mode=%s\n", reason, (unsigned long)now, vlc::lineName);
}

// 一律使用 ADC 取樣當下的本板時間，避免把排隊時間當成光訊號間隔。
void decodeSample(const Sample& sample) {
    const uint32_t now = sample.stamp;
    if (sample.number != consumed + 1 || (consumed != 0 && now - previous > 40)) {
        filter = FrontEnd();
        receiver = vlc::LineReceiver();
        parser.reset();
        rt.emit("RX_ERR=SAMPLE_GAP t=%lu mode=%s\n", (unsigned long)now, vlc::lineName);
    }
    consumed = sample.number;
    previous = now;
    const vlc::Result timeout = parser.tick(now);
    report(timeout, now);
#if VLC_ADAPTIVE
    if (timeout != vlc::Result::none) filter.release();
#endif
    const uint16_t raw = sample.raw;
    const int bit = filter.push(sample.adc);
#if VLC_ADAPTIVE
    if (filter.weakSignal()) {
        rt.emit("RX_CAL=WEAK span=%d min_span=%d t=%lu\n", filter.span(), FrontEnd::minSpan,
                (unsigned long)now);
    }
#endif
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
#else
        const int decoded = valid ? bit : -1;
#endif
        char timing[28] = {};
#if VLC_MANCHESTER
        if (valid && receiver.index > 0)
            snprintf(timing, sizeof(timing), " phase_ms=%d", receiver.phaseError);
#endif
        char thresholds[48] = " th=3900/4000 cal=FIXED";
#if VLC_ADAPTIVE
        snprintf(thresholds, sizeof(thresholds), " th=%u/%u cal=%s", unsigned(filter.low),
                 unsigned(filter.high), filter.locked ? "LOCK" : "SEARCH");
        if (valid) filter.center(receiver.index, decoded);
#endif
        rt.emit("RX=%d i=%d light=%d raw=%u avg=%.2f min=%u max=%u t=%lu mode=%s%s%s\n",
                      decoded, valid ? int(receiver.index) : -1, bit, unsigned(raw),
                      filter.sum / float(filter.count), minAdc, maxAdc,
                      (unsigned long)now, vlc::lineName, timing, thresholds);
    }
    if (event == vlc::Event::complete) {
#if VLC_ADAPTIVE
        const vlc::State before = parser.stage();
#endif
        const vlc::Result result = parser.feed(receiver.value, now);
#if VLC_ADAPTIVE
        if (parser.stage() == vlc::State::preamble2) {
            // 解析器允許把拒收的 0x55 當下一包開頭，保留該字元的中心值。
            if (filter.locked) filter.release();
            filter.preambleByte(false);
        } else if (before == vlc::State::preamble2 && parser.stage() == vlc::State::syncFirst) {
            const bool ok = filter.preambleByte(true);
            if (ok) {
                rt.emit("RX_CAL=LOCK on=%u off=%u span=%d th=%u/%u t=%lu\n",
                        unsigned(filter.on), unsigned(filter.off), filter.span(),
                        unsigned(filter.low), unsigned(filter.high), (unsigned long)now);
            } else {
                rt.emit("RX_CAL=WEAK span=%d min_span=%d t=%lu\n", filter.span(),
                        FrontEnd::minSpan, (unsigned long)now);
                parser.reset();
                filter.release();
                return;
            }
        } else if (parser.stage() == vlc::State::idle && before != vlc::State::idle) {
            filter.release();
        }
#endif
        report(result, now);
    } else if (event != vlc::Event::none && event != vlc::Event::sample) {
        parser.reset();
#if VLC_ADAPTIVE
        filter.release();
#endif
        const char* reason = event == vlc::Event::falseStart ? "START" :
                             event == vlc::Event::badCode ? "MANCHESTER" :
                             event == vlc::Event::badStop ? "STOP" : "TIMEOUT";
        rt.emit("RX_ERR=%s duration=%lu mode=%s\n", reason, (unsigned long)receiver.elapsed, vlc::lineName);
    }
}

// 若通知累積，只讀一組當下的 ADC，不複製舊值補樣。
void captureSample(unsigned ticks) {
    if (!ticks) return;
    // 序號只計算真實讀值。短暫延遲由時間戳處理，佇列漏樣由序號察覺。
    ++sampleNumber;
    const uint32_t now = millis();
    rt.observe(micros());
    const uint16_t raw = uint16_t(analogRead(photoPin));
    uint16_t adc = raw;
#if VLC_ADAPTIVE
    uint32_t total = raw;
    for (unsigned n = 1; n < vlc::burstSize; ++n) total += analogRead(photoPin);
    adc = vlc::burstMean(total);
#endif
    Sample s{now, sampleNumber, adc, raw};
#if VLC_EXEC
    if (xQueueSend(samples, &s, 0) != pdTRUE) ++rt.queueFull;
#else
    decodeSample(s);
#endif
}

#if VLC_EXEC
void samplingTask(void*) {
    rt.waitReady();
    for (;;) captureSample(rt.ticks());
}

void decodeTask(void*) {
    rt.waitReady();
    Sample s;
    for (;;) {
        if (xQueueReceive(samples, &s, portMAX_DELAY) == pdTRUE) decodeSample(s);
    }
}
#endif

void setup() {
    Serial.begin(115200);
    pinMode(photoPin, INPUT);
    analogReadResolution(12);
#if VLC_EXEC
    samples = xQueueCreate(32, sizeof(Sample));
    const char* err = samples ? rt.start(samplingTask, "SamplingTask", decodeTask, "DecodeTask") : "RX_QUEUE";
    if (err) {
        Serial.printf("RX_INIT_FAIL=%s\n", err);
        for (;;) delay(1000);
    }
#endif
    rt.emit("RX READY P7 mode=%s RTOS=%s | 等待光學前導碼\n", vlc::lineName, vlc::schedule);
#if VLC_ADAPTIVE
    rt.emit("RX_CAL=SEARCH burst=%u window=%u vote=5 min_span=%d\n", vlc::burstSize, FrontEnd::count, FrontEnd::minSpan);
#endif
}

void loop() {
#if VLC_EXEC
    delay(1000);
#else
    if (millis() - previous >= vlc::sampleMs) captureSample(1);
    else delay(1);
#endif
    rt.stats(millis());
}
