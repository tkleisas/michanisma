// Host check for the WAV/AIFF decoder used by sample import.

#include "mich/io/audio_file.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <vector>

namespace {

void writeWav(const char* path, int rate, const std::vector<int16_t>& pcm) {
    std::ofstream f(path, std::ios::binary);
    auto u32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f.write("RIFF", 4);
    u32(36 + uint32_t(pcm.size() * 2));
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    u32(16);
    u16(1);
    u16(1);
    u32(uint32_t(rate));
    u32(uint32_t(rate * 2));
    u16(2);
    u16(16);
    f.write("data", 4);
    u32(uint32_t(pcm.size() * 2));
    f.write(reinterpret_cast<const char*>(pcm.data()),
            std::streamsize(pcm.size() * 2));
}

void writeExtended80(std::ofstream& f, double value) {
    int exp = 0;
    const double m = std::frexp(value, &exp);   // value = m * 2^exp
    const uint64_t mant = uint64_t(std::ldexp(m, 64));
    const uint16_t se = uint16_t(16383 + exp - 1);
    f.put(char(se >> 8));
    f.put(char(se & 0xff));
    for (int i = 7; i >= 0; --i) f.put(char((mant >> (i * 8)) & 0xff));
}

void be32(std::ofstream& f, uint32_t v) {
    f.put(char(v >> 24));
    f.put(char((v >> 16) & 0xff));
    f.put(char((v >> 8) & 0xff));
    f.put(char(v & 0xff));
}

void be16(std::ofstream& f, uint16_t v) {
    f.put(char(v >> 8));
    f.put(char(v & 0xff));
}

void writeAiff(const char* path, int rate, const std::vector<int16_t>& pcm,
               int frames, int channels) {
    std::ofstream f(path, std::ios::binary);
    const uint32_t dataBytes = uint32_t(pcm.size() * 2);
    f.write("FORM", 4);
    be32(f, 4 + 26 + 16 + dataBytes);
    f.write("AIFF", 4);

    f.write("COMM", 4);
    be32(f, 18);
    be16(f, uint16_t(channels));
    be32(f, uint32_t(frames));
    be16(f, 16);
    writeExtended80(f, double(rate));

    f.write("SSND", 4);
    be32(f, 8 + dataBytes);
    be32(f, 0);
    be32(f, 0);
    for (int16_t v : pcm) be16(f, uint16_t(v));
}

}  // namespace

int main() {
    const char* wavPath = "/tmp/mich_test.wav";
    const char* aiffPath = "/tmp/mich_test.aiff";

    std::vector<int16_t> wavPcm(100);
    for (int i = 0; i < 100; ++i) {
        const double v = 0.5 * std::sin(2.0 * 3.141592653589793 * 440.0 * i / 48000.0);
        wavPcm[size_t(i)] = int16_t(std::lround(v * 32767.0));
    }
    writeWav(wavPath, 48000, wavPcm);

    // 50 stereo frames, L = +0.5, R = 0.0 -> mono 0.25.
    std::vector<int16_t> aiffPcm;
    for (int i = 0; i < 50; ++i) {
        aiffPcm.push_back(int16_t(16383));
        aiffPcm.push_back(0);
    }
    writeAiff(aiffPath, 44100, aiffPcm, 50, 2);

    std::vector<float> data;
    int rate = 0;
    std::string error;

    if (!mich::loadAudioFile(wavPath, data, rate, error)) {
        std::fprintf(stderr, "WAV failed: %s\n", error.c_str());
        return 1;
    }
    if (rate != 48000 || data.size() != 100) {
        std::fprintf(stderr, "WAV mismatch: rate %d frames %zu\n", rate, data.size());
        return 1;
    }
    if (std::fabs(data[1] - float(wavPcm[1]) / 32768.0f) > 0.0001f) {
        std::fprintf(stderr, "WAV sample mismatch\n");
        return 1;
    }

    if (!mich::loadAudioFile(aiffPath, data, rate, error)) {
        std::fprintf(stderr, "AIFF failed: %s\n", error.c_str());
        return 1;
    }
    if (rate != 44100 || data.size() != 50) {
        std::fprintf(stderr, "AIFF mismatch: rate %d frames %zu\n", rate, data.size());
        return 1;
    }
    if (std::fabs(data[0] - 0.25f) > 0.001f) {
        std::fprintf(stderr, "AIFF mono mix mismatch: %.4f\n", data[0]);
        return 1;
    }

    std::printf("OK: WAV 48k/100 frames, AIFF 44.1k/50 frames mono mix\n");
    return 0;
}
