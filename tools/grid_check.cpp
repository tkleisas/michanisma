// Visual-grid mapping and four-cell encoder path.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>

namespace {

int failures = 0;

void expect(int actual, int expected, const char* what) {
    if (actual != expected) {
        std::fprintf(stderr, "FAIL: %s = %d, expected %d\n",
                     what, actual, expected);
        ++failures;
    }
}

}  // namespace

int main() {
    mich::Engine e;
    e.prepare(48000.0);
    if (!e.gridView()) {
        std::fprintf(stderr, "FAIL: grid view is not the default\n");
        return 1;
    }

    e.setPage(int(mich::Page::Amp));
    expect(e.pageSlotParam(0), 12, "AMP slot 0");
    expect(e.pageSlotParam(1), 13, "AMP slot 1");
    expect(e.pageSlotParam(5), 17, "AMP slot 5");
    expect(e.pageSlotParam(6), -1, "AMP slot 6");
    expect(e.focusParam(0), 12, "AMP focus 0");
    expect(e.focusParam(3), 15, "AMP focus 3");

    const float decBefore = e.param(0, 13);
    e.jogCell(1, 6, false, 0.0f);
    if (!(e.param(0, 13) > decBefore)) {
        std::fprintf(stderr, "FAIL: cell encoder did not change DEC\n");
        ++failures;
    }
    expect(e.row(), 1, "cell encoder selects its slot");
    e.resetCell(1);
    const float decDefault = mich::paramInfo(mich::Machine::Boreas, 13).def;
    if (std::fabs(e.param(0, 13) - decDefault) > 0.002f) {
        std::fprintf(stderr, "FAIL: long-press cell did not reset DEC\n");
        ++failures;
    }

    // The empty sixth slot must not become the selection.
    expect(e.pageSlotParam(6), -1, "AMP empty slot");

    e.setPage(int(mich::Page::Flt));
    expect(e.pageSlotParam(0), 6, "FLT CUT");
    expect(e.pageSlotParam(1), 7, "FLT RES");
    expect(e.pageSlotParam(2), 9, "FLT ENV");
    expect(e.pageSlotParam(3), 10, "FLT KEY");
    expect(e.pageSlotParam(4), 8, "FLT TYPE");
    expect(e.pageSlotParam(5), 11, "FLT DRIVE");

    e.setPage(int(mich::Page::Fx));
    expect(e.pageSlotParam(0), 54, "FX TYPE");
    expect(e.pageSlotParam(3), 58, "FX MIX");
    expect(e.pageSlotParam(4), 57, "FX FDBK");
    expect(e.pageSlotParam(5), 59, "FX TONE");

    e.setPage(int(mich::Page::Mstr));
    expect(e.pageSlotParam(0), 84, "MST LIMIT");
    expect(e.pageSlotParam(2), 86, "MST LEVEL");
    expect(e.pageSlotParam(3), -1, "MST spare row starts empty");
    expect(e.pageSlotParam(6), -1, "MST has no spare encoders");

    e.setPage(int(mich::Page::Src));
    e.setMachine(0, mich::Machine::Boreas);
    expect(e.pageSlotParam(0), 0, "BOREAS WAVE");
    expect(e.pageSlotParam(3), 5, "BOREAS RING");
    expect(e.pageSlotParam(4), 2, "BOREAS RATIO");
    expect(e.pageSlotParam(5), 4, "BOREAS NOISE");
    e.setMachine(0, mich::Machine::Sampler);
    expect(e.pageSlotParam(2), 3, "SAMPLER PITCH");
    expect(e.pageSlotParam(3), 2, "SAMPLER LOOP");
    e.setMachine(0, mich::Machine::Drum);
    expect(e.pageSlotParam(0), 0, "DRUM TYPE");
    expect(e.pageSlotParam(5), 5, "DRUM LEVEL");

    e.setPage(int(mich::Page::Amp));
    e.setRow(6);
    e.setGridView(false);
    if (e.gridView()) {
        std::fprintf(stderr, "FAIL: LIST toggle did not leave grid\n");
        ++failures;
    }
    if (e.row() > 5) {
        std::fprintf(stderr, "FAIL: LIST row not clamped\n");
        ++failures;
    }
    e.setGridView(true);

    if (failures == 0)
        std::printf("OK: grid mapping, four-cell encoders and LIST toggle\n");
    return failures == 0 ? 0 : 1;
}
