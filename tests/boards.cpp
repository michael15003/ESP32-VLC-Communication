#include <Arduino.h>
#include <protocol/Packet.h>
#include <encoding/LineCode.h>
#include <cassert>
#include <random>

namespace transmitter {
MockPort Serial;
uint32_t clockMs;
uint32_t millis() { return clockMs; }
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
int lightAdc;
int analogRead(int pin) {
    assert(pin == 34);
    return lightAdc;
}
#include "../VLC_RX/src/main.cpp"
}

// 將模擬時間映射成兩板不同的時鐘，接收器只取得合成 ADC。
static uint32_t t = 0;
static std::mt19937 rng(792);
void simulate(unsigned duration, int flipBit = -1) {
    for (unsigned j = 0; j < duration; ++j, ++t) {
        transmitter::clockMs = t;
        transmitter::loop();
        bool on = transmitter::led;
        if (flipBit >= 0 && j / vlc::bitMs == unsigned(flipBit)) on = !on;
        detector::clockMs = 7331 + t * 101 / 100;
        int raw = (on ? 3839 : 4095) + int(rng()%81) - 40;
        detector::lightAdc = raw > 4095 ? 4095 : raw;
        detector::loop();
    }
}

int main() {
    transmitter::setup();
    detector::setup();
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
    std::puts(vlc::lineName);
    std::puts("PASS: TX/RX loops, ADC noise, 1% offset, correction on/off, CRC drop, recovery, XOR");
}
