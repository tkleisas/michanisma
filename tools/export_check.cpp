// WAV export: pattern and song renders, RIFF header and non-silent data.

#include "mich/engine.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

uint32_t get32(const std::vector<unsigned char>& b, size_t at) {
    return uint32_t(b[at]) | (uint32_t(b[at + 1]) << 8) |
           (uint32_t(b[at + 2]) << 16) | (uint32_t(b[at + 3]) << 24);
}

uint16_t get16(const std::vector<unsigned char>& b, size_t at) {
    return uint16_t(uint16_t(b[at]) | (uint16_t(b[at + 1]) << 8));
}

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

bool checkOgg(const fs::path& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),
                                 std::istreambuf_iterator<char>());
    if (b.size() < 4096) return false;
    if (std::string(reinterpret_cast<const char*>(b.data()), 4) != "OggS")
        return false;
    bool vorbis = false;
    const size_t n = std::min<size_t>(b.size(), 256);
    for (size_t i = 0; i + 6 < n; ++i)
        if (std::memcmp(b.data() + i, "vorbis", 6) == 0) vorbis = true;
    return vorbis;
}

bool checkWav(const fs::path& path, uint64_t expectedFrames) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)),
                                 std::istreambuf_iterator<char>());
    if (b.size() < 44) return false;
    const char* p = reinterpret_cast<const char*>(b.data());
    if (std::string(p, 4) != "RIFF" || std::string(p + 8, 4) != "WAVE" ||
        std::string(p + 12, 4) != "fmt " || std::string(p + 36, 4) != "data")
        return false;
    if (get16(b, 20) != 1 || get16(b, 22) != 2 ||
        get32(b, 24) != 48000 || get16(b, 34) != 16)
        return false;
    const uint32_t dataBytes = get32(b, 40);
    if (uint64_t(dataBytes) != expectedFrames * 4u) return false;
    if (b.size() != 44u + dataBytes) return false;
    bool signal = false;
    for (size_t i = 44; i + 1 < b.size(); i += 2) {
        if (b[i] != 0 || b[i + 1] != 0) { signal = true; break; }
    }
    return signal;
}

}  // namespace

int main() {
    const fs::path dir = "/tmp/mich_export_check";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);

    auto e = std::make_unique<mich::Engine>();
    e->prepare(48000.0);
    e->setProjectDirectory(dir.string());
    std::string error;
    if (!e->openLastProject(error)) return fail(error.c_str());
    e->setTempo(240.0f);
    e->setPatternLength(2);
    e->setParam(0, mich::pid::Atk, 0.0f);
    e->setParam(0, mich::pid::Dec, 0.2f);
    e->setParam(0, mich::pid::Sus, 0.4f);
    e->setParam(0, mich::pid::Rel, 0.1f);
    e->setParam(0, mich::pid::Cut, 0.9f);
    e->setMasterVolume(0.8f);

    const fs::path wav = dir / "pattern.wav";
    if (!e->exportWav(wav.string(), false, error))
        return fail(error.c_str());
    const uint64_t patternFrames = 2u * 3000u + 96000u;
    if (!checkWav(wav, patternFrames)) return fail("pattern wav content");
    const fs::path ogv = dir / "pattern.ogg";
    if (!e->exportOgg(ogv.string(), false, error))
        return fail(error.c_str());
    if (!checkOgg(ogv)) return fail("pattern ogg content");

    // Make every song slot one step, then export the full 16-slot chain.
    for (int i = 0; i < mich::Engine::kPatternCount; ++i) {
        e->selectPattern(i);
        e->setPatternLength(1);
    }
    if (!e->saveProjectCurrent(error)) return fail(error.c_str());
    const fs::path song = dir / "song.wav";
    if (!e->exportWav(song.string(), true, error))
        return fail(error.c_str());
    const uint64_t songFrames = 16u * 3000u + 96000u;
    if (!checkWav(song, songFrames)) return fail("song wav content");
    const fs::path songOgg = dir / "song.ogg";
    if (!e->exportOgg(songOgg.string(), true, error))
        return fail(error.c_str());
    if (!checkOgg(songOgg)) return fail("song ogg content");

    const auto patSize = fs::file_size(wav);
    const auto songSize = fs::file_size(song);
    const auto oggSize = fs::file_size(ogv);
    std::printf("pattern %llu bytes, song %llu bytes, ogg %llu bytes\n",
                (unsigned long long)patSize, (unsigned long long)songSize,
                (unsigned long long)oggSize);
    if (!std::getenv("MICH_KEEP_EXPORT")) fs::remove_all(dir, ec);
    std::printf("OK: WAV and OGG pattern/song export\n");
    return 0;
}
