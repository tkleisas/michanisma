// Type switching must be click-free and stable: cycle every reverb and
// delay algorithm while a note is ringing and check the output stays finite.

#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

int main() {
    constexpr int kSr = 48000;
    constexpr int kBlock = 2400;  // 50 ms

    mich::Engine e;
    e.prepare(kSr);
    for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
    e.setParam(0, 60, 0.8f);   // delay send
    e.setParam(0, 61, 0.8f);   // reverb send
    e.setParam(0, mich::kDlyBase + 5, 0.8f);
    e.setParam(0, mich::kRevBase + 5, 0.8f);

    e.noteOn(0, 60, 120);

    std::vector<float> buf(size_t(kBlock) * 2);
    double peak = 0.0;
    bool finite = true;
    for (int i = 0; i < 40; ++i) {
        e.setParam(0, mich::kRevBase + 0, float(i % 10) / 9.0f);
        e.setParam(0, mich::kDlyBase + 0, float((i * 3) % 10) / 9.0f);
        e.render(buf.data(), kBlock, 2);
        for (float v : buf) {
            if (!std::isfinite(v)) finite = false;
            peak = std::max(peak, double(std::fabs(v)));
        }
    }
    e.noteOff(0, 60);
    for (int i = 0; i < 20; ++i) {
        e.render(buf.data(), kBlock, 2);
        for (float v : buf) {
            if (!std::isfinite(v)) finite = false;
            peak = std::max(peak, double(std::fabs(v)));
        }
    }

    std::printf("switch run peak %.3f\n", peak);
    if (!finite) {
        std::fprintf(stderr, "FAIL: type switching produced non-finite output\n");
        return 1;
    }
    if (peak > 0.999) {
        std::fprintf(stderr, "FAIL: type switching exceeded full scale\n");
        return 1;
    }
    // The fade-out must actually reach zero and commit the pending type.
    {
        mich::dsp::Reverb r;
        r.prepare(kSr);
        std::vector<float> in(size_t(kBlock), 0.0f);
        std::vector<float> outL(size_t(kBlock), 0.0f);
        std::vector<float> outR(size_t(kBlock), 0.0f);
        in[0] = 1.0f;
        mich::dsp::ReverbParams p;
        p.type = 0;
        r.process(outL.data(), outR.data(), in.data(), in.data(), kBlock, p);
        p.type = 9;
        for (int i = 0; i < 3; ++i)
            r.process(outL.data(), outR.data(), in.data(), in.data(), kBlock, p);
        if (r.type() != 9) {
            std::fprintf(stderr, "FAIL: reverb did not commit type 9\n");
            return 1;
        }
    }
    {
        mich::dsp::Delay d;
        d.prepare(kSr);
        std::vector<float> in(size_t(kBlock), 0.0f);
        std::vector<float> outL(size_t(kBlock), 0.0f);
        std::vector<float> outR(size_t(kBlock), 0.0f);
        in[0] = 1.0f;
        mich::dsp::DelayParams p;
        p.type = 0;
        d.process(outL.data(), outR.data(), in.data(), in.data(), kBlock, p);
        p.type = 9;
        for (int i = 0; i < 3; ++i)
            d.process(outL.data(), outR.data(), in.data(), in.data(), kBlock, p);
        if (d.type() != 9) {
            std::fprintf(stderr, "FAIL: delay did not commit type 9\n");
            return 1;
        }
    }

    std::printf("OK: all reverb/delay type switches stay finite\n");
    return 0;
}
