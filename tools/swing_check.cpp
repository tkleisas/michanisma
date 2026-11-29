// Pattern swing: 50% is straight, 75% gives a long first step and short
// second step. Also checks the TRG swing cell and project round-trip.

#include "mich/engine.hpp"

#include <cstdio>
#include <memory>
#include <vector>

namespace {

void pump(mich::Engine& e, int frames) {
    std::vector<float> buf(size_t(frames) * 2);
    e.render(buf.data(), frames, 2);
}

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

}  // namespace

int main() {
    {
        auto e = std::make_unique<mich::Engine>();
        e->prepare(48000.0);
        e->setTempo(120.0f);
        e->setPatternLength(2);
        e->toggleStep(0, 1);
        e->setGridView(true);
        e->setPage(int(mich::Page::Trig));
        if (e->pageSlotParam(4) != mich::tpid::Swing)
            return fail("TRG swing slot mapping");
        e->setSwing(0.75f);
        char text[16];
        if (std::string(e->uiText(0, mich::tpid::Swing, text, sizeof(text))) !=
            "75%")
            return fail("swing text");
        e->setPlaying(true);
        pump(*e, 9000);
        if (e->playhead() != 0) return fail("first swing step is not long");
        pump(*e, 1);
        if (e->playhead() != 1) return fail("second swing step did not start");
        pump(*e, 2999);
        if (e->playhead() != 1) return fail("second swing step is not short");
        pump(*e, 1);
        if (e->playhead() != 0) return fail("swing pair did not wrap");

        std::string error;
        if (!e->saveProject("/tmp/mich_swing_check.json", error))
            return fail(error.c_str());
    }
    {
        auto e = std::make_unique<mich::Engine>();
        e->prepare(48000.0);
        std::string error;
        if (!e->loadProject("/tmp/mich_swing_check.json", error))
            return fail(error.c_str());
        pump(*e, 1);
        if (std::abs(e->swing() - 0.75f) > 0.001f)
            return fail("swing round-trip");
    }
    std::printf("OK: swing timing, TRG slot and project round-trip\n");
    return 0;
}
