// Send FX check: with delay/reverb sends up the output must gain tails,
// stay finite, and pass through the master limiter below full scale.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

double windowRms(const std::vector<float>& buf, int fromFrame, int frames) {
    double sum = 0.0;
    int n = 0;
    for (int i = 0; i < frames * 2; ++i) {
        const float v = buf[size_t(fromFrame * 2 + i)];
        sum += double(v) * double(v);
        ++n;
    }
    return n > 0 ? std::sqrt(sum / double(n)) : 0.0;
}

double difference(const std::vector<float>& a, const std::vector<float>& b) {
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); ++i) sum += std::fabs(a[i] - b[i]);
    return sum;
}

}  // namespace

int main() {
    constexpr int kFrames = 48000 * 2;
    std::vector<float> dry(size_t(kFrames) * 2);
    std::vector<float> wet(size_t(kFrames) * 2);

    {
        mich::Engine e;
        e.prepare(48000.0);
        for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
        e.setPlaying(true);
        e.render(dry.data(), kFrames, 2);
    }
    {
        mich::Engine e;
        e.prepare(48000.0);
        for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
        e.setParam(0, 60, 1.0f);   // delay send
        e.setParam(0, 61, 1.0f);   // reverb send
        e.setPlaying(true);
        e.render(wet.data(), kFrames, 2);
    }

    const double d = difference(dry, wet);
    const double tailDry = windowRms(dry, kFrames - 9600, 9600);
    const double tailWet = windowRms(wet, kFrames - 9600, 9600);
    double peak = 0.0;
    for (float v : wet) peak = std::max(peak, double(std::fabs(v)));

    std::printf("diff %.2f  tail dry %.6f  tail wet %.6f  peak %.3f\n", d,
                tailDry, tailWet, peak);

    if (!std::isfinite(d) || !std::isfinite(tailWet) || d < 5.0) {
        std::fprintf(stderr, "FAIL: sends did not change the output\n");
        return 1;
    }
    if (tailWet <= tailDry * 1.5) {
        std::fprintf(stderr, "FAIL: no delay/reverb tail\n");
        return 1;
    }
    if (peak > 0.999) {
        std::fprintf(stderr, "FAIL: master exceeded full scale\n");
        return 1;
    }
    std::printf("OK: delay/reverb tails present, limiter holds full scale\n");
    return 0;
}
