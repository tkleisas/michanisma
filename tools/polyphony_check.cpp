// Polyphony: a track keeps several independent voices, note-off releases
// only its note, voice stealing is bounded and MIDI FOCUS chords stack.

#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

void configure(mich::Engine& e) {
    e.prepare(48000.0);
    e.setMachine(0, mich::Machine::Boreas);
    e.setParam(0, mich::pid::Atk, 0.0f);
    e.setParam(0, mich::pid::Dec, 0.0f);
    e.setParam(0, mich::pid::Sus, 1.0f);
    e.setParam(0, mich::pid::Rel, 0.0f);
    e.setParam(0, mich::pid::Cut, 0.9f);
    e.setParam(0, mich::pid::Level, 1.0f);
    e.setMasterVolume(1.0f);
}

void render(mich::Engine& e, int frames, std::vector<float>* out = nullptr) {
    std::vector<float> buf(size_t(frames) * 2);
    e.render(buf.data(), frames, 2);
    if (out) *out = std::move(buf);
}

float rms(const std::vector<float>& b) {
    double s = 0.0;
    for (float x : b) s += double(x) * double(x);
    return b.empty() ? 0.0f : float(std::sqrt(s / double(b.size())));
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
        e->setTrack(0);
        e->noteOn(0, 60, 100);
        e->noteOn(0, 64, 100);
        e->noteOn(0, 67, 100);
        render(*e, 256);
        if (e->activeVoiceCount(0) != 3)
            return fail("three held notes did not allocate three voices");
        e->noteOff(0, 64);
        render(*e, 48000);
        if (e->activeVoiceCount(0) != 2)
            return fail("note-off released more than one voice");
    }

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setTrack(0);
        for (int i = 0; i < 7; ++i)
            e->noteOn(0, 60 + i, 100);
        render(*e, 256);
        if (e->activeVoiceCount(0) > mich::Engine::kVoices)
            return fail("voice pool exceeded");
        if (e->activeVoiceCount(0) < 2)
            return fail("voice pool too small");
    }

    std::vector<float> one, chord;
    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->noteOn(0, 60, 100);
        render(*e, 4800, &one);
    }
    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->noteOn(0, 60, 100);
        e->noteOn(0, 64, 100);
        e->noteOn(0, 67, 100);
        render(*e, 4800, &chord);
    }
    if (rms(chord) < rms(one) * 1.15f)
        return fail("chord is not louder than one note");

    {
        auto e = std::make_unique<mich::Engine>();
        configure(*e);
        e->setTrack(3);
        e->setMidiFocus(true);
        e->midiNoteOn(0, 60, 100);
        e->midiNoteOn(5, 64, 100);
        e->midiNoteOn(15, 67, 100);
        render(*e, 256);
        if (e->activeVoiceCount(3) != 3)
            return fail("MIDI FOCUS chord did not stack on selected track");
    }

    std::printf("OK: polyphony note allocation, release, stealing and MIDI focus\n");
    return 0;
}
