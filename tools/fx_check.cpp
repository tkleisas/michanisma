// Insert FX check: the chorus must alter the dry signal and produce a
// stereo image from the mono voice.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

void isolate(mich::Engine& e) {
    for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
    e.setPlaying(true);
}

double difference(const std::vector<float>& a, const std::vector<float>& b) {
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); ++i) sum += std::fabs(a[i] - b[i]);
    return sum;
}

double stereoDifference(const std::vector<float>& buf) {
    double sum = 0.0;
    for (size_t i = 0; i + 1 < buf.size(); i += 2)
        sum += std::fabs(buf[i] - buf[i + 1]);
    return sum;
}

}  // namespace

int main() {
    constexpr int kFrames = 48000;
    std::vector<float> dry(size_t(kFrames) * 2);
    std::vector<float> wet(size_t(kFrames) * 2);

    {
        mich::Engine e;
        e.prepare(48000.0);
        isolate(e);
        e.render(dry.data(), kFrames, 2);
    }
    {
        mich::Engine e;
        e.prepare(48000.0);
        isolate(e);
        e.setParam(0, 54, 1.0f / 3.0f);  // TYPE = CHORUS (4 states)
        e.setParam(0, 58, 0.7f);         // MIX
        e.render(wet.data(), kFrames, 2);
    }

    const double d = difference(dry, wet);
    const double lr = stereoDifference(wet);
    std::printf("dry/wet diff %.2f  wet L/R diff %.2f\n", d, lr);

    if (!std::isfinite(d) || !std::isfinite(lr) || d < 1.0 || lr < 0.5) {
        std::fprintf(stderr, "FAIL: insert FX did not alter the signal\n");
        return 1;
    }
    std::printf("OK: chorus alters the dry signal and creates a stereo image\n");
    return 0;
}
