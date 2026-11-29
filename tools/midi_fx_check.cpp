// Per-track MIDI FX: pitch, chord memory and arpeggiator (step + live).

#include "mich/engine.hpp"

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

std::vector<int> noteOns(mich::Engine& e) {
    std::vector<int> out;
    mich::Engine::MidiEvent ev;
    while (e.popMidiEvent(ev))
        if ((ev.status & 0xF0) == 0x90) out.push_back(ev.data1);
    return out;
}

}  // namespace

int main() {
    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setStepNote(0, 0, 60, 100);
        e->setParam(0, mich::mfx::Pitch, 0.75f);  // +12
        e->setPlaying(true);
        pump(*e, 256);
        if (e->lastNote(0) != 72)
            return fail("pitch FX did not transpose the step");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setStepNote(0, 0, 60, 100);
        e->setParam(0, mich::mfx::Chord, 1.0f / 7.0f);  // MAJ
        e->setPlaying(true);
        pump(*e, 256);
        if (e->activeVoiceCount(0) != 3)
            return fail("chord FX did not allocate three voices");
        if (e->lastNote(0) != 67)
            return fail("chord FX last note");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setMidiFocus(true);
        e->setTrack(0);
        e->setParam(0, mich::mfx::Chord, 1.0f / 7.0f);
        e->midiNoteOn(0, 60, 100);
        pump(*e, 256);
        if (e->activeVoiceCount(0) != 3)
            return fail("live chord FX did not allocate three voices");
        e->midiNoteOff(0, 60);
        pump(*e, 48000);
        if (e->activeVoiceCount(0) != 0)
            return fail("live chord note-off did not release all voices");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        const int notes[3] = {60, 64, 67};
        const int vels[3] = {100, 100, 100};
        e->setStepChord(0, 0, notes, vels, 3);
        e->setParam(0, mich::mfx::Arp, 0.25f);   // UP
        e->setParam(0, mich::mfx::Rate, 4.0f / 6.0f);  // X2
        e->setMidiOut(true);
        e->setPlaying(true);
        pump(*e, 6000);
        const auto ons = noteOns(*e);
        if (ons.size() < 2)
            return fail("step arp produced too few notes");
        if (ons[0] != 60 || ons[1] != 64)
            return fail("step arp order");
        if (e->activeVoiceCount(0) > 1)
            return fail("step arp should be monophonic");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setParam(0, mich::mfx::Arp, 0.25f);   // UP
        e->setParam(0, mich::mfx::Rate, 5.0f / 6.0f);  // X4
        e->setMidiOut(true);
        e->noteOn(0, 60, 100);
        e->noteOn(0, 64, 100);
        pump(*e, 3000);
        const auto ons = noteOns(*e);
        if (ons.size() < 2)
            return fail("live arp produced too few notes");
        if (ons[0] != 60 || ons[1] != 64)
            return fail("live arp order");
        if (e->activeVoiceCount(0) > 1)
            return fail("live arp should be monophonic");
        e->noteOff(0, 60);
        e->noteOff(0, 64);
        pump(*e, 6000);
        if (e->activeVoiceCount(0) != 0)
            return fail("live arp did not stop after note-off");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setPatternLength(2);
        e->toggleStep(0, 1);
        const int notes[2] = {60, 64};
        const int vels[2] = {100, 100};
        e->setStepChord(0, 0, notes, vels, 2);
        e->setStepChord(0, 1, notes, vels, 2);
        e->setParam(0, mich::mfx::Arp, 0.25f);          // UP
        e->setParam(0, mich::mfx::Rate, 2.0f / 6.0f);   // X1/2
        e->setMidiOut(true);
        e->setPlaying(true);
        pump(*e, 12000);
        const auto ons = noteOns(*e);
        if (ons.size() != 1)
            return fail("slow step arp did not span two steps");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setGridView(true);
        e->setPage(int(mich::Page::MidiFx));
        if (e->pageSlotParam(0) != mich::mfx::Arp ||
            e->pageSlotParam(5) != mich::mfx::Pitch)
            return fail("MIDI FX grid mapping");
        e->setParam(0, mich::mfx::Arp, 0.5f);
        e->setParam(0, mich::mfx::Chord, 2.0f / 7.0f);
        e->setParam(0, mich::mfx::Pitch, 0.75f);
        std::string error;
        if (!e->saveProject("/tmp/mich_midi_fx.json", error))
            return fail(error.c_str());
    }
    {
        auto e = std::make_unique<mich::Engine>();
        e->prepare(48000.0);
        std::string error;
        if (!e->loadProject("/tmp/mich_midi_fx.json", error))
            return fail(error.c_str());
        pump(*e, 1);
        if (std::abs(e->param(0, mich::mfx::Pitch) - 0.75f) > 0.001f ||
            std::abs(e->param(0, mich::mfx::Arp) - 0.5f) > 0.001f)
            return fail("MIDI FX project round-trip");
    }

    std::printf("OK: pitch, chord, step/live arp, grid and project round-trip\n");
    return 0;
}
