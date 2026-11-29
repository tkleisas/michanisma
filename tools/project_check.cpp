// Project round-trip: machine assignment, pattern length, step data and
// song slots must survive save -> load.

#include "mich/engine.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

int main() {
    const char* path = "/tmp/mich_project_check.json";

    {
        mich::Engine e;
        e.prepare(48000.0);
        e.setMachine(0, mich::Machine::Drum);
        e.setPatternLength(48);
        e.toggleStep(0, 5);
        e.setStepProbability(0, 5, 37);
        e.setStepRatchet(0, 5, 3);
        e.setTheme(2);
        e.setThemeScope(1);
        e.setMidiFocus(false);
        e.setPopupMode(2);
        e.setModSlot(0, 0, 1, 4, 1.0f);
        e.setModSlot(0, 1, 4, 0, 0.25f);
        e.setSongSlot(3, 2);
        e.setSongMode(true);
        e.selectPattern(2);
        e.setParam(0, 60, 0.42f);                 // delay send
        e.setParam(0, mich::kRevBase + 0, 0.80f); // reverb type
        e.setParam(0, mich::kRevBase + 2, 0.66f); // reverb decay
        e.setParam(0, mich::kDlyBase + 0, 0.50f); // delay type
        e.setParam(0, mich::kDlyBase + 3, 0.33f); // delay tone
        e.setParam(0, mich::kMstrBase + 1, 0.70f);  // width
        e.setParam(0, mich::kMstrBase + 2, 0.55f);  // level
        e.setMachine(1, mich::Machine::Fm4);
        e.setParam(1, 30, 0.42f);  // op1 ratio
        e.setParam(1, 35, 0.66f);  // op1 release

        std::string error;
        if (!e.saveProject(path, error)) {
            std::fprintf(stderr, "save failed: %s\n", error.c_str());
            return 1;
        }
    }

    {
        mich::Engine e;
        e.prepare(48000.0);
        std::string error;
        if (!e.loadProject(path, error)) {
            std::fprintf(stderr, "load failed: %s\n", error.c_str());
            return 1;
        }

        std::vector<float> buf(128 * 2);
        e.render(buf.data(), 128, 2);  // apply the queued pattern

        if (e.machine(0) != mich::Machine::Drum) {
            std::fprintf(stderr, "machine not restored\n");
            return 1;
        }
        if (e.currentPattern() != 2) {
            std::fprintf(stderr, "pattern not restored: %d\n", e.currentPattern());
            return 1;
        }
        if (e.patternLength() != 48) {
            std::fprintf(stderr, "length not restored: %d\n", e.patternLength());
            return 1;
        }
        if (!e.stepActive(0, 5)) {
            std::fprintf(stderr, "step not restored\n");
            return 1;
        }
        if (e.stepProbability(0, 5) != 37 || e.stepRatchet(0, 5) != 3) {
            std::fprintf(stderr, "trigger data not restored\n");
            return 1;
        }
        if (e.theme() != 2 || e.themeScope() != 1) {
            std::fprintf(stderr, "theme not restored\n");
            return 1;
        }
        if (e.midiFocus()) {
            std::fprintf(stderr, "MIDI routing not restored\n");
            return 1;
        }
        if (e.popupMode() != 2) {
            std::fprintf(stderr, "popup mode not restored\n");
            return 1;
        }
        if (e.modSource(0, 0) != 1 || e.modDest(0, 0) != 4 ||
            std::fabs(e.modAmount(0, 0) - 1.0f) > 0.001f ||
            e.modSource(0, 1) != 4 || e.modDest(0, 1) != 0 ||
            std::fabs(e.modAmount(0, 1) - 0.25f) > 0.001f) {
            std::fprintf(stderr, "mod matrix not restored\n");
            return 1;
        }
        if (e.songSlot(3) != 2 || !e.songMode()) {
            std::fprintf(stderr, "song not restored\n");
            return 1;
        }
        auto close = [](float a, float b) {
            return std::fabs(a - b) < 0.002f;
        };
        if (!close(e.param(0, 60), 0.42f) ||
            !close(e.param(0, mich::kRevBase + 0), 0.80f) ||
            !close(e.param(0, mich::kRevBase + 2), 0.66f) ||
            !close(e.param(0, mich::kDlyBase + 0), 0.50f) ||
            !close(e.param(0, mich::kDlyBase + 3), 0.33f) ||
            !close(e.param(0, mich::kMstrBase + 1), 0.70f) ||
            !close(e.param(0, mich::kMstrBase + 2), 0.55f) ||
            e.machine(1) != mich::Machine::Fm4 ||
            !close(e.param(1, 30), 0.42f) ||
            !close(e.param(1, 35), 0.66f)) {
            std::fprintf(stderr, "send/global parameters not restored\n");
            return 1;
        }
    }

    std::printf("OK: project round-trip (machines, pattern 3, length 48, step 6, probability/ratchet, theme, MIDI routing, mod matrix, song slot 4)\n");
    return 0;
}
