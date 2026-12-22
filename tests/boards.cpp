#include <Arduino.h>
#include <protocol/Ascii.h>
#include <cassert>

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

int main() {
    transmitter::setup();
    detector::setup();
    transmitter::Serial.input = "A\r\nHELLO ESP32\n";
    for (uint32_t t = 0; t < 62000; ++t) {
        transmitter::clockMs = t;
        transmitter::loop();
        detector::clockMs = 7331 + t * 101 / 100;
        detector::lightAdc = transmitter::led ? 3839 : 4095;
        detector::loop();
    }
    const auto& log = detector::Serial.output;
    assert(log.find("RX_ERR=") == std::string::npos);
    assert(log.find("RX_OK=0x41 ") != std::string::npos);
    assert(log.find("text=AHELLO ESP32\n") != std::string::npos);
    assert(!transmitter::busy && !transmitter::led);
    transmitter::Serial.input.assign(150, 'x');
    for (int n=0; n<12; ++n) {
        transmitter::clockMs++;
        transmitter::loop();
    }
    assert(transmitter::Serial.output.find("DROP=") != std::string::npos);
    std::puts("PASS: two firmware loops, input, optical model, clock offset, queue limit");
}
