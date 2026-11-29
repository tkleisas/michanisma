// Render every page and machine in grid and list views for visual review.

#include "mich/engine.hpp"
#include "mich/ui/canvas.hpp"
#include "mich/ui/screen.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

void writePpm(const std::string& path, const mich::ui::Canvas& c, int theme) {
    std::vector<uint8_t> rgb(mich::ui::kWidth * mich::ui::kHeight * 3);
    c.copyToRgb(rgb.data(), theme);
    std::ofstream f(path, std::ios::binary);
    f << "P6\n" << mich::ui::kWidth << ' ' << mich::ui::kHeight << "\n255\n";
    f.write(reinterpret_cast<const char*>(rgb.data()),
            std::streamsize(rgb.size()));
}

}  // namespace

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "/tmp/mich_ui_audit";
    const int theme = argc > 2 ? std::atoi(argv[2]) : 3;
    const fs::path dir = out + "-projects";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);

    auto e = std::make_unique<mich::Engine>();
    e->prepare(48000.0);
    e->setTheme(theme);
    e->setThemeScope(1);
    e->setGridView(true);

    e->setProjectDirectory(dir.string());
    std::string error;
    e->openLastProject(error);
    e->newProjectNamed("BASS LINE", error);
    e->newProjectNamed("DRUM JAM", error);
    e->newProjectNamed("GLASS GARDEN", error);
    e->refreshProjects();

    e->setTrack(0);
    e->setStepPage(0);
    e->setSelectedStep(4);
    e->setStepProbability(0, 4, 70);
    e->setStepRatchet(0, 4, 3);
    for (int i = 1; i <= 6; ++i)
        e->setMotionSource(i, float(i) / 7.0f * 2.0f - 0.7f);
    e->setModSlot(0, 0, 3, 4, 0.85f);

    auto* screen = new mich::ui::Screen();
    mich::ui::Canvas canvas;
    int index = 0;
    auto shot = [&](const std::string& name) {
        screen->draw(canvas, *e, 1000);
        char path[512];
        std::snprintf(path, sizeof(path), "%s-%02d-%s.ppm", out.c_str(),
                      index++, name.c_str());
        writePpm(path, canvas, theme);
    };

    // Machine source pages, including every FM4 operator page.
    for (int m = 0; m < mich::Engine::kMachineCount; ++m) {
        e->setMachine(0, mich::Machine(m));
        e->setPage(int(mich::Page::Src));
        for (int sp = 0; sp < mich::Engine::sourcePageCount(mich::Machine(m));
             ++sp) {
            e->setSourcePage(sp);
            char name[64];
            std::snprintf(name, sizeof(name), "src-m%d-p%d", m, sp);
            shot(name);
        }
    }

    e->setMachine(0, mich::Machine::Boreas);
    e->setSourcePage(0);
    for (int page = 0; page < mich::kPageCount; ++page) {
        e->setPage(page);
        e->setGridView(true);
        char name[48];
        std::snprintf(name, sizeof(name), "grid-page%02d", page);
        shot(name);
    }
    for (int page = 0; page < mich::kPageCount; ++page) {
        e->setPage(page);
        e->setGridView(false);
        char name[48];
        std::snprintf(name, sizeof(name), "list-page%02d", page);
        shot(name);
    }

    // Machine browser and a value popup.
    e->setPage(int(mich::Page::Mach));
    e->setGridView(true);
    shot("mach-browser");
    e->setPage(int(mich::Page::Amp));
    e->setRow(0);
    screen->notifyEdit(int(mich::Page::Amp) * mich::kRows + 0, 500);
    shot("popup-amp");

    delete screen;
    fs::remove_all(dir, ec);
    std::printf("wrote %d audit frames\n", index);
    return 0;
}
