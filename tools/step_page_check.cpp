// Step pages must reach all 128 stored steps, not stop at 32.

#include "mich/engine.hpp"

#include <cstdio>
#include <memory>
#include <vector>

namespace {
int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}
}  // namespace

int main() {
    auto e = std::make_unique<mich::Engine>();
    e->prepare(48000.0);
    e->setPatternLength(64);
    if (e->patternLength() != 64) return fail("pattern length");
    e->setStepPage(2);
    if (e->stepPage() != 2) return fail("step page 2");
    e->toggleStep(0, 40);
    if (!e->stepActive(0, 40)) return fail("step 41 toggle");
    if ((e->pageMask(0, 2) & (1u << 8)) == 0)
        return fail("page 2 mask");
    e->setStepPage(3);
    e->toggleStep(0, 60);
    if (!e->stepActive(0, 60)) return fail("step 61 toggle");
    if ((e->pageMask(0, 3) & (1u << 12)) == 0)
        return fail("page 3 mask");

    e->setPatternLength(128);
    e->setStepPage(7);
    e->toggleStep(0, 127);
    if (!e->stepActive(0, 127)) return fail("step 128 toggle");

    std::string blob;
    if (!e->saveState(blob)) return fail("state save");
    e->loadState(blob, blob);
    std::vector<float> buf(64 * 2);
    e->render(buf.data(), 64, 2);
    if (!e->stepActive(0, 40) || !e->stepActive(0, 60) ||
        !e->stepActive(0, 127))
        return fail("steps above 32 did not survive state");

    std::printf("OK: 64/128-step pages reach every step\n");
    return 0;
}
