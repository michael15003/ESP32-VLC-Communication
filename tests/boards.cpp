#include <Arduino.h>
#include <protocol/Packet.h>
#include <encoding/LineCode.h>
#include <runtime/Runtime.h>
#include <signal/Adaptive.h>
#include <cassert>
#include <random>

namespace transmitter {
MockPort Serial;
uint32_t clockMs;
uint32_t millis() { return clockMs; }
uint32_t micros() { return clockMs * 1000; }
bool led;
void digitalWrite(int pin, int state) {
    assert(pin == 18);
    led = state;
}
#include "../VLC_TX/src/main.cpp"
}

namespace detector {
MockPort Serial;
uint32_t clockMs;
uint32_t millis() { return clockMs; }
uint32_t micros() { return clockMs * 1000; }
int lightAdc;
int analogRead(int pin) {
    assert(pin == 34);
    return lightAdc;
}
#include "../VLC_RX/src/main.cpp"
}

// 將模擬時間映射成兩板不同的時鐘，接收器只取得合成 ADC。
#if VLC_EXEC
static mock::Timer txTimer, rxTimer;
static uint32_t nextSample = 7331;
void drain() {
    while (transmitter::rt.writeOne(0)) {}
    while (detector::rt.writeOne(0)) {}
}
void consume() {
    detector::Sample s;
    while (xQueueReceive(detector::samples, &s, 0)) detector::decodeSample(s);
}
#endif
static uint32_t t = 0;
static std::mt19937 rng(792);
void simulate(unsigned duration, int flipBit = -1) {
    for (unsigned j = 0; j < duration; ++j, ++t) {
        transmitter::clockMs = t;
#if VLC_EXEC
        if (t % 5 == 0) transmitter::readLine();
        if (t % vlc::slotMs == 0) {
            txTimer.fire();
            transmitter::transmit(t, transmitter::rt.ticks());
        }
#else
        transmitter::loop();
#endif
        bool on = transmitter::led;
        // 兩板只有光路相連。注錯依 TX 的實際時槽起點對齊。
        if (flipBit >= 0 && transmitter::active && transmitter::position &&
            (transmitter::position - 1) / vlc::slotsPerBit == unsigned(flipBit)) on = !on;
        detector::clockMs = 7331 + t * 101 / 100;
        int raw = (on ? 3839 : 4095) + int(rng()%81) - 40;
        detector::lightAdc = raw > 4095 ? 4095 : raw;
#if VLC_EXEC
        if (detector::clockMs >= nextSample) {
            nextSample += vlc::sampleMs;
            rxTimer.fire();
            detector::captureSample(detector::rt.ticks());
        }
        if (t % 13 == 0) consume();
        if (t % 10 == 0) drain();
        if (t % 1000 == 0) {
            transmitter::loop();
            detector::loop();
        }
#else
        detector::loop();
#endif
    }
}

int main() {
    transmitter::setup();
#if VLC_EXEC
    txTimer = mock::timer;
#endif
    detector::setup();
#if VLC_EXEC
    rxTimer = mock::timer;
    assert(txTimer.period == vlc::slotMs * 1000 && rxTimer.period == 5000);
    assert(mock::tasks.size() == 6);
    for (unsigned i = 0; i < 6; ++i)
        assert(mock::tasks[i].core == ((i%3 == 2 || VLC_EXEC == 1) ? 1 : 0));
    drain();
#endif
    auto& input = transmitter::Serial.input;
    auto& output = transmitter::Serial.output;
    auto& rx = detector::Serial.output;
    simulate(1200);
    input = "\r\n" + std::string(33, 'X') + "\n";
    simulate(100);
    assert(!transmitter::busy && output.find("DROP=") != std::string::npos);
    input = "123";
    simulate(200);
    assert(!transmitter::busy && !transmitter::led);
    input = "\r\n";
    simulate(2000);
    input = "BUSY\n";
    simulate(72000);
    assert(rx.find("text=") == std::string::npos);
    simulate(4000);
    assert(rx.find("RX_PACKET=OK seq=0 len=3 crc=PASS order=FIRST") != std::string::npos);
    assert(!transmitter::busy && !transmitter::led);
    assert(rx.find("fec=1 xor=1 corrected=0 text=123") != std::string::npos);
    // 多留三秒暗態，包含前包結束後的必要間隔。
    simulate(3000);
    auto send = [&](const std::string& line, unsigned ms, int flip = -1) {
        const auto before = rx.size();
        input = line + "\r\n";
        simulate(ms + 3000, flip);
        assert(!transmitter::busy && !transmitter::led);
        return rx.substr(before);
    };
    auto fixed = send("!fix A", 55000);
    assert(output.find("fec=1 xor=1 inject=1 first=0x1B bytes=11") != std::string::npos);
    assert(fixed.find("crc=PASS order=NEXT") != std::string::npos);
    assert(fixed.find("corrected=1 text=A\n") != std::string::npos);
    auto raw = send("!raw A", 45000);
    assert(raw.find("RX_PACKET=CRC crc=FAIL") != std::string::npos);
    assert(raw.find("fec=0 xor=1 corrected=0") != std::string::npos);
    assert(raw.find("text=") == std::string::npos);
    auto bad = send("!two A", 55000);
    assert(bad.find("RX_PACKET=CRC crc=FAIL") != std::string::npos);
    assert(bad.find("text=") == std::string::npos);
    auto recovered = send("HELLO ESP32", 155000);
    assert(recovered.find("RX_PACKET=OK seq=4 len=11 crc=PASS order=GAP") != std::string::npos);
    assert(recovered.find("corrected=0 text=HELLO ESP32\n") != std::string::npos);
    // 另外直接在合成光路翻轉一個資料位，獨立於韌體內建注入。
    assert(send("B", 55000, 7*10+6).find("corrected=1 text=B\n") != std::string::npos);
    assert(send("!off A", 45000).find("fec=0 xor=1 corrected=0 text=A\n") != std::string::npos);
    assert(send("!plain A", 55000).find("fec=1 xor=0 corrected=0 text=A\n") != std::string::npos);
    assert(send("!!fix A", 105000).find("corrected=0 text=!fix A\n") != std::string::npos);
    assert(rx.find("RX_ERR=") == std::string::npos);
    assert(rx.find("RTOS=" + std::string(vlc::schedule)) != std::string::npos);
    assert(rx.find("missed=0 qfull=0 logdrop=0") != std::string::npos);
#if VLC_EXEC
    // 製造佇列飽和、漏時槽和重複通知，驗證丟棄與重新同步。
    drain();
    for (int i=0; i<20; ++i) detector::rt.emit("test\n");
    assert(detector::rt.logDrop == 4);
    drain();
    input = "T\n";
    simulate(700);
    assert(transmitter::active);
    txTimer.fire(2);
    transmitter::transmit(t, transmitter::rt.ticks());
    assert(!transmitter::busy && !transmitter::led && transmitter::rt.missed == 1);
    drain();
    assert(output.find("TX_PACKET=ABORT") != std::string::npos);
    consume();
    for (unsigned i=0; i<33; ++i) {
        detector::clockMs += 5;
        detector::captureSample(1);
    }
    assert(detector::rt.queueFull == 1);
    consume();
    detector::clockMs += 5;
    detector::captureSample(1);
    consume();
    drain();
    assert(rx.find("RX_ERR=SAMPLE_GAP") != std::string::npos);
    rxTimer.fire(3);
    const unsigned prevSample = detector::sampleNumber;
    detector::clockMs += 15;
    detector::captureSample(detector::rt.ticks());
    assert(detector::sampleNumber == prevSample + 1 && detector::rt.missed == 2);
    consume();
    assert(detector::consumed == prevSample + 1);
    t += 200;
    nextSample = 7331 + t * 101 / 100;
    simulate(3500);
    assert(send("A", 55000).find("corrected=0 text=A\n") != std::string::npos);
    assert(send("!fix A", 55000).find("corrected=1 text=A\n") != std::string::npos);
    assert(send("!raw A", 45000).find("crc=FAIL") != std::string::npos);
    const auto z = send("Z", 55000);
    assert(z.find("crc=PASS order=GAP") != std::string::npos);
    assert(z.find("corrected=0 text=Z\n") != std::string::npos);
    for (int fail=1; fail<=8; ++fail) {
        vlc::Runtime trial(transmitter::Serial, "TEST", 5000);
        mock::failAt = fail;
        assert(trial.start(transmitter::txTask, "t", transmitter::inputTask, "i") != nullptr);
    }
    std::puts("PASS: timer callback, core policy, full queues, abort, resync, startup failures");
#endif
    std::puts(vlc::schedule);
    std::puts(vlc::lineName);
    std::puts("PASS: TX/RX loops, ADC noise, 1% offset, correction on/off, CRC drop, recovery, XOR");
}
