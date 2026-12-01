// UI smoke/layout checks: every page/machine/view renders, machine tiles
// hit cleanly, actions are where the finger expects them and the machine
// browser no longer spills into the footer.

#include "mich/engine.hpp"
#include "mich/ui/canvas.hpp"
#include "mich/ui/screen.hpp"

#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <tuple>

int main() {
    using namespace mich::ui;
    using mich::Machine;
    using mich::Page;
    auto e = std::make_unique<mich::Engine>();
    e->prepare(48000.0);
    Screen screen;
    Canvas canvas;

    int frames = 0;
    for (int theme = 0; theme < 4; ++theme) {
        e->setTheme(theme);
        for (int m = 0; m < mich::Engine::kMachineCount; ++m) {
            e->setMachine(0, mich::Machine(m));
            for (int page = 0; page < mich::kPageCount; ++page) {
                e->setPage(page);
                for (int grid = 0; grid < 2; ++grid) {
                    e->setGridView(grid != 0);
                    screen.draw(canvas, *e, 1000);
                    int ink = 0;
                    for (int y = 0; y < kHeight; ++y)
                        for (int x = 0; x < kWidth; ++x)
                            if (canvas.at(x, y) != kBlack) ++ink;
                    if (ink < 20) {
                        std::fprintf(stderr,
                                     "FAIL: theme %d machine %d page %d "
                                     "grid %d is blank\n",
                                     theme, m, page, grid);
                        return 1;
                    }
                    ++frames;
                }
            }
        }
    }

    e->setMachine(0, mich::Machine::Boreas);
    e->setTheme(3);
    for (int i = 0; i < mich::Engine::kMachineCount; ++i) {
        const int x = 6 + (i & 1) * 62;
        const int y = 21 + (i >> 1) * 12;
        const Hit hit = Screen::hitTest(x, y, mich::Machine::Boreas,
                                        int(Page::Mach), true);
        if (hit.type != mich::ui::Hit::Param || hit.index != i) {
            std::fprintf(stderr, "FAIL: MCH tile %d hit %d/%d\n", i,
                         int(hit.type), hit.index);
            return 1;
        }
    }
    if (Screen::hitTest(6, 55, mich::Machine::Boreas, int(Page::Mach), true).type !=
        mich::ui::Hit::None) {
        std::fprintf(stderr, "FAIL: MCH content overlaps the footer\n");
        return 1;
    }

    const Hit wavP = Screen::hitTest(60, 35, mich::Machine::Boreas,
                                     int(Page::Set), true);
    const Hit oggP = Screen::hitTest(100, 35, mich::Machine::Boreas,
                                     int(Page::Set), true);
    const Hit wavS = Screen::hitTest(60, 43, mich::Machine::Boreas,
                                     int(Page::Set), true);
    const Hit oggS = Screen::hitTest(100, 43, mich::Machine::Boreas,
                                     int(Page::Set), true);
    if (wavP.type != mich::ui::Hit::Action || wavP.index != 4 ||
        oggP.type != mich::ui::Hit::Action || oggP.index != 6 ||
        wavS.type != mich::ui::Hit::Action || wavS.index != 5 ||
        oggS.type != mich::ui::Hit::Action || oggS.index != 7) {
        std::fprintf(stderr, "FAIL: SET export action hitboxes\n");
        return 1;
    }
    const Hit uiPopup = Screen::hitTest(60, 25, mich::Machine::Boreas,
                                        int(Page::Ui), true);
    if (uiPopup.type != mich::ui::Hit::Param || uiPopup.index != 1) {
        std::fprintf(stderr, "FAIL: UI popup row hitbox\n");
        return 1;
    }

    // Popup modes: FULL covers the body, SMALL only the header, OFF nothing.
    e->setPage(int(Page::Amp));
    e->setRow(0);
    e->setPopupMode(0);
    screen.notifyEdit(int(Page::Amp) * mich::kRows, 200);
    Canvas fullPopup, smallPopup, noPopup;
    screen.draw(fullPopup, *e, 300);
    e->setPopupMode(1);
    screen.notifyEdit(int(Page::Amp) * mich::kRows, 200);
    screen.draw(smallPopup, *e, 300);
    e->setPopupMode(2);
    screen.notifyEdit(int(Page::Amp) * mich::kRows, 200);
    screen.draw(noPopup, *e, 300);
    if (fullPopup.at(60, 30) == noPopup.at(60, 30)) {
        std::fprintf(stderr, "FAIL: FULL popup did not cover the body\n");
        return 1;
    }
    if (smallPopup.at(60, 30) != noPopup.at(60, 30)) {
        std::fprintf(stderr, "FAIL: SMALL popup covered the body\n");
        return 1;
    }
    e->setPopupMode(0);

    e->setMachine(0, mich::Machine::Fm4);
    e->setPage(int(Page::Src));
    e->setSourcePage(0);
    e->setGridView(true);
    screen.draw(canvas, *e, 1000);
    std::set<std::tuple<int, int, int>> all;
    for (int i = 0; i < kWidth * kHeight; ++i) {
        const int level = canvas.at(i % kWidth, i / kWidth);
        const Rgba c = themeColor(3, level);
        all.insert({c.r, c.g, c.b});
    }
    if (all.size() < 6) {
        std::fprintf(stderr, "FAIL: UI is not using meaningful colour\n");
        return 1;
    }
    // The granular spray must move with time.
    e->setMachine(0, mich::Machine::Granular);
    e->setPage(int(Page::Src));
    e->setSourcePage(0);
    e->setGridView(true);
    Canvas g1, g2;
    screen.draw(g1, *e, 2000);
    screen.draw(g2, *e, 2350);
    int still = 0;
    for (int yy = 17; yy < 28; ++yy)
        for (int xx = 2; xx < 126; ++xx)
            if (g1.at(xx, yy) != g2.at(xx, yy)) ++still;
    if (still != 0) {
        std::fprintf(stderr, "FAIL: idle granular spray is animated\n");
        return 1;
    }

    e->setPatternLength(1);
    e->setPlaying(true);
    float frame[512] = {};
    e->render(frame, 256, 2);
    if (e->grainActivity(0) <= 0.001f) {
        std::fprintf(stderr, "FAIL: granular voice did not report activity\n");
        return 1;
    }
    screen.draw(g1, *e, 2000);
    screen.draw(g2, *e, 2350);
    int moved = 0;
    for (int yy = 17; yy < 28; ++yy)
        for (int xx = 2; xx < 126; ++xx)
            if (g1.at(xx, yy) != g2.at(xx, yy)) ++moved;
    if (moved < 10) {
        std::fprintf(stderr, "FAIL: active granular spray is static (%d)\n",
                     moved);
        return 1;
    }

    // Header tempo readout: tap focuses it, the main jog edits it, hold
    // resets it to 120, and a cell drag leaves tempo focus.
    const Hit tempo = Screen::hitTest(100, 4, mich::Machine::Boreas,
                                      int(Page::Amp), true);
    if (tempo.type != mich::ui::Hit::Tempo) {
        std::fprintf(stderr, "FAIL: tempo readout hitbox\n");
        return 1;
    }
    Canvas focusOn, focusOff;
    e->setTempoFocus(true);
    screen.draw(focusOn, *e, 1000);
    e->setTempoFocus(false);
    screen.draw(focusOff, *e, 1000);
    if (focusOn.at(88, 4) == focusOff.at(88, 4)) {
        std::fprintf(stderr, "FAIL: tempo focus has no visual feedback\n");
        return 1;
    }
    e->setTempo(120.0f);
    e->setTempoFocus(true);
    e->jog(1, false, 0.0f);
    if (std::fabs(e->tempo() - 121.0f) > 0.001f) {
        std::fprintf(stderr, "FAIL: jog did not raise tempo\n");
        return 1;
    }
    e->jog(1, true, 0.0f);
    if (std::fabs(e->tempo() - 121.1f) > 0.001f) {
        std::fprintf(stderr, "FAIL: fine jog did not raise tempo\n");
        return 1;
    }
    e->resetParam();
    if (std::fabs(e->tempo() - 120.0f) > 0.001f || !e->tempoFocus()) {
        std::fprintf(stderr, "FAIL: tempo hold-reset\n");
        return 1;
    }
    e->setPage(int(Page::Amp));
    e->setGridView(true);
    e->jogCell(0, 1, false, 0.0f);
    if (e->tempoFocus()) {
        std::fprintf(stderr, "FAIL: cell jog did not leave tempo focus\n");
        return 1;
    }

    std::printf("OK: %d UI frames, MCH/SET hitboxes, %zu colours, "
                "%d animated spray pixels\n", frames, all.size(), moved);
    return 0;
}
