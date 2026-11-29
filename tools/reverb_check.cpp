// Ten-algorithm reverb check. Each type must produce a finite, audible
// tail with a distinct decay/brightness signature and no runaway.

#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

struct Stat {
    double tailRms = 0.0;
    double lateRms = 0.0;
    double zcr = 0.0;
    double slope = 0.0;
    double peak = 0.0;
    bool finite = true;
};

Stat runReverb(int type) {
    constexpr int kSr = 48000;
    constexpr int kPre = 4800;
    constexpr int kTotal = kSr * 2;
    std::vector<float> buf(size_t(kTotal) * 2);

    mich::Engine e;
    e.prepare(kSr);
    for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
    e.setParam(0, 60, 0.0f);   // delay send
    e.setParam(0, 61, 0.92f);  // reverb send
    e.setParam(0, mich::kRevBase + 0, float(type) / 9.0f);
    e.setParam(0, mich::kRevBase + 1, 0.62f);  // size
    e.setParam(0, mich::kRevBase + 2, 0.66f);  // decay
    e.setParam(0, mich::kRevBase + 3, 0.45f);  // damp
    e.setParam(0, mich::kRevBase + 4, 0.18f);  // predelay
    e.setParam(0, mich::kRevBase + 5, 0.92f);  // return
    e.setParam(0, mich::kDlyBase + 5, 0.0f);   // no delay return

    e.noteOn(0, 60, 120);
    e.render(buf.data(), kPre, 2);
    e.noteOff(0, 60);
    e.render(buf.data() + size_t(kPre) * 2, kTotal - kPre, 2);

    auto mono = [&](int i) {
        return 0.5f * (buf[size_t(i) * 2] + buf[size_t(i) * 2 + 1]);
    };

    Stat s;
    const int a = int(0.25 * kSr);
    const int b = int(1.25 * kSr);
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
    s.zcr = double(crossings) / double(b - a);
    s.slope = slope / double(b - a);

    const int c = int(1.3 * kSr);
    const int d = int(1.85 * kSr);
    double late = 0.0;
    for (int i = c; i < d; ++i) {
        const double x = mono(i);
        late += x * x;
    }
    s.lateRms = std::sqrt(late / double(d - c));

    for (float v : buf) {
        if (!std::isfinite(v)) s.finite = false;
        s.peak = std::max(s.peak, double(std::fabs(v)));
    }
    return s;
}

}  // namespace

int main() {
    static const char* const kNames[10] = {
        "ROOM", "HALL", "PLATE", "CHAMBER", "CATHEDRAL",
        "SPRING", "SHIMMER", "GATED", "REVERSE", "CLOUD"};

    Stat stats[10];
    bool ok = true;
    for (int t = 0; t < 10; ++t) {
        stats[t] = runReverb(t);
        std::printf("%-10s tail %.6f late %.6f zcr %.4f slope %.6f peak %.3f\n",
                    kNames[t], stats[t].tailRms, stats[t].lateRms,
                    stats[t].zcr, stats[t].slope, stats[t].peak);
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
            std::fprintf(stderr, "FAIL: %s has no audible tail\n", kNames[t]);
            ok = false;
        }
    }

    // The algorithms should not collapse to the same tail. Count pairs
    // whose energy or brightness differ meaningfully.
    int distinctPairs = 0;
    for (int i = 0; i < 10; ++i) {
        for (int j = i + 1; j < 10; ++j) {
            const double rmsA = stats[i].tailRms, rmsB = stats[j].tailRms;
            const double e = std::fabs(rmsA - rmsB) /
                             std::max(1.0e-9, std::max(rmsA, rmsB));
            const double z = std::fabs(stats[i].zcr - stats[j].zcr) /
                             std::max(1.0e-9, std::max(stats[i].zcr,
                                                       stats[j].zcr));
            if (e > 0.08 || z > 0.08) ++distinctPairs;
        }
    }
    std::printf("distinct pairs %d / 45\n", distinctPairs);
    if (distinctPairs < 30) {
        std::fprintf(stderr, "FAIL: reverb algorithms are too similar\n");
        ok = false;
    }

    if (ok) std::printf("OK: ten reverbs render distinct, stable tails\n");
    return ok ? 0 : 1;
}
