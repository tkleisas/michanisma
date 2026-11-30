// Build the 90-second promo song used for the phone screen recording.
#include "mich/engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using mich::Engine;
using mich::Machine;
namespace pid = mich::pid;

namespace {

float ev(int index, int count) {
    return count > 1 ? float(index) / float(count - 1) : 0.0f;
}

void note(Engine& e, int t, int s, int n, int v = 100) {
    e.setStepNote(t, s, n, v);
}

void chord(Engine& e, int t, int s, std::initializer_list<int> notes,
           int v = 92) {
    int a[4] = {};
    int vel[4] = {};
    int count = 0;
    for (int n : notes) {
        if (count >= 4) break;
        a[count] = n;
        vel[count] = v;
        ++count;
    }
    e.setStepChord(t, s, a, vel, count);
}

void clearPattern(Engine& e) {
    for (int t = 0; t < Engine::kTracks; ++t) {
        e.clearTrack(t);
        for (int s = 0; s < Engine::kSteps; ++s) {
            e.setStepProbability(t, s, 100);
            e.setStepRatchet(t, s, 1);
        }
    }
    e.setSwing(0.54f);
}

void putBass(Engine& e, int variant) {
    static const int roots[4] = {33, 33, 29, 31};   // A1 A1 F1 G1
    static const int fifths[4] = {40, 40, 36, 38};  // E2 E2 C2 D2
    for (int bar = 0; bar < 4; ++bar) {
        const int b = bar * 16;
        const int r = roots[(bar + variant) & 3];
        const int f = fifths[(bar + variant) & 3];
        note(e, 0, b + 0, r, 112);
        note(e, 0, b + 3, r + (variant & 1 ? 0 : 12), 80);
        note(e, 0, b + 6, f, 96);
        note(e, 0, b + 8, r, 110);
        note(e, 0, b + 11, f + 3, 82);
        note(e, 0, b + 14, r, 98);
        if (variant >= 2)
            note(e, 0, b + 15, r + 7, 72);
    }
}

void putPad(Engine& e, bool lift) {
    static const int kChords[4][3] = {
        {57, 60, 64}, {53, 57, 60}, {48, 52, 55}, {55, 59, 62}};
    for (int bar = 0; bar < 4; ++bar) {
        chord(e, 1, bar * 16, {kChords[bar][0], kChords[bar][1],
                               kChords[bar][2]}, 86);
        if (lift)
            chord(e, 1, bar * 16 + 8, {kChords[bar][0] + 12,
                                       kChords[bar][1] + 12,
                                       kChords[bar][2] + 12}, 62);
    }
}

void putKick(Engine& e, bool intro = false) {
    for (int bar = 0; bar < 4; ++bar) {
        const int b = bar * 16;
        note(e, 2, b + 0, 36, 124);
        if (!intro) {
            note(e, 2, b + 4, 36, 106);
            note(e, 2, b + 8, 36, 120);
            note(e, 2, b + 12, 36, 106);
        }
    }
}

void putClap(Engine& e) {
    for (int bar = 0; bar < 4; ++bar) {
        note(e, 3, bar * 16 + 4, 60, 100);
        note(e, 3, bar * 16 + 12, 60, 108);
    }
}

void putHats(Engine& e, bool busy) {
    for (int bar = 0; bar < 4; ++bar) {
        const int b = bar * 16;
        for (int s = 2; s < 16; s += 4) {
            note(e, 4, b + s, 72, s == 6 || s == 14 ? 82 : 58);
            e.setStepProbability(4, b + s, busy ? 82 : 65);
        }
        if (busy) {
            for (int s = 0; s < 16; s += 2) {
                note(e, 4, b + s, 72, s & 2 ? 40 : 52);
                e.setStepProbability(4, b + s, 58);
                if ((s & 7) == 0) e.setStepRatchet(4, b + s, 2);
            }
        }
    }
}

void putGranular(Engine& e) {
    static const int notes[4] = {48, 55, 60, 55};
    for (int bar = 0; bar < 4; ++bar) {
        note(e, 5, bar * 16, notes[bar], 72);
        note(e, 5, bar * 16 + 8, notes[bar] + 7, 56);
    }
}

void putPhysical(Engine& e) {
    static const int arp[8] = {57, 60, 64, 67, 69, 67, 64, 60};
    for (int bar = 0; bar < 4; ++bar) {
        for (int i = 0; i < 8; ++i) {
            const int s = bar * 16 + i * 2;
            note(e, 6, s, arp[(i + bar) & 7], 68 + (i % 3) * 8);
        }
    }
}

void putLead(Engine& e, bool sparse) {
    static const int melody[8] = {69, 72, 76, 74, 72, 69, 67, 64};
    for (int bar = 0; bar < 4; ++bar) {
        if (sparse && bar == 2) continue;
        const int s = bar * 16 + (bar & 1 ? 6 : 4);
        note(e, 7, s, melody[(bar * 2) & 7], 96);
        if (!sparse) {
            note(e, 7, s + 3, melody[(bar * 2 + 1) & 7], 76);
        }
    }
}

void lock(Engine& e, int t, int s, int p, float v) {
    e.setLockStep(s);
    e.setParam(t, p, v);
    e.setLockStep(-1);
}

void configure(Engine& e) {
    e.prepare(48000.0);
    e.setTempo(124.0f);
    e.setTheme(3);
    e.setThemeScope(1);
    e.setPopupMode(1);

    e.setMachine(0, Machine::Boreas);
    e.setMachine(1, Machine::Boreas);
    e.setMachine(2, Machine::Drum);
    e.setMachine(3, Machine::Drum);
    e.setMachine(4, Machine::Drum);
    e.setMachine(5, Machine::Granular);
    e.setMachine(6, Machine::Physical);
    e.setMachine(7, Machine::Fm4);

    // Bass.
    e.setParam(0, pid::Wave, ev(2, 6));     // SAW
    e.setParam(0, pid::Pd, 0.12f);
    e.setParam(0, pid::Fm, 0.04f);
    e.setParam(0, pid::Cut, 0.34f);
    e.setParam(0, pid::Res, 0.30f);
    e.setParam(0, pid::EnvAmt, 0.55f);
    e.setParam(0, pid::Atk, 0.0f);
    e.setParam(0, pid::Dec, 0.34f);
    e.setParam(0, pid::Sus, 0.30f);
    e.setParam(0, pid::Rel, 0.15f);
    e.setParam(0, pid::Level, 0.88f);
    e.setParam(0, 60, 0.10f);  // delay send
    e.setParam(0, 61, 0.12f);  // reverb send

    // Pad / chords.
    e.setParam(1, pid::Wave, ev(4, 6));     // METL
    e.setParam(1, pid::Pd, 0.28f);
    e.setParam(1, pid::Fm, 0.12f);
    e.setParam(1, pid::Cut, 0.48f);
    e.setParam(1, pid::Res, 0.18f);
    e.setParam(1, pid::EnvAmt, 0.35f);
    e.setParam(1, pid::Atk, 0.30f);
    e.setParam(1, pid::Dec, 0.50f);
    e.setParam(1, pid::Sus, 0.72f);
    e.setParam(1, pid::Rel, 0.62f);
    e.setParam(1, pid::Level, 0.58f);
    e.setParam(1, pid::LfoRate, 0.20f);
    e.setParam(1, pid::LfoDepth, 0.22f);
    e.setParam(1, pid::LfoDest, 0.0f);
    e.setParam(1, 54, ev(1, 4));  // CHR
    e.setParam(1, 56, 0.55f);
    e.setParam(1, 58, 0.34f);
    e.setParam(1, 60, 0.18f);
    e.setParam(1, 61, 0.48f);

    // Kick.
    e.setParam(2, 0, 0.0f);  // KICK
    e.setParam(2, 1, 0.42f);
    e.setParam(2, 2, 0.72f);
    e.setParam(2, 3, 0.12f);
    e.setParam(2, 4, 0.50f);
    e.setParam(2, 5, 0.95f);
    e.setParam(2, pid::Cut, 0.44f);
    e.setParam(2, pid::Dec, 0.42f);
    e.setParam(2, pid::Sus, 0.0f);
    e.setParam(2, pid::Rel, 0.10f);
    e.setParam(2, pid::Level, 0.92f);

    // Clap.
    e.setParam(3, 0, ev(4, 6));
    e.setParam(3, 1, 0.50f);
    e.setParam(3, 2, 0.55f);
    e.setParam(3, 3, 0.72f);
    e.setParam(3, 4, 0.55f);
    e.setParam(3, 5, 0.62f);
    e.setParam(3, pid::Cut, 0.56f);
    e.setParam(3, pid::Atk, 0.0f);
    e.setParam(3, pid::Dec, 0.28f);
    e.setParam(3, pid::Sus, 0.0f);
    e.setParam(3, pid::Rel, 0.30f);
    e.setParam(3, pid::Level, 0.64f);
    e.setParam(3, 61, 0.35f);

    // Hats.
    e.setParam(4, 0, ev(2, 6));
    e.setParam(4, 1, 0.68f);
    e.setParam(4, 2, 0.48f);
    e.setParam(4, 3, 0.62f);
    e.setParam(4, 4, 0.55f);
    e.setParam(4, 5, 0.34f);
    e.setParam(4, pid::Cut, 0.68f);
    e.setParam(4, pid::Dec, 0.22f);
    e.setParam(4, pid::Sus, 0.0f);
    e.setParam(4, pid::Rel, 0.18f);
    e.setParam(4, pid::Level, 0.44f);

    // Granular.
    e.setParam(5, 0, 0.28f);
    e.setParam(5, 1, 0.24f);
    e.setParam(5, 2, 0.42f);
    e.setParam(5, 3, 0.30f);
    e.setParam(5, 4, 0.5f);
    e.setParam(5, 30, 0.58f);
    e.setParam(5, 31, 0.44f);
    e.setParam(5, pid::Cut, 0.52f);
    e.setParam(5, pid::Atk, 0.28f);
    e.setParam(5, pid::Dec, 0.45f);
    e.setParam(5, pid::Sus, 0.60f);
    e.setParam(5, pid::Rel, 0.55f);
    e.setParam(5, pid::Level, 0.50f);
    e.setParam(5, 60, 0.30f);
    e.setParam(5, 61, 0.62f);

    // Physical.
    e.setParam(6, 0, 0.55f);
    e.setParam(6, 1, 0.42f);
    e.setParam(6, 2, 0.60f);
    e.setParam(6, 3, 0.52f);
    e.setParam(6, 4, 0.50f);
    e.setParam(6, 5, 0.0f);
    e.setParam(6, 30, 0.28f);
    e.setParam(6, 31, 0.50f);
    e.setParam(6, pid::Cut, 0.58f);
    e.setParam(6, pid::Atk, 0.0f);
    e.setParam(6, pid::Dec, 0.28f);
    e.setParam(6, pid::Sus, 0.0f);
    e.setParam(6, pid::Rel, 0.35f);
    e.setParam(6, pid::Level, 0.56f);
    e.setParam(6, 60, 0.38f);
    e.setParam(6, 61, 0.34f);

    // FM4 lead.
    e.setParam(7, 0, 0.0f);
    e.setParam(7, 1, 0.38f);
    e.setParam(7, 2, 0.16f);
    e.setParam(7, 3, 0.44f);
    e.setParam(7, pid::Cut, 0.62f);
    e.setParam(7, pid::Atk, 0.0f);
    e.setParam(7, pid::Dec, 0.26f);
    e.setParam(7, pid::Sus, 0.12f);
    e.setParam(7, pid::Rel, 0.40f);
    e.setParam(7, pid::Level, 0.40f);
    e.setParam(7, 60, 0.52f);
    e.setParam(7, 61, 0.40f);

    // Global space.
    e.setParam(0, mich::kRevBase + 0, ev(1, 10));  // HALL
    e.setParam(0, mich::kRevBase + 1, 0.68f);
    e.setParam(0, mich::kRevBase + 2, 0.58f);
    e.setParam(0, mich::kRevBase + 3, 0.42f);
    e.setParam(0, mich::kRevBase + 4, 0.22f);
    e.setParam(0, mich::kRevBase + 5, 0.54f);
    e.setParam(0, mich::kDlyBase + 0, ev(3, 10));  // PINGPONG
    e.setParam(0, mich::kDlyBase + 1, 0.42f);
    e.setParam(0, mich::kDlyBase + 2, 0.35f);
    e.setParam(0, mich::kDlyBase + 3, 0.55f);
    e.setParam(0, mich::kDlyBase + 4, 0.22f);
    e.setParam(0, mich::kDlyBase + 5, 0.40f);
    e.setParam(0, mich::kMstrBase + 0, 0.72f);
    e.setParam(0, mich::kMstrBase + 1, 0.62f);
    e.setParam(0, mich::kMstrBase + 2, 0.82f);
}

}  // namespace

int main() {
    Engine e;
    configure(e);

    e.setPatternLength(64);
    clearPattern(e);
    putBass(e, 1);
    putPad(e, true);
    putKick(e, false);
    putClap(e);
    putHats(e, true);
    putGranular(e);
    putPhysical(e);
    putLead(e, false);

    // Visual p-locks on granular position and bass phase distortion.
    lock(e, 5, 8, 0, 0.62f);
    lock(e, 5, 24, 0, 0.30f);
    lock(e, 5, 40, 0, 0.74f);
    lock(e, 5, 56, 0, 0.42f);
    lock(e, 0, 16, pid::Pd, 0.38f);
    lock(e, 0, 32, pid::Pd, 0.16f);
    lock(e, 0, 48, pid::Pd, 0.26f);

    e.selectPattern(0);
    e.setSongMode(false);
    e.setTrack(0);
    e.setPage(0);
    e.setRow(0);

    std::string error;
    if (!e.saveProject("/tmp/mich_promo.json", error)) {
        std::fprintf(stderr, "save failed: %s\n", error.c_str());
        return 1;
    }
    std::printf("wrote /tmp/mich_promo.json; slots 12; 64-step patterns\n");
    return 0;
}
