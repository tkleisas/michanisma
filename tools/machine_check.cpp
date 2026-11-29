// New machine smoke test: FM4, PHYSICAL and GRANULAR must render finite,
// non-silent audio and expose the expected source-page mappings.

#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

double runningRms(const std::vector<float>& buf) {
    double sum = 0.0;
    for (float v : buf) sum += double(v) * double(v);
    return buf.empty() ? 0.0 : std::sqrt(sum / double(buf.size()));
}

bool renderMachine(mich::Machine machine, double& rms, double& peak) {
    constexpr int kSr = 48000;
    constexpr int kFrames = kSr;
    auto e = std::make_unique<mich::Engine>();
    e->prepare(kSr);
    e->setMachine(0, machine);
    e->setPage(0);
    e->setRow(0);
    std::vector<float> buf(size_t(kFrames) * 2);
    e->noteOn(0, 60, 120);
    e->render(buf.data(), kFrames, 2);
    bool finite = true;
    peak = 0.0;
    for (float v : buf) {
        if (!std::isfinite(v)) finite = false;
        peak = std::max(peak, double(std::fabs(v)));
    }
    rms = runningRms(buf);
    return finite;
}

}  // namespace

int main() {
    struct Case {
        mich::Machine machine;
        const char* name;
        int sourcePages;
    };
    const Case cases[] = {
        {mich::Machine::Fm4, "FM4", 5},
        {mich::Machine::Physical, "PHYSICAL", 1},
        {mich::Machine::Granular, "GRANULAR", 1},
    };

    auto e = std::make_unique<mich::Engine>();
    e->prepare(48000.0);
    bool ok = true;
    for (const auto& c : cases) {
        double rms = 0.0, peak = 0.0;
        if (!renderMachine(c.machine, rms, peak)) {
            std::fprintf(stderr, "FAIL: %s produced non-finite output\n",
                         c.name);
            ok = false;
        }
        std::printf("%-9s rms %.5f peak %.3f\n", c.name, rms, peak);
        if (rms < 1.0e-4) {
            std::fprintf(stderr, "FAIL: %s is silent\n", c.name);
            ok = false;
        }
        if (peak > 0.999) {
            std::fprintf(stderr, "FAIL: %s exceeded full scale\n", c.name);
            ok = false;
        }
        if (mich::Engine::sourcePageCount(c.machine) != c.sourcePages) {
            std::fprintf(stderr, "FAIL: %s source page count\n", c.name);
            ok = false;
        }
    }

    // FM4 page 0 is global; four operator pages follow.
    e->setMachine(0, mich::Machine::Fm4);
    e->setPage(0);
    e->setSourcePage(0);
    if (e->pageSlotParam(0) != 0 || e->pageSlotParam(1) != 1 ||
        e->pageSlotParam(2) != 2 || e->pageSlotParam(3) != 3) {
        std::fprintf(stderr, "FAIL: FM4 global page mapping\n");
        ok = false;
    }
    e->setSourcePage(1);
    if (e->pageSlotParam(0) != 30 || e->pageSlotParam(5) != 35) {
        std::fprintf(stderr, "FAIL: FM4 operator page mapping\n");
        ok = false;
    }
    e->setSourcePage(4);
    if (e->pageSlotParam(0) != 48 || e->pageSlotParam(5) != 53) {
        std::fprintf(stderr, "FAIL: FM4 operator 4 mapping\n");
        ok = false;
    }

    // Granular and physical use the two extra cells.
    e->setMachine(0, mich::Machine::Granular);
    e->setPage(0);
    if (e->pageSlotParam(6) != 30 || e->pageSlotParam(7) != 31) {
        std::fprintf(stderr, "FAIL: GRANULAR extra cells\n");
        ok = false;
    }
    e->setMachine(0, mich::Machine::Physical);
    if (e->pageSlotParam(6) != 30 || e->pageSlotParam(7) != 31) {
        std::fprintf(stderr, "FAIL: PHYSICAL extra cells\n");
        ok = false;
    }

    if (ok) std::printf("OK: FM4, PHYSICAL and GRANULAR render and map\n");
    return ok ? 0 : 1;
}
