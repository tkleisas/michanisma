// Theme palette: 16 semantic roles, fixed colour table, monochrome collapse.

#include "mich/ui/canvas.hpp"

#include <cstdio>
#include <set>
#include <tuple>
#include <vector>

int main() {
    using namespace mich::ui;
    auto same = [](Rgba a, Rgba b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    };

    std::set<std::tuple<int, int, int>> colours;
    for (int i = 0; i < 16; ++i) {
        const Rgba c = themeColor(3, i);
        colours.insert({c.r, c.g, c.b});
    }
    if (colours.size() != 16) {
        std::fprintf(stderr, "FAIL: COLOR palette has %zu unique entries\n",
                     colours.size());
        return 1;
    }
    if (!same(themeColor(3, kRed), themeColor(3, kRed)) ||
        same(themeColor(3, kRed), themeColor(3, kGreen))) {
        std::fprintf(stderr, "FAIL: semantic roles are not distinct\n");
        return 1;
    }

    // Monochrome themes collapse into at most four values.
    for (int theme = 0; theme < 3; ++theme) {
        std::set<std::tuple<int, int, int>> mono;
        for (int i = 0; i < 16; ++i) {
            const Rgba c = themeColor(theme, i);
            mono.insert({c.r, c.g, c.b});
        }
        if (mono.size() > 4) {
            std::fprintf(stderr, "FAIL: theme %d has %zu values\n", theme,
                         mono.size());
            return 1;
        }
    }

    const Rgba red = themeColor(1, kWhite);
    if (!(red.r > red.g && red.r > red.b)) {
        std::fprintf(stderr, "FAIL: RED primary is not red\n");
        return 1;
    }
    const Rgba green = themeColor(2, kWhite);
    if (!(green.g > green.r && green.g > green.b)) {
        std::fprintf(stderr, "FAIL: GREEN primary is not green\n");
        return 1;
    }

    Canvas c;
    c.clear(kCyan);
    std::vector<uint8_t> rgb(kWidth * kHeight * 3);
    c.copyToRgb(rgb.data(), 3);
    const Rgba cyan = themeColor(3, kCyan);
    if (rgb[0] != cyan.r || rgb[1] != cyan.g || rgb[2] != cyan.b) {
        std::fprintf(stderr, "FAIL: copyToRgb ignored the theme\n");
        return 1;
    }
    c.copyToRgb(rgb.data(), 0);
    const Rgba mono = themeColor(0, kCyan);
    if (rgb[0] != mono.r || rgb[1] != mono.g || rgb[2] != mono.b) {
        std::fprintf(stderr, "FAIL: copyToRgb did not apply monochrome map\n");
        return 1;
    }

    std::printf("OK: 16-role palettes, COLOR uniqueness, RED/GREEN, copies\n");
    return 0;
}
