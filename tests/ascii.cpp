#include <protocol/Ascii.h>
#include <cassert>
#include <random>
#include <string>
#include <cstdio>
using namespace vlc;

// 以發射端時間建立訊號，接收器只取得本地時間與 ADC。
void simulate(const std::string& input, int period, int offset, int noise) {
    std::mt19937 generator(781);
    std::uniform_int_distribution<int> error(-noise, noise);
    Filter filter;
    Receiver rx;
    std::string result;
    int end = int(input.size()) * period * 10;
    for (int t = -400 + offset; t < end + 300; t += 5) {
        int n = t / period;
        bool bit = t >= 0 && t < end && symbol(uint8_t(input[n / 10]), n % 10);
        int adc = (bit ? 3839 : 4095) + error(generator);
        Event e = rx.feed(uint32_t(t + 170), filter.push(adc > 4095 ? 4095 : adc));
        if (e == Event::complete) result += char(rx.value);
        else assert(e == Event::none || e == Event::sample);
    }
    assert(result == input);
}

int main() {
    std::string bytes;
    for (int x = 0; x < 256; ++x) {
        bytes += char(x);
        assert(symbol(x, 0) == 1 && symbol(x, 9) == 0);
        for (unsigned k = 1; k <= 8; ++k)
            assert(symbol(x, k) == ((x >> (8-k)) & 1));
    }
    for (int i = 0; i < 10; ++i) assert(symbol('A', i) == "1010000010"[i]-'0');
    Filter f;
    int expected[] = {-1,1,1,0,0};
    int step = 0;
    for (int x : {3900, 3899, 4000, 4001, 3900}) {
        for (int n = 0; n < 20; ++n) f.push(x);
        assert(f.bit == expected[step++]);
    }
    Receiver r;
    r.feed(0, 0);
    r.feed(40, 1);
    assert(r.feed(290, 1) == Event::none);
    r.feed(300, 0);
    r.feed(500, 1);
    assert(r.feed(750, 0) == Event::falseStart);
    r.feed(950, 1);
    assert(r.feed(1500, 1) == Event::timeout);
    r.feed(1550, 0);
    r.feed(1750, 1);
    for (int i = 0; i < 9; ++i) assert(r.feed(2000 + 500*i, 1) == Event::sample);
    assert(r.feed(6500, 1) == Event::badStop);
    r.feed(6700, 0);
    r.feed(6900, 1);
    for (int i = 0; i < 10; ++i)
        assert(r.feed(7150 + 500*i, symbol('Z',i)) == (i == 9 ? Event::complete : Event::sample));
    assert(r.value == 'Z');
    std::puts("PASS: framing, hysteresis, false start, timeout, stop error, resync");
    simulate(bytes, 500, 0, 0);
    simulate("HELLO ESP32", 500, 2, 0);
    std::mt19937 gen(42);
    std::string data;
    for (int i = 0; i < 256; ++i) data += char(gen() & 255);
    for (int period : {490, 500, 510})
        for (int phase = 0; phase < 5; ++phase) simulate(data, period, phase, 40);
    std::puts("PASS: all 256 bytes, HELLO ESP32, 15 noise/drift simulations");
}
