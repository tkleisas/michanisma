// Motion modulation: page mapping, source clamping and pan modulation.

#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

void clearSteps(mich::Engine& e) {
    for (int t = 0; t < mich::Engine::kTracks; ++t)
        for (int s = 0; s < mich::Engine::kSteps; ++s)
            if (e.stepActive(t, s)) e.toggleStep(t, s);
}

void setup(mich::Engine& e, float motion) {
    e.prepare(48000.0);
    clearSteps(e);
    e.setPatternLength(1);
    e.toggleStep(0, 0);
    e.setParam(0, mich::pid::Atk, 0.0f);
    e.setParam(0, mich::pid::Dec, 0.0f);
    e.setParam(0, mich::pid::Sus, 1.0f);
    e.setParam(0, mich::pid::Rel, 0.1f);
    e.setParam(0, mich::pid::Cut, 0.9f);
    e.setParam(0, mich::pid::Res, 0.0f);
    e.setParam(0, mich::pid::Pan, 0.5f);
    e.setParam(0, mich::pid::Level, 1.0f);
    e.setMasterVolume(1.0f);
    e.setModSlot(0, 0, 1, 4, 1.0f);  // ACC X -> PAN, +100%
    e.setMotionSource(1, motion);
    e.setPlaying(true);
}

float rms(const std::vector<float>& buf, bool right) {
    double sum = 0.0;
    for (size_t i = 0; i < buf.size(); i += 2) {
        const double v = buf[i + (right ? 1 : 0)];
        sum += v * v;
    }
    return float(std::sqrt(sum / double(buf.size() / 2)));
}

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

}  // namespace

int main() {
    {
        mich::Engine e;
        e.prepare(48000.0);
        e.setGridView(true);
        e.setPage(int(mich::Page::Mod));
        const int expected[8] = {mich::mpid::Slot, mich::mpid::Source,
                                 mich::mpid::Dest, mich::mpid::Amount,
                                 -1, -1, -1, -1};
        for (int i = 0; i < 8; ++i)
            if (e.pageSlotParam(i) != expected[i])
                return fail("MOD grid slot mapping");
        e.setMotionSource(1, 2.5f);
        if (std::fabs(e.motionSource(1) - 1.0f) > 0.001f)
            return fail("motion source clamp");
        e.setModSlot(0, 0, 9, 9, 2.0f);
        if (e.modSource(0, 0) != 6 || e.modDest(0, 0) != 5 ||
            std::fabs(e.modAmount(0, 0) - 1.0f) > 0.001f)
            return fail("mod slot clamp");
    }

    std::vector<float> rightBuf(size_t(6000) * 2);
    {
        auto e = std::make_unique<mich::Engine>();
        setup(*e, 1.0f);
        e->render(rightBuf.data(), 6000, 2);
        const float l = rms(rightBuf, false);
        const float r = rms(rightBuf, true);
        if (r < 0.001f) return fail("positive pan motion is silent");
        if (l > r * 0.05f) return fail("positive ACC X did not pan right");
        std::printf("ACC X +1: L %.4f R %.4f\n", double(l), double(r));
    }

    std::vector<float> leftBuf(size_t(6000) * 2);
    {
        auto e = std::make_unique<mich::Engine>();
        setup(*e, -1.0f);
        e->render(leftBuf.data(), 6000, 2);
        const float l = rms(leftBuf, false);
        const float r = rms(leftBuf, true);
        if (l < 0.001f) return fail("negative pan motion is silent");
        if (r > l * 0.05f) return fail("negative ACC X did not pan left");
        std::printf("ACC X -1: L %.4f R %.4f\n", double(l), double(r));
    }

    std::printf("OK: motion sources, grid mapping and pan modulation\n");
    return 0;
}
