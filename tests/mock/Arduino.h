#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

// 只在主機測試時取代 Arduino 介面，兩份程式各自擁有序列埠與計時器。
struct MockPort {
    std::string input, output;
    void begin(int) {}
    int availableForWrite() { return 128; }
    int available() { return int(input.size()); }
    int read() {
        int c = uint8_t(input.front());
        input.erase(0, 1);
        return c;
    }
    void println(const char* msg) { output += std::string(msg) + "\n"; }
    template<typename... Args>
    void printf(const char* fmt, Args... args) {
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer), fmt, args...);
        output += buffer;
    }
};

constexpr int HIGH = 1, LOW = 0, INPUT = 0, OUTPUT = 1;
inline void delay(unsigned) {}
inline void pinMode(int, int) {}
inline void analogReadResolution(int) {}

#define VLC_HOST 1
using HardwareSerial = MockPort;
#include "RtosMock.h"
