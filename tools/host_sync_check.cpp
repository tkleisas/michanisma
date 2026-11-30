// Host transport alignment and base-value automation for the VST3 wrapper.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>

namespace {

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

}  // namespace

int main() {
    float frame[2] = {};

    {
        mich::Engine e;
        e.prepare(48000.0);
        e.setTempo(120.0f);
        e.setPatternLength(16);
        e.setPlaying(true);
        e.syncToHostPosition(1.0);  // quarter-note 1 = step 4
        e.render(frame, 1, 2);
        if (e.playhead() != 4)
            return fail("host position did not land on step 4");
    }

    {
        mich::Engine e;
        e.prepare(48000.0);
        e.setPatternLength(16);
        e.setPlaying(true);
        e.syncToHostPosition(4.0);  // one bar = step 0
        e.render(frame, 1, 2);
        if (e.playhead() != 0)
            return fail("bar boundary did not wrap to step 0");
    }

    {
        mich::Engine e;
        e.prepare(48000.0);
        e.setPlaying(true);
        e.setRecording(true);
        e.render(frame, 1, 2);
        const int head = e.playhead();
        e.setParamBase(0, mich::pid::Cut, 0.234f);
        if (e.stepLocked(0, head, mich::pid::Cut))
            return fail("base automation created a p-lock");
        if (std::fabs(e.param(0, mich::pid::Cut) - 0.234f) > 0.001f)
            return fail("base automation did not change the base value");
        e.setParam(0, mich::pid::Cut, 0.345f);
        if (!e.stepLocked(0, head, mich::pid::Cut))
            return fail("UI edit did not create a p-lock");
    }

    std::printf("OK: host PPQ sync and base-value automation\n");
    return 0;
}
