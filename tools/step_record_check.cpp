// Step recording: select a step, play notes, advance after release.

#include "mich/engine.hpp"

#include <cmath>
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
    e->setPatternLength(4);
    e->setRecording(true);
    e->setSelectedStep(1);

    e->noteOn(0, 60, 100);
    if (!e->stepActive(0, 1) || e->stepNote(0, 1) != 60)
        return fail("step note was not written");
    if (e->selectedStep() != 1)
        return fail("step advanced before note off");
    e->noteOff(0, 60);
    if (e->selectedStep() != 2)
        return fail("step did not advance after release");

    e->setSelectedStep(3);
    e->noteOn(0, 64, 90);
    e->noteOn(0, 67, 91);
    if (e->stepChordCount(0, 3) != 2)
        return fail("held chord did not append");
    e->noteOff(0, 64);
    if (e->stepChordCount(0, 3) != 2 || e->selectedStep() != 3)
        return fail("chord entry advanced too early");
    e->noteOff(0, 67);
    if (e->selectedStep() != 0)
        return fail("chord did not wrap to step 1");

    e->setSelectedStep(1);
    e->noteOn(0, 72, 88);  // first note of a group replaces the old chord
    if (!e->stepActive(0, 1) || e->stepChordCount(0, 1) != 1 ||
        e->stepNote(0, 1) != 72)
        return fail("step entry did not replace the old chord");
    e->noteOff(0, 72);

    e->setSelectedStep(2);
    e->setRecording(true);
    e->noteOn(0, 65, 80);
    e->setRecording(false);
    e->noteOff(0, 65);
    if (e->selectedStep() != 2)
        return fail("disarming REC advanced the step");

    e->setRecording(true);
    e->setSelectedStep(2);
    e->setPlaying(true);
    float frame[2] = {};
    e->render(frame, 1, 2);
    const int head = e->playhead();
    const int selected = e->selectedStep();
    e->noteOn(0, 69, 95);
    e->noteOff(0, 69);
    if (e->selectedStep() != selected)
        return fail("live recording advanced the step editor");
    if (head < 0 || e->stepNote(0, head) != 69)
        return fail("live recording missed the playhead");

    std::printf("OK: step entry, chord grouping, overwrite and live record\n");
    return 0;
}
