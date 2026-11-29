// Chord steps: storage, recording, playback and project round-trip.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

void configure(mich::Engine& e) {
    e.prepare(48000.0);
    for (int t = 0; t < mich::Engine::kTracks; ++t)
        for (int s = 0; s < mich::Engine::kSteps; ++s)
            if (e.stepActive(t, s)) e.toggleStep(t, s);
    e.setPatternLength(1);
    e.toggleStep(0, 0);
    e.setMachine(0, mich::Machine::Boreas);
    e.setParam(0, mich::pid::Atk, 0.0f);
    e.setParam(0, mich::pid::Dec, 0.0f);
    e.setParam(0, mich::pid::Sus, 1.0f);
    e.setParam(0, mich::pid::Rel, 0.0f);
    e.setMasterVolume(0.8f);
}

void pump(mich::Engine& e, int frames = 4) {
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
        configure(*e);
        const int notes[3] = {60, 64, 67};
        const int vels[3] = {100, 90, 80};
        e->setStepChord(0, 0, notes, vels, 3);
        if (e->stepChordCount(0, 0) != 3)
            return fail("chord count");
        if (e->stepChordNote(0, 0, 0) != 60 ||
            e->stepChordNote(0, 0, 1) != 64 ||
            e->stepChordNote(0, 0, 2) != 67)
            return fail("chord notes");
        if (e->stepChordVelocity(0, 0, 1) != 90)
            return fail("chord velocity");

        e->setStepNote(0, 0, 72, 110);
        if (e->stepChordCount(0, 0) != 1 ||
            e->stepChordNote(0, 0, 0) != 72)
            return fail("single note did not clear chord");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        const int notes[4] = {60, 64, 67, 72};
        const int vels[4] = {100, 100, 100, 100};
        e->setStepChord(0, 0, notes, vels, 4);
        e->setPlaying(true);
        pump(*e, 256);
        if (e->activeVoiceCount(0) != 4)
            return fail("chord did not allocate four voices");
        if (e->lastNote(0) != 72)
            return fail("last chord note not reported");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setRecording(true);
        e->setPlaying(true);
        e->render(nullptr, 0, 2);
        pump(*e, 1);
        e->noteOn(0, 60, 100);
        e->noteOn(0, 64, 90);
        e->noteOn(0, 67, 80);
        pump(*e, 4);
        if (e->stepChordCount(0, 0) != 3)
            return fail("live chord was not recorded");
        if (e->stepChordNote(0, 0, 2) != 67)
            return fail("recorded chord note");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        const int notes[3] = {55, 59, 62};
        const int vels[3] = {70, 80, 90};
        e->setStepChord(2, 5, notes, vels, 3);
        e->selectPattern(0);
        std::string error;
        if (!e->saveProject("/tmp/mich_chord_check.json", error))
            return fail(error.c_str());

        auto r = std::make_unique<mich::Engine>();
        r->prepare(48000.0);
        if (!r->loadProject("/tmp/mich_chord_check.json", error))
            return fail(error.c_str());
        pump(*r, 1);
        if (r->stepChordCount(2, 5) != 3 ||
            r->stepChordNote(2, 5, 1) != 59 ||
            r->stepChordVelocity(2, 5, 2) != 90)
            return fail("chord project round-trip");
    }

    std::printf("OK: chord storage, recording, playback and project round-trip\n");
    return 0;
}
