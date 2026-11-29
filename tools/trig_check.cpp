// Per-step trigger controls: grid mapping, probability gate and ratchet
// retriggers. Renders exactly one 120 BPM step so the timing is explicit.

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

void setup(mich::Engine& e, int probability, int ratchet) {
    e.prepare(48000.0);
    clearSteps(e);
    e.setPatternLength(1);
    e.setMachine(0, mich::Machine::Boreas);
    e.toggleStep(0, 0);
    e.setParam(0, mich::pid::Atk, 0.0f);
    e.setParam(0, mich::pid::Dec, 0.0f);
    e.setParam(0, mich::pid::Sus, 0.0f);
    e.setParam(0, mich::pid::Rel, 0.0f);
    e.setParam(0, mich::pid::Cut, 1.0f);
    e.setParam(0, mich::pid::Res, 0.0f);
    e.setParam(0, mich::pid::Level, 1.0f);
    e.setMasterVolume(1.0f);
    e.setStepProbability(0, 0, probability);
    e.setStepRatchet(0, 0, ratchet);
    e.setPlaying(true);
}

float peak(const std::vector<float>& buf) {
    float p = 0.0f;
    for (float x : buf) p = std::max(p, std::fabs(x));
    return p;
}

float rms(const std::vector<float>& buf, int from, int to) {
    double sum = 0.0;
    int n = 0;
    for (int i = from; i < to; ++i) {
        const int si = i * 2;
        if (si + 1 >= int(buf.size())) break;
        const float v = 0.5f * (buf[size_t(si)] + buf[size_t(si + 1)]);
        sum += double(v) * double(v);
        ++n;
    }
    return n ? float(std::sqrt(sum / double(n))) : 0.0f;
}

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

}  // namespace

int main() {
    // The trigger page is a 2x4 visual grid backed by four synthetic
    // parameters; the secondary row carries the pattern swing control.
    {
        mich::Engine e;
        e.prepare(48000.0);
        e.setGridView(true);
        e.setPage(int(mich::Page::Trig));
        const int expected[8] = {mich::tpid::Step, mich::tpid::Prob,
                                 mich::tpid::Ratch, mich::tpid::Vel,
                                 mich::tpid::Swing, -1, -1, -1};
        for (int i = 0; i < 8; ++i)
            if (e.pageSlotParam(i) != expected[i])
                return fail("TRIG grid slot mapping");

        e.setPatternLength(48);
        e.setSelectedStep(17);
        if (e.selectedStep() != 17 || e.stepPage() != 1)
            return fail("step selection/page sync");
        e.setStepPage(0);
        if (e.selectedStep() != 0 || e.stepPage() != 0)
            return fail("page selection sync");

        e.setStepProbability(0, 0, 37);
        e.setStepRatchet(0, 0, 3);
        if (e.stepProbability(0, 0) != 37 || e.stepRatchet(0, 0) != 3)
            return fail("probability/ratchet storage");

        char text[24];
        e.setRow(1);
        if (std::string(e.uiText(0, mich::tpid::Prob, text, sizeof(text))) !=
            "37%")
            return fail("probability text");
        e.setRow(2);
        if (std::string(e.uiText(0, mich::tpid::Ratch, text, sizeof(text))) !=
            "3X")
            return fail("ratchet text");
    }

    // Probability 0 must silence the step. A second engine at 100% must
    // produce audio, so the test is not just a silent-engine check.
    {
        auto e = std::make_unique<mich::Engine>();
        setup(*e, 0, 1);
        std::vector<float> buf(size_t(6000) * 2);
        e->render(buf.data(), 6000, 2);
        if (peak(buf) > 1e-6f) return fail("0% probability still triggered");
    }
    {
        auto e = std::make_unique<mich::Engine>();
        setup(*e, 100, 1);
        std::vector<float> buf(size_t(6000) * 2);
        e->render(buf.data(), 6000, 2);
        if (peak(buf) < 0.001f) return fail("100% probability produced silence");
    }

    // A four-way ratchet must re-excite the voice in all four quarters of
    // the step; the plain step only has energy at the start.
    {
        auto plain = std::make_unique<mich::Engine>();
        setup(*plain, 100, 1);
        std::vector<float> plainBuf(size_t(6000) * 2);
        plain->render(plainBuf.data(), 6000, 2);
        const float p0 = rms(plainBuf, 0, 1500);
        const float p3 = rms(plainBuf, 4500, 6000);
        if (p0 < 0.001f) return fail("plain step silent");
        if (p3 >= p0 * 0.20f) return fail("plain step should decay before Q4");

        auto ratcheted = std::make_unique<mich::Engine>();
        setup(*ratcheted, 100, 4);
        std::vector<float> buf(size_t(6000) * 2);
        ratcheted->render(buf.data(), 6000, 2);
        const float q[4] = {rms(buf, 0, 1500), rms(buf, 1500, 3000),
                            rms(buf, 3000, 4500), rms(buf, 4500, 6000)};
        for (int i = 0; i < 4; ++i)
            if (q[i] < 0.001f)
                return fail("ratchet quarter is silent");
        std::printf("plain Q1 %.4f Q4 %.4f / ratchet Q1 %.4f Q2 %.4f "
                    "Q3 %.4f Q4 %.4f\n",
                    double(p0), double(p3), double(q[0]), double(q[1]),
                    double(q[2]), double(q[3]));
    }

    std::printf("OK: trigger page, probability gate, 4x ratchet\n");
    return 0;
}
