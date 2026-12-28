#include <protocol/Packet.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
using namespace vlc;

static uint32_t now = 0xffffd000u;
Result sendByte(Parser& parser, uint8_t byte) {
    now += byteMs;
    return parser.feed(byte, now);
}

void validPacket(Parser& parser, const Frame& frame) {
    for (unsigned i = 0; i < frame.size; ++i) {
        const auto result = sendByte(parser, frame.bytes[i]);
        assert(result == (i + 1 == frame.size ? Result::complete : Result::none));
    }
    assert(parser.len + unsigned(overhead) == frame.size);
    assert(parser.seq == frame.bytes[5]);
    assert(!std::memcmp(frame.bytes+7, parser.data, parser.len));
}

int main() {
    assert(crc8(reinterpret_cast<const uint8_t*>("123456789"), 9) == 0xF4);
    Frame frame;
    frame.options.fec = frame.options.useXor = false;
    uint8_t data[maxPayload] = {'A'};
    assert(!frame.encode(0, data, 0));
    assert(!frame.encode(0, data, maxPayload + 1));
    assert(!frame.encode(0, nullptr, 1));
    assert(frame.encode(0, data, 1));
    const uint8_t expected[] = {0x55,0x55,0xd3,0x91,0x24,0,1,0x41,0x43};
    assert(frame.size == sizeof expected && !std::memcmp(expected,frame.bytes,sizeof expected));
    Parser parser;
    validPacket(parser, frame); // 同時跨越 32 位元時鐘回捲
    for (unsigned cut = 1; cut < frame.size; ++cut) {
        for (unsigned i = 0; i < cut; ++i) assert(sendByte(parser, frame.bytes[i]) == Result::none);
        assert(parser.tick(now + interByteTimeout - 1) == Result::none);
        now += interByteTimeout;
        assert(parser.tick(now) == Result::timeout);
        assert(parser.tick(now+1) == Result::none);
        validPacket(parser, frame);
    }
    assert(sendByte(parser, 0) == Result::none);
    assert(sendByte(parser, preamble) == Result::none);
    assert(sendByte(parser, 0) == Result::badSync);
    for (unsigned bad : {2u,3u,4u,6u}) {
        for (unsigned i = 0; i < bad; ++i) sendByte(parser, frame.bytes[i]);
        auto result = sendByte(parser, 0);
        assert(result == (bad < 4 ? Result::badSync :
                          bad == 4 ? Result::badVersion : Result::badLength));
        validPacket(parser, frame);
    }
    for (unsigned i=0; i<6; ++i) sendByte(parser,frame.bytes[i]);
    assert(sendByte(parser,255) == Result::badLength);
    validPacket(parser,frame);
    for (unsigned i=0; i<7; ++i) sendByte(parser,frame.bytes[i]);
    now += packetGap;
    assert(sendByte(parser,preamble) == Result::timeout);
    for (unsigned i=1; i<frame.size; ++i)
        assert(sendByte(parser,frame.bytes[i]) == (i+1==frame.size ? Result::complete : Result::none));

    // 逐一翻轉每個位元，長度受損時可能直到逾時才判定失敗。
    for (unsigned bit = 0; bit < frame.size*8; ++bit) {
        for (unsigned i = 0; i < frame.size; ++i) {
            auto b = frame.bytes[i] ^ (bit/8 == i ? 1u<<(bit%8) : 0u);
            auto event = sendByte(parser, uint8_t(b));
            assert(event != Result::complete);
            if (i == frame.size-1 && bit >= 7*8) assert(event == Result::badCrc);
        }
        now += interByteTimeout;
        parser.tick(now);
        validPacket(parser, frame);
    }
    std::mt19937 rng(3521);
    for (unsigned n=0; n<1000; ++n) {
        for (auto& b : data) b = uint8_t(rng());
        if (n == 0) std::memcpy(data,expected,4);
        assert(frame.encode(uint8_t(n),data,n == 0 ? maxPayload : 1 + rng()%maxPayload));
        validPacket(parser,frame);
    }
    SequenceTracker tracker;
    assert(tracker.accept(254) == Order::first);
    assert(tracker.accept(255) == Order::next);
    assert(tracker.accept(0) == Order::next);
    assert(tracker.accept(0) == Order::repeat);
    assert(tracker.accept(2) == Order::gap);
    std::puts("PASS: CRC, 72 single-bit flips, truncation, timeout, sync, bounds, 1000 packets, sequence");
}
