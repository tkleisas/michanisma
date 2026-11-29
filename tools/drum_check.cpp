// Headless check for the DRUM machine: an isolated kick must be audible
// and finite, and switching the type must change the rendered audio.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

double windowRms(const std::vector<float>& buf, int fromSample, int samples) {
    double sum = 0.0;
    int n = 0;
    for (int i = 0; i < samples * 2; ++i) {
        sum += double(buf[size_t(fromSample * 2 + i)]) *
               double(buf[size_t(fromSample * 2 + i)]);
        ++n;
    }
    return n > 0 ? std::sqrt(sum / double(n)) : 0.0;
}

}  // namespace

int main() {
    constexpr int kFrames = 48000;
    std::vector<float> kick(size_t(kFrames) * 2);
    std::vector<float> snare(size_t(kFrames) * 2);

    {
        mich::Engine e;
        e.prepare(48000.0);
        for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
        e.setMachine(0, mich::Machine::Drum);
        e.setPlaying(true);
        e.render(kick.data(), kFrames, 2);
    }
    {
        mich::Engine e;
        e.prepare(48000.0);
        for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
        e.setMachine(0, mich::Machine::Drum);
        e.setParam(0, 0, 0.2f);  // TYPE = SNARE
        e.setPlaying(true);
        e.render(snare.data(), kFrames, 2);
    }

    const double rk = windowRms(kick, 0, 4800);
    const double rs = windowRms(snare, 0, 4800);
    std::printf("kick rms %.5f  snare rms %.5f\n", rk, rs);

    if (!std::isfinite(rk) || !std::isfinite(rs) || rk < 0.005 || rs < 0.005) {
        std::fprintf(stderr, "FAIL: drum machine did not render\n");
        return 1;
    }
    double diff = 0.0;
    for (size_t i = 0; i < kick.size(); ++i) diff += std::fabs(kick[i] - snare[i]);
    if (diff < 1.0) {
        std::fprintf(stderr, "FAIL: type change did not alter the audio\n");
        return 1;
    }
    std::printf("OK: drum voice renders and type changes the audio\n");
    return 0;
}
