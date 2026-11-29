// Render the new machine pages to PPM for visual inspection.

#include "mich/engine.hpp"
#include "mich/ui/screen.hpp"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {
void writePpm(const std::string& path, const mich::ui::Canvas& c) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", mich::ui::kWidth, mich::ui::kHeight);
    std::vector<uint8_t> rgb(mich::ui::kWidth * mich::ui::kHeight * 3);
    c.copyToRgb(rgb.data());
    std::fwrite(rgb.data(), 1, rgb.size(), f);
    std::fclose(f);
}
}  // namespace

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "/tmp/mich_machine";
    auto e = std::make_unique<mich::Engine>();
    e->prepare(48000.0);
    mich::ui::Canvas canvas;
    mich::ui::Screen screen;

    struct Case { mich::Machine machine; const char* name; };
    const Case cases[] = {
        {mich::Machine::Granular, "granular"},
        {mich::Machine::Physical, "physical"},
    };
    for (const auto& c : cases) {
        e->setMachine(0, c.machine);
        e->setPage(0);
        e->setRow(0);
        screen.draw(canvas, *e, 0);
        writePpm(out + "-" + c.name + "-src.ppm", canvas);
    }

    e->setMachine(0, mich::Machine::Fm4);
    e->setPage(0);
    for (int sp = 0; sp < 5; ++sp) {
        e->setSourcePage(sp);
        e->setRow(0);
        screen.draw(canvas, *e, 0);
        char name[64];
        std::snprintf(name, sizeof(name), "%s-fm4-%d.ppm", out.c_str(), sp);
        writePpm(name, canvas);
    }
    e->setSourcePage(0);
    e->setParam(0, 0, 4.0f / 5.0f);  // A4 FAN
    e->setRow(0);
    screen.draw(canvas, *e, 0);
    writePpm(out + "-fm4-fan.ppm", canvas);
    std::printf("wrote machine frames\n");
    return 0;
}
