#include <Arduino.h>
#include <protocol/Packet.h>
#include <encoding/LineCode.h>
#include <runtime/Runtime.h>
#include <signal/Adaptive.h>
#include <random>
#include <cassert>

namespace rx {
MockPort Serial;
uint32_t clockMs = 1000;
unsigned readIndex = 0;
int values[4];
uint32_t millis() { return clockMs; }
uint32_t micros() { return clockMs * 1000; }
int analogRead(int pin) {
    assert(pin == 34 && readIndex < 4);
    return values[readIndex++];
}
#include "../VLC_RX/src/main.cpp"
}

// 比較同一串轉換值上的平均、累加、遲滯及投票。所有資料均為合成。
void primitives() {
    // 確認兩個前導字元都參與估計，低對比字元不可鎖定。
    vlc::AdaptiveFilter training;
    for (unsigned round=0; round<2; ++round) {
        for (unsigned i=0; i<10; ++i) {
            for (unsigned n=0; n<20; ++n) training.push((i%2 ? 3300 : 3000)+round*20);
            training.center(i, i%2==0);
        }
        assert(training.preambleByte(round==1));
        assert(training.locked==(round==1));
    }
    assert(training.on==3010 && training.off==3310);
    assert(training.low==3130 && training.high==3190);
    training.release();
    assert(!training.locked);
    for (unsigned round=0; round<2; ++round) {
        for (unsigned i=0; i<10; ++i) {
            for (unsigned n=0; n<20; ++n) training.push(i%2 ? 4095 : 4045);
            training.center(i, i%2==0);
        }
        assert(training.preambleByte(round==1)==(round==0));
    }
    assert(!training.locked);
    vlc::AdaptiveFilter f;
    std::mt19937 rng(404);
    unsigned singleError = 0, burstError = 0;
    uint16_t window[20] = {};
    for (unsigned i=0; i<2000; ++i) {
        unsigned total = 0;
        for (int k=0; k<4; ++k) {
            const int noise = int(rng()%201)-100;
            if (!k) singleError += unsigned(std::abs(noise));
            total += 3000 + noise;
        }
        const auto sample = vlc::burstMean(total);
        burstError += unsigned(std::abs(int(sample)-3000));
        f.push(sample);
        window[i%20] = sample;
        unsigned fullSum = 0;
        for (auto x : window) fullSum += x;
        assert(fullSum == f.sum);
    }
    assert(burstError < singleError);
    vlc::Majority vote;
    assert(vote.push(1)==0 && vote.push(1)==0 && vote.push(1)==1);
    assert(vote.push(0)==1 && vote.push(0)==1 && vote.push(0)==0);
    vlc::Filter hysteresis;
    int prev = 0, flips = 0, stable = 0;
    for (unsigned i=0; i<400; ++i) {
        const int x = i<20 ? 4095 : (i/20)%2 ? 3920 : 3980;
        const int h = hysteresis.push(x);
        if (i<19) continue;
        const int mid = hysteresis.sum < 3950u*20;
        if (mid != prev) ++flips;
        prev = mid;
        if (h != 0) ++stable;
    }
    assert(flips > 0 && stable==0);
    // 比較固定門檻與自適應前端的第一次亮態延遲。
    vlc::AdaptiveFilter adaptive;
    vlc::Filter fixed;
    int ta=-1, tf=-1;
    for (int i=-200; i<50; ++i) {
        const int x=i<0 ? 4095 : 3839;
        if (adaptive.push(x)==1 && ta<0) ta=i*5;
        if (fixed.push(x)==1 && tf<0) tf=i*5;
    }
    assert(ta>=0 && ta<125 && tf>=0 && tf<125);
    std::printf("SIM average_matches=2000 single_mae=%.3f burst_mae=%.3f mid_flips=%d hyst_flips=%d fixed_ms=%d adaptive_ms=%d\n",
                singleError/2000.,burstError/2000.,flips,stable,tf,ta);
}

struct Case {
    const char* name;
    int off, on, noise, drift;
    bool adaptive, fixed;
};

void exercise(const Case& c, uint8_t seq) {
    const uint8_t data[] = {uint8_t('K'+seq)};
    vlc::Frame frame;
    assert(frame.encode(seq, data, 1));
    std::mt19937 rng(2027+seq);
    auto& output=rx::Serial.output;
    output.clear();
    // 各回合之間保留暗態，接收端不知道發送起點、光強、序號及內容。
    for (int t=-3000; t<57000; t+=5) {
        const unsigned slot=t<0 ? 9999u : unsigned(t)/250;
        const unsigned index=slot/20;
        const int led=index<frame.size ? vlc::manchesterLevel(
            vlc::symbol(frame.bytes[index], (slot/2)%10),slot%2) : 0;
        for (auto& x:rx::values) {
            const int noise=int(rng()%(2*c.noise+1))-c.noise;
            const int v=(led ? c.on : c.off)+noise+c.drift*t/55000;
            x=v>4095 ? 4095 : v<0 ? 0 : v;
        }
        rx::readIndex=0;
        rx::captureSample(1);
        assert(rx::readIndex==(VLC_ADAPTIVE ? 4u : 1u));
        rx::Sample s;
        assert(xQueueReceive(rx::samples,&s,0));
        rx::decodeSample(s);
        while (rx::rt.writeOne(0)) {}
        rx::clockMs+=5;
    }
    const auto pos=output.find("RX_PACKET=OK");
    const bool received=pos!=std::string::npos;
    std::printf("SIM %s %s accepted=%d off=%d on=%d noise=%d drift=%d\n",
                VLC_ADAPTIVE ? "adaptive" : "fixed",c.name,int(received),c.off,c.on,c.noise,c.drift);
    std::fflush(stdout);
    assert(received==(VLC_ADAPTIVE ? c.adaptive : c.fixed));
    if (VLC_ADAPTIVE && (std::string(c.name)=="weak" || c.off==c.on))
        assert(output.find("RX_CAL=LOCK")==std::string::npos);
    if (received) {
        assert(output.find("RX_PACKET=OK",pos+1)==std::string::npos);
        assert(output.find("crc=PASS",pos)!=std::string::npos);
        assert(output.find(std::string("text=")+char(data[0])+"\n",pos)!=std::string::npos);
        if (VLC_ADAPTIVE) {
            const auto lock = output.find("RX_CAL=LOCK");
            assert(lock < pos && output.find("RX_CAL=LOCK",lock+1)==std::string::npos);
        }
    }
    if (VLC_ADAPTIVE && std::string(c.name)=="weak") assert(output.find("RX_CAL=WEAK")!=std::string::npos);
}

int main() {
    primitives();
    rx::setup();
    const Case cases[] = {
        {"nominal",4095,3839,40,0,true,true},
        {"ambient",3200,2820,50,0,true,false},
        {"distance",4095,3950,25,0,true,false},
        {"drift",2900,2500,65,180,true,false},
        {"noise",4095,3760,200,0,true,true},
        {"weak",4095,4035,6,0,false,false},
        {"rail_high",4095,4095,0,0,false,false},
        {"rail_low",0,0,0,0,false,false},
        {"recover",4095,3800,25,0,true,true}
    };
    uint8_t seq=0;
    for (auto& c:cases) exercise(c,seq++);
}
