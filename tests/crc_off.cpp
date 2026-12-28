#include <protocol/Packet.h>
#include <cassert>
#include <cstdio>
using namespace vlc;

int main() {
    static_assert(!enableCrc, "本測試需停用 CRC");
    Frame tx;
    Parser rx;
    const uint8_t data[] = {0, 0xFF, 0x55};
    uint32_t now = 0;
    for (unsigned mode = 0; mode < 4; ++mode) {
        tx.options.fec = mode & 1;
        tx.options.useXor = mode & 2;
        assert(tx.encode(0, data, sizeof(data)));
        assert(tx.size == (tx.options.fec ? 13 : 10));
        for (unsigned i = 0; i < tx.size; ++i) {
            now += byteMs;
            assert(rx.feed(tx.bytes[i], now) == (i+1 == tx.size ? Result::complete : Result::none));
        }
        for (unsigned i = 0; i < sizeof(data); ++i) assert(rx.data[i] == data[i]);
    }
    std::puts("PASS: CRC-off control, XOR and FEC combinations");
}
