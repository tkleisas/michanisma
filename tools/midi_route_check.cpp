// MIDI input routing: FOCUS sends every channel to the selected track;
// CHAN maps channels 1-8 to tracks 1-8.

#include "mich/engine.hpp"

#include <cstdio>
#include <memory>
#include <vector>

namespace {

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

void pump(mich::Engine& e) {
    float buf[2] = {};
    e.render(buf, 1, 2);
}

}  // namespace

int main() {
    auto e = std::make_unique<mich::Engine>();
    e->prepare(48000.0);
    e->setTrack(2);
    e->setMidiFocus(true);
    const int before = e->midiInputCount();
    e->midiNoteOn(5, 67, 100);
    e->midiNoteOff(5, 67);
    if (e->midiInputCount() != before + 2)
        return fail("MIDI input activity counter");
    e->midiNoteOn(5, 67, 100);
    pump(*e);
    if (e->lastNote(2) != 67) return fail("FOCUS channel 6 did not reach T3");
    if (e->lastNote(5) == 67) return fail("FOCUS leaked to channel track");
    e->midiNoteOff(5, 67);
    e->midiNoteOn(15, 72, 100);
    pump(*e);
    if (e->lastNote(2) != 72) return fail("FOCUS channel 16 did not reach T3");

    e->setMidiFocus(false);
    e->midiNoteOn(5, 64, 100);
    pump(*e);
    if (e->lastNote(5) != 64) return fail("CHAN channel 6 did not reach T6");
    if (e->lastNote(2) != 72) return fail("CHAN leaked to focus track");
    e->midiNoteOff(5, 64);
    e->midiNoteOn(15, 69, 100);
    pump(*e);
    if (e->lastNote(2) != 69) return fail("CHAN channel 16 did not fall back");

    e->setMidiFocus(true);
    {
        std::string error;
        if (!e->saveProject("/tmp/mich_midi_route.json", error))
            return fail(error.c_str());
    }
    {
        auto r = std::make_unique<mich::Engine>();
        r->prepare(48000.0);
        r->setMidiFocus(false);
        std::string error;
        if (!r->loadProject("/tmp/mich_midi_route.json", error))
            return fail(error.c_str());
        if (!r->midiFocus()) return fail("MIDI focus setting not restored");
    }

    std::printf("OK: MIDI FOCUS/CHAN routing and project setting\n");
    return 0;
}
