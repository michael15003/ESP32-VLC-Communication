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
    simulate(52000);
    assert(rx.find("text=") == std::string::npos);
    simulate(4000);
    assert(rx.find("RX_PACKET=OK seq=0 len=3 crc=PASS order=FIRST") != std::string::npos);
    assert(rx.find("text=123\n") != std::string::npos);
    assert(!transmitter::busy && !transmitter::led);
    input = "B\n";
    simulate(48000, 7*10+8);
    assert(rx.find("RX_PACKET=CRC crc=FAIL") != std::string::npos);
    assert(rx.find("text=", rx.find("text=123")+1) == std::string::npos);
    input = "HELLO ESP32\r\n";
    simulate(98000);
    assert(rx.find("RX_PACKET=OK seq=2 len=11 crc=PASS order=GAP") != std::string::npos);
    assert(rx.find("text=HELLO ESP32\n") != std::string::npos);
    assert(rx.find("RX_ERR=") == std::string::npos);
    assert(!transmitter::busy && !transmitter::led);
    std::puts(vlc::lineName);
    std::puts("PASS: TX/RX loops, line mode, ADC noise, 1% clock offset, CRC rejection and recovery");
}
