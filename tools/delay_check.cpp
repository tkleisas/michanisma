// Ten-algorithm delay check. Each type must produce repeats/tails, stay
// finite at high feedback, and not collapse to the same rhythm/timbre.

#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

struct Stat {
    double tailRms = 0.0;
    double slope = 0.0;
    double zcr = 0.0;
    double peak = 0.0;
    bool finite = true;
};

Stat runDelay(int type, float feedback) {
    constexpr int kSr = 48000;
    constexpr int kPre = 4800;
    constexpr int kTotal = kSr * 2;
    std::vector<float> buf(size_t(kTotal) * 2);

    mich::Engine e;
    e.prepare(kSr);
    for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
    e.setParam(0, 60, 0.92f);  // delay send
    e.setParam(0, 61, 0.0f);   // no reverb send
    e.setParam(0, mich::kDlyBase + 0, float(type) / 9.0f);
    e.setParam(0, mich::kDlyBase + 1, 0.40f);  // time
    e.setParam(0, mich::kDlyBase + 2, feedback);
    e.setParam(0, mich::kDlyBase + 3, 0.68f);  // tone
    e.setParam(0, mich::kDlyBase + 4, 0.35f);  // mod
    e.setParam(0, mich::kDlyBase + 5, 0.92f);  // return
    e.setParam(0, mich::kRevBase + 5, 0.0f);   // no reverb return

    e.noteOn(0, 60, 120);
    e.render(buf.data(), kPre, 2);
    e.noteOff(0, 60);
    e.render(buf.data() + size_t(kPre) * 2, kTotal - kPre, 2);

    auto mono = [&](int i) {
        return 0.5f * (buf[size_t(i) * 2] + buf[size_t(i) * 2 + 1]);
    };

    Stat s;
    const int a = int(0.20 * kSr);
    const int b = int(1.55 * kSr);
    double sum = 0.0, slope = 0.0, prev = mono(a);
    int crossings = 0;
    for (int i = a; i < b; ++i) {
        const double x = mono(i);
        sum += x * x;
        slope += std::fabs(x - prev);
        if ((x >= 0.0) != (prev >= 0.0)) ++crossings;
        prev = x;
    }
    s.tailRms = std::sqrt(sum / double(b - a));
    s.slope = slope / double(b - a);
    s.zcr = double(crossings) / double(b - a);

    for (float v : buf) {
        if (!std::isfinite(v)) s.finite = false;
        s.peak = std::max(s.peak, double(std::fabs(v)));
    }
    return s;
}

}  // namespace

int main() {
    static const char* const kNames[10] = {
        "DIGITAL", "TAPE", "BBD", "PINGPONG", "MULTITAP",
        "REVERSE", "DIFFUSE", "PITCH", "DUB", "SYNC"};

    Stat stats[10];
    bool ok = true;
    for (int t = 0; t < 10; ++t) {
        stats[t] = runDelay(t, 0.58f);
        std::printf("%-9s tail %.6f slope %.6f zcr %.4f peak %.3f\n",
                    kNames[t], stats[t].tailRms, stats[t].slope,
                    stats[t].zcr, stats[t].peak);
        if (!stats[t].finite) {
            std::fprintf(stderr, "FAIL: %s produced non-finite output\n",
                         kNames[t]);
            ok = false;
        }
        if (stats[t].peak > 0.999) {
            std::fprintf(stderr, "FAIL: %s exceeded full scale\n", kNames[t]);
            ok = false;
        }
        if (stats[t].tailRms < 1.0e-4) {
            std::fprintf(stderr, "FAIL: %s has no audible repeats\n",
                         kNames[t]);
            ok = false;
        }
    }

    int distinctPairs = 0;
    for (int i = 0; i < 10; ++i) {
        for (int j = i + 1; j < 10; ++j) {
            const double e = std::fabs(stats[i].tailRms - stats[j].tailRms) /
                             std::max(1.0e-9, std::max(stats[i].tailRms,
                                                       stats[j].tailRms));
            const double z = std::fabs(stats[i].zcr - stats[j].zcr) /
                             std::max(1.0e-9, std::max(stats[i].zcr,
                                                       stats[j].zcr));
            if (e > 0.08 || z > 0.08) ++distinctPairs;
        }
    }
    std::printf("distinct pairs %d / 45\n", distinctPairs);
    if (distinctPairs < 28) {
        std::fprintf(stderr, "FAIL: delay algorithms are too similar\n");
        ok = false;
    }

    // Maximum feedback: every topology must stay bounded.
    for (int t = 0; t < 10; ++t) {
        const Stat s = runDelay(t, 1.0f);
        if (!s.finite || s.peak > 0.999) {
            std::fprintf(stderr, "FAIL: %s unstable at maximum feedback\n",
                         kNames[t]);
            ok = false;
        }
    }

    if (ok) std::printf("OK: ten delays render distinct, stable repeats\n");
    return ok ? 0 : 1;
}
