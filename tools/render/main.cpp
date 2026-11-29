// Headless harness: renders audio and UI frames with no host, no device.
// Used by CI for golden-frame and golden-audio regressions.

#include "mich/engine.hpp"
#include "mich/ui/screen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

namespace {

void writeWav(const std::string& path, const std::vector<float>& interleaved,
              int channels, int sampleRate) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t frames = uint32_t(interleaved.size() / channels);
    const uint32_t dataBytes = frames * channels * 2;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f);
    u32(36 + dataBytes);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16);
    u16(1);
    u16(uint16_t(channels));
    u32(uint32_t(sampleRate));
    u32(uint32_t(sampleRate * channels * 2));
    u16(uint16_t(channels * 2));
    u16(16);
    std::fwrite("data", 1, 4, f);
    u32(dataBytes);
    for (float s : interleaved) {
        const int16_t v = int16_t(std::lround(std::clamp(s, -1.0f, 1.0f) * 32767.0f));
        std::fwrite(&v, 2, 1, f);
    }
    std::fclose(f);
}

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
    const std::string out = argc > 1 ? argv[1] : "/tmp/michanisma";

    mich::Engine engine;
    engine.prepare(48000.0);
    engine.setPlaying(true);

    // Audio: 4 bars at 120 BPM.
    const int frames = 48000 * 8;
    std::vector<float> audio(size_t(frames) * 2);
    engine.render(audio.data(), frames, 2);

    double peak = 0.0, sum = 0.0;
    for (float s : audio) {
        peak = std::max(peak, double(std::fabs(s)));
        sum += double(s) * double(s);
    }
    std::printf("audio: peak %.3f  rms %.3f\n", peak,
                std::sqrt(sum / double(audio.size())));
    writeWav(out + ".wav", audio, 2, 48000);

    // UI: one frame per page, plus the value popup.
    mich::ui::Canvas canvas;
    mich::ui::Screen screen;
    for (int page = 0; page < mich::kPageCount; ++page) {
        engine.setPage(page);
        engine.setRow(1);
        screen.draw(canvas, engine, 0);
        char name[256];
        std::snprintf(name, sizeof(name), "%s-page%d.ppm", out.c_str(), page);
        writePpm(name, canvas);
    }

    engine.setPage(1);
    engine.setRow(0);
    screen.notifyEdit(mich::pid::Cut, 1000);
    screen.draw(canvas, engine, 1100);
    writePpm(out + "-popup.ppm", canvas);

    // One list-view frame so both layouts stay in the golden-frame set.
    engine.setGridView(false);
    engine.setPage(2);
    engine.setRow(1);
    screen.draw(canvas, engine, 2000);
    writePpm(out + "-list.ppm", canvas);
    engine.setGridView(true);

    // Sampler machine: page 0, then the two precision popups.
    engine.setTrack(7);
    engine.setPage(0);
    engine.setRow(0);
    screen.draw(canvas, engine, 100000);
    writePpm(out + "-sampler-page.ppm", canvas);

    screen.notifyEdit(mich::spid::Start, 200000);
    screen.draw(canvas, engine, 200100);
    writePpm(out + "-sampler-start.ppm", canvas);

    engine.setRow(1);
    engine.setParam(7, mich::spid::End, 0.62f);
    screen.notifyEdit(mich::spid::End, 201000);
    screen.draw(canvas, engine, 201100);
    writePpm(out + "-sampler-end.ppm", canvas);

    std::printf("wrote %s.wav, %s-page*.ppm, sampler frames\n", out.c_str(), out.c_str());
    return 0;
}
