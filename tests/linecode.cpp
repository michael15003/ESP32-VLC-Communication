#include <encoding/LineCode.h>
#include <cassert>
#include <cstdio>
#include <random>

// 每次只送一個位元組。兩種模式使用相同取樣時間、雜訊與起始偏移。
template<class Decoder, bool manchester>
int countGood(int period) {
    std::mt19937 rng(412);
    int good = 0;
    for (int data = 0; data < 256; ++data) {
        vlc::Filter filter;
        Decoder rx;
        int complete = 0;
        bool valid = true;
        for (int t = -800 + data % 5; t < period * 10 + 300; t += 5) {
            bool on = false;
            if (t >= 0 && t < period * 10) {
                const int bit = vlc::symbol(data, t / period);
                on = manchester ? vlc::manchesterLevel(bit, t % period >= period/2) : bit;
            }
            const int adc = (on ? 3839 : 4095) + int(rng() % 81) - 40;
            const auto e = rx.feed(uint32_t(t - 2100), filter.push(adc > 4095 ? 4095 : adc));
            if (e == vlc::Event::complete) {
                ++complete;
                valid &= rx.value == data;
            } else if (e != vlc::Event::none && e != vlc::Event::sample) valid = false;
        }
        if (valid && complete == 1) ++good;
    }
    return good;
}

int main() {
    using namespace vlc;
    assert(manchesterLevel(0,0)==1 && manchesterLevel(0,1)==0);
    assert(manchesterLevel(1,0)==0 && manchesterLevel(1,1)==1);
    assert(decodePair(1,0)==0 && decodePair(0,1)==1);
    assert(decodePair(0,0)==-1 && decodePair(1,1)==-1);
    for (int period : {450,470,490,500,510,530,550}) {
        const int nrz = countGood<Receiver, false>(period);
        const int man = countGood<ManchesterReceiver, true>(period);
        std::printf("SIM period=%d ms NRZ=%d/256 Manchester=%d/256\n",period,nrz,man);
        if (period == 500) assert(nrz == 256);
        assert(man == 256);
    }
    ManchesterReceiver rx;
    for (int t = 0; t <= 900; t += 5) {
        const auto event = rx.feed(t, t >= 305);
        if (t == 900) assert(event == Event::badCode);
    }
    for (int t = 905; t <= 1300; t += 5) rx.feed(t, t >= 1250);
    assert(rx.feed(1350, 1) == Event::timeout);
    for (int t = 0; t < 11000; t += 5) {
        int level = 0;
        const int offset = t < 5500 ? t - 500 : t - 6000;
        if (offset >= 0) {
            int bit = symbol(0xA5, offset / 500);
            if (t < 5500 && offset >= 4500) bit = 1;
            level = manchesterLevel(bit, (offset/250)%2);
        }
        const auto e = rx.feed(t+1400, level);
        if (t == 5375) assert(e == Event::badStop);
        if (t == 10875) assert(e == Event::complete && rx.value == 0xA5);
    }
    std::puts("PASS: Manchester pairs, wraparound, missing edge, timeout, bad stop and recovery");
}
