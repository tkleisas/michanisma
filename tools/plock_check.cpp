// Verifies that a p-lock reaches the audio path, not just the display.
// Isolate track 1, lock the cutoff low on step 5, and compare the energy
// of that step with the un-locked render.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

double windowRms(const std::vector<float>& buf, int from, int to) {
    double sum = 0.0;
    int n = 0;
    for (int i = from; i < to; ++i) {
        sum += double(buf[size_t(i)]) * double(buf[size_t(i)]);
        ++n;
    }
    return n > 0 ? std::sqrt(sum / double(n)) : 0.0;
}

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

void isolateFirstTrack(mich::Engine& e) {
    for (int t = 1; t < mich::Engine::kTracks; ++t) e.clearTrack(t);
    e.setTrack(0);
}

}  // namespace

int main() {
    constexpr int kFrames = 48000;
    std::vector<float> base(size_t(kFrames) * 2);
    std::vector<float> locked(size_t(kFrames) * 2);

    auto a = std::make_unique<mich::Engine>();
    a->prepare(48000.0);
    isolateFirstTrack(*a);
    a->setPlaying(true);
    a->render(base.data(), kFrames, 2);

    auto b = std::make_unique<mich::Engine>();
    b->prepare(48000.0);
    isolateFirstTrack(*b);
    b->setPage(1);  // FLT
    b->setRow(0);   // CUT
    b->setLockStep(4);
    b->jog(-100);   // lock cutoff to the bottom
    b->setLockStep(-1);
    b->setPlaying(true);
    b->render(locked.data(), kFrames, 2);

    // Step 5 (index 4) starts at 4 * 6000 samples at 120 BPM.
    const int from = 4 * 6000 * 2;
    const int to = from + 4800 * 2;
    const double ra = windowRms(base, from, to);
    const double rb = windowRms(locked, from, to);

    std::printf("step energy: base %.5f  locked %.5f  ratio %.3f\n", ra, rb,
                ra > 0 ? rb / ra : 0.0);

    if (!std::isfinite(ra) || !std::isfinite(rb)) {
        std::fprintf(stderr, "FAIL: non-finite audio\n");
        return 1;
    }
    if (rb >= ra * 0.8) {
        std::fprintf(stderr, "FAIL: p-lock did not reduce the step energy\n");
        return 1;
    }
    // REC + a parameter change writes a p-lock at the current playhead;
    // the display follows the playhead lock while transport is running.
    {
        auto e = std::make_unique<mich::Engine>();
        e->prepare(48000.0);
        e->setPatternLength(1);
        e->setRecording(true);
        e->setPlaying(true);
        float one[2] = {};
        e->render(one, 1, 2);
        e->setParam(0, mich::pid::Cut, 0.20f);
        const int head = e->playhead();
        if (!e->stepLocked(0, head, mich::pid::Cut))
            return fail("REC parameter edit did not create a p-lock");
        if (std::fabs(e->paramValue(0, head, mich::pid::Cut) - 0.20f) >
            0.001f)
            return fail("recorded p-lock value");
        if (std::fabs(e->param(0, mich::pid::Cut) - 0.20f) < 0.001f)
            return fail("recorded p-lock changed the base value");
        char text[24];
        const std::string shown = e->uiText(0, mich::pid::Cut, text,
                                            sizeof(text));
        if (shown != "25")
            return fail("UI did not show the playhead p-lock value");
        e->setRecording(false);
        e->setParam(0, mich::pid::Cut, 0.30f);
        if (std::fabs(e->param(0, mich::pid::Cut) - 0.30f) > 0.001f)
            return fail("non-REC parameter edit did not change the base");
    }

    std::printf("OK: p-lock reached the audio path; REC and UI display\n");
    return 0;
}
