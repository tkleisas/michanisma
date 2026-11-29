// Sequencer MIDI output: note on/off, channel mapping, ratchet events and
// the live-note thru guard.

#include "mich/engine.hpp"

#include <cstdio>
#include <memory>
#include <vector>

namespace {

void clearSteps(mich::Engine& e) {
    for (int t = 0; t < mich::Engine::kTracks; ++t)
        for (int s = 0; s < mich::Engine::kSteps; ++s)
            if (e.stepActive(t, s)) e.toggleStep(t, s);
}

void setup(mich::Engine& e, int ratchet = 1) {
    e.prepare(48000.0);
    clearSteps(e);
    e.setPatternLength(1);
    e.toggleStep(0, 0);
    e.setParam(0, mich::pid::Atk, 0.0f);
    e.setParam(0, mich::pid::Dec, 0.0f);
    e.setParam(0, mich::pid::Sus, 0.0f);
    e.setParam(0, mich::pid::Rel, 0.0f);
    e.setStepRatchet(0, 0, ratchet);
    e.setMidiOut(true);
    e.setPlaying(true);
}

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

}  // namespace

int main() {
    std::vector<float> buf(size_t(6000) * 2);

    {
        auto e = std::make_unique<mich::Engine>();
        setup(*e);
        e->render(buf.data(), 6000, 2);

        mich::Engine::MidiEvent ev;
        int noteOn = 0, noteOff = 0, channel = -1, note = -1, velocity = 0;
        while (e->popMidiEvent(ev)) {
            if ((ev.status & 0xF0) == 0x90) {
                ++noteOn;
                channel = ev.status & 0x0F;
                note = ev.data1;
                velocity = ev.data2;
            } else if ((ev.status & 0xF0) == 0x80) {
                ++noteOff;
            }
        }
        if (noteOn != 1 || noteOff != 1)
            return fail("plain step should emit one note on + off");
        if (channel != 0 || note < 0 || velocity <= 0)
            return fail("note message fields");
        std::printf("plain MIDI: ch%d note %d vel %d\n", channel + 1, note,
                    velocity);
    }

    {
        auto e = std::make_unique<mich::Engine>();
        setup(*e, 4);
        e->render(buf.data(), 6000, 2);
        mich::Engine::MidiEvent ev;
        int noteOn = 0, noteOff = 0;
        while (e->popMidiEvent(ev)) {
            if ((ev.status & 0xF0) == 0x90) ++noteOn;
            if ((ev.status & 0xF0) == 0x80) ++noteOff;
        }
        if (noteOn < 4 || noteOff < 3)
            return fail("4x ratchet should emit multiple notes");
        std::printf("ratchet MIDI: %d note on, %d note off\n", noteOn, noteOff);
    }

    {
        auto e = std::make_unique<mich::Engine>();
        e->prepare(48000.0);
        e->setMidiOut(true);
        e->noteOn(2, 64, 100);
        e->render(buf.data(), 64, 2);
        mich::Engine::MidiEvent ev;
        if (e->popMidiEvent(ev)) return fail("live note leaked to MIDI out");
        e->noteOff(2, 64);
        e->render(buf.data(), 64, 2);
        if (e->popMidiEvent(ev)) return fail("live note off leaked to MIDI out");
    }

    std::printf("OK: MIDI note output, ratchets, live-note guard\n");
    return 0;
}
