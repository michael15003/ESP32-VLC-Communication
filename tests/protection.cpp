#include <protocol/Packet.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>

using namespace vlc;
static uint32_t now = 0xffffb000u;
static Result send(Parser& rx, const Frame& tx) {
    Result last = Result::none;
    for (unsigned i = 0; i < tx.size; ++i) {
        assert(last == Result::none);
        now += byteMs;
        last = rx.feed(tx.bytes[i], now);
    }
    return last;
}

int main() {
    for (unsigned value = 0; value < 16; ++value) {
        unsigned corrected = 0;
        const auto code = hammingEncode(value);
        assert(code < 128 && hammingDecode(code, corrected) == value && corrected == 0);
        for (unsigned bit = 0; bit < 7; ++bit) {
            corrected = 0;
            assert(hammingDecode(code ^ (1 << bit), corrected) == value && corrected == 1);
        }
    }
    Frame tx;
    Parser rx;
    uint8_t payload[maxPayload] = {'A'};
    const uint8_t vector[] = {0x55,0x55,0xd3,0x91,0x27,0,1,0x4b,0x66,0x7f,0x07};
    assert(tx.encode(0,payload,1) && tx.size == sizeof(vector));
    assert(!std::memcmp(tx.bytes, vector, sizeof(vector)));
    assert(send(rx,tx) == Result::complete && !rx.corrected && rx.data[0]=='A');
    for (unsigned cut = 1; cut < tx.size; ++cut) {
        for (unsigned i=0; i<cut; ++i) {
            now += byteMs;
            assert(rx.feed(tx.bytes[i], now) == Result::none);
        }
        now += interByteTimeout;
        assert(rx.tick(now) == Result::timeout);
        assert(send(rx,tx) == Result::complete && !rx.corrected);
    }
    tx.bytes[7] ^= 0x14;
    assert(send(rx,tx) == Result::badCrc && rx.corrected == 1);
    tx.bytes[7] = 0x80;
    for (unsigned i = 0; i < 8; ++i) {
        now += byteMs;
        assert(rx.feed(tx.bytes[i],now) == (i == 7 ? Result::badPadding : Result::none));
    }
    std::mt19937 random(5007);
    for (int i=0; i<1000; ++i) {
        for (auto& b : payload) b = uint8_t(random());
        tx.options.fec = (i & 1) != 0;
        tx.options.useXor = (i & 2) != 0;
        const unsigned n = 1 + random() % maxPayload;
        assert(tx.encode(uint8_t(i),payload,n));
        assert(tx.size == 7 + (n+1)*(tx.options.fec ? 2 : 1));
        assert(send(rx,tx) == Result::complete && rx.corrected == 0);
        assert(rx.seq == uint8_t(i) && rx.len == n && !std::memcmp(rx.data,payload,n));
    }
    tx.options = Options();
    assert(tx.encode(9,payload,maxPayload) && tx.size == sizeof(tx.bytes));
    for (unsigned i=7; i<tx.size; ++i) {
        for (unsigned b=0; b<7; ++b) {
            tx.bytes[i] ^= 1u << b;
            assert(send(rx,tx) == Result::complete && rx.corrected == 1);
            assert(!std::memcmp(rx.data,payload,maxPayload));
            tx.bytes[i] ^= 1u << b;
        }
    }
    // 每個碼字各出現一個錯位，包括 CRC 兩個碼字。
    for (unsigned i=7; i<tx.size; ++i) tx.bytes[i] ^= 1u << (i%7);
    assert(send(rx,tx) == Result::complete && rx.corrected == 66);
    assert(!std::memcmp(rx.data,payload,maxPayload));
    std::puts("PASS: 112 Hamming faults, protected vector, truncation, CRC, 1000 packets, 462 faults, 66 corrections");
}
