// Offline WAV export. A private engine clone renders the current project,
// so the live engine and its transport are never disturbed.

#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace mich {
namespace {

void put16(std::ofstream& f, uint16_t v) {
    char b[2] = {char(v & 0xFF), char((v >> 8) & 0xFF)};
    f.write(b, 2);
}

void put32(std::ofstream& f, uint32_t v) {
    char b[4] = {char(v & 0xFF), char((v >> 8) & 0xFF),
                 char((v >> 16) & 0xFF), char((v >> 24) & 0xFF)};
    f.write(b, 4);
}

void putHeader(std::ofstream& f, uint32_t dataBytes) {
    f.write("RIFF", 4);
    put32(f, 36u + dataBytes);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    put32(f, 16);
    put16(f, 1);       // PCM
    put16(f, 2);       // stereo
    put32(f, 48000);
    put32(f, 48000u * 2u * 2u);
    put16(f, 4);       // block align
    put16(f, 16);      // bits
    f.write("data", 4);
    put32(f, dataBytes);
}

}  // namespace

bool Engine::exportWav(const std::string& path, bool song, std::string& error) {
    if (path.empty()) {
        error = "empty export path";
        return false;
    }
    if (!saveProjectCurrent(error)) return false;

    auto renderer = std::make_unique<Engine>();
    renderer->prepare(48000.0);
    std::string loadError;
    if (!renderer->loadProject(m_projectPath, loadError)) {
        error = loadError;
        return false;
    }
    // Apply the queued pattern before song-mode selection captures it.
    float scratch[2 * 64] = {};
    renderer->render(scratch, 64, 2);

    int steps = 0;
    if (song) {
        renderer->setSongMode(true);
        for (int i = 0; i < kSongSlots; ++i) {
            const int pattern = renderer->songSlot(i);
            steps += std::clamp(m_patterns[pattern].length, 1, kSteps);
        }
    } else {
        renderer->setSongMode(false);
        steps = std::clamp(renderer->patternLength(), 1, kSteps);
    }
    if (steps <= 0) {
        error = "nothing to export";
        return false;
    }

    const float bpm = std::clamp(renderer->tempo(), 20.0f, 300.0f);
    const int stepSamples = std::max(
        1, int(48000.0 * 60.0 / double(bpm) / 4.0));
    const uint64_t musicFrames = uint64_t(steps) * uint64_t(stepSamples);
    const uint64_t tailFrames = 48000u * 2u;
    const uint64_t totalFrames = musicFrames + tailFrames;
    const uint64_t dataBytes = totalFrames * 2u * 2u;

    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        error = "cannot write wav";
        return false;
    }
    putHeader(f, uint32_t(std::min<uint64_t>(dataBytes, 0xFFFFFFFFu)));

    std::vector<float> buf(4096 * 2);
    uint64_t left = musicFrames;
    renderer->setPlaying(true);
    while (left > 0) {
        const int frames = int(std::min<uint64_t>(left, 4096));
        renderer->render(buf.data(), frames, 2);
        for (int i = 0; i < frames * 2; ++i) {
            const float v = std::clamp(buf[size_t(i)], -1.0f, 1.0f);
            const int16_t s = int16_t(std::lround(v * 32767.0f));
            put16(f, uint16_t(s));
        }
        left -= uint64_t(frames);
    }

    renderer->setPlaying(false);
    uint64_t tail = tailFrames;
    while (tail > 0) {
        const int frames = int(std::min<uint64_t>(tail, 4096));
        renderer->render(buf.data(), frames, 2);
        for (int i = 0; i < frames * 2; ++i) {
            const float v = std::clamp(buf[size_t(i)], -1.0f, 1.0f);
            const int16_t s = int16_t(std::lround(v * 32767.0f));
            put16(f, uint16_t(s));
        }
        tail -= uint64_t(frames);
    }

    if (!f.good()) {
        error = "wav write failed";
        return false;
    }
    f.seekp(4, std::ios::beg);
    put32(f, uint32_t(std::min<uint64_t>(36u + dataBytes, 0xFFFFFFFFu)));
    f.seekp(40, std::ios::beg);
    put32(f, uint32_t(std::min<uint64_t>(dataBytes, 0xFFFFFFFFu)));
    f.close();
    return true;
}

}  // namespace mich

// OGG Vorbis export, using the bundled libogg/libvorbis. Same offline
// engine clone and length rules as the WAV path.
#include <vorbis/vorbisenc.h>

namespace mich {
namespace {

struct VorbisState {
    vorbis_info vi{};
    vorbis_comment vc{};
    vorbis_dsp_state vd{};
    vorbis_block vb{};
    ogg_stream_state os{};
    bool info = false;
    bool comment = false;
    bool dsp = false;
    bool block = false;
    bool stream = false;

    ~VorbisState() {
        if (block) vorbis_block_clear(&vb);
        if (dsp) vorbis_dsp_clear(&vd);
        if (stream) ogg_stream_clear(&os);
        if (comment) vorbis_comment_clear(&vc);
        if (info) vorbis_info_clear(&vi);
    }
};

}  // namespace

bool Engine::exportOgg(const std::string& path, bool song, std::string& error) {
    if (path.empty()) {
        error = "empty export path";
        return false;
    }
    if (!saveProjectCurrent(error)) return false;

    auto renderer = std::make_unique<Engine>();
    renderer->prepare(48000.0);
    std::string loadError;
    if (!renderer->loadProject(m_projectPath, loadError)) {
        error = loadError;
        return false;
    }
    float scratch[2 * 64] = {};
    renderer->render(scratch, 64, 2);

    int steps = 0;
    if (song) {
        renderer->setSongMode(true);
        for (int i = 0; i < kSongSlots; ++i) {
            const int pattern = renderer->songSlot(i);
            steps += std::clamp(m_patterns[pattern].length, 1, kSteps);
        }
    } else {
        renderer->setSongMode(false);
        steps = std::clamp(renderer->patternLength(), 1, kSteps);
    }
    if (steps <= 0) {
        error = "nothing to export";
        return false;
    }

    const float bpm = std::clamp(renderer->tempo(), 20.0f, 300.0f);
    const int stepSamples = std::max(
        1, int(48000.0 * 60.0 / double(bpm) / 4.0));
    const uint64_t musicFrames = uint64_t(steps) * uint64_t(stepSamples);
    const uint64_t tailFrames = 48000u * 2u;

    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        error = "cannot write ogg";
        return false;
    }

    VorbisState s;
    vorbis_info_init(&s.vi);
    s.info = true;
    if (vorbis_encode_init_vbr(&s.vi, 2, 48000, 0.5f) != 0) {
        error = "vorbis encoder init failed";
        return false;
    }
    vorbis_comment_init(&s.vc);
    s.comment = true;
    vorbis_comment_add_tag(&s.vc, "ENCODER", "Michanisma");
    if (vorbis_analysis_init(&s.vd, &s.vi) != 0) {
        error = "vorbis analysis init failed";
        return false;
    }
    s.dsp = true;
    if (vorbis_block_init(&s.vd, &s.vb) != 0) {
        error = "vorbis block init failed";
        return false;
    }
    s.block = true;
    if (ogg_stream_init(&s.os, 0x4d494348u) != 0) {
        error = "ogg stream init failed";
        return false;
    }
    s.stream = true;

    auto writePage = [&](ogg_page& page) {
        f.write(reinterpret_cast<const char*>(page.header), page.header_len);
        f.write(reinterpret_cast<const char*>(page.body), page.body_len);
        return f.good();
    };
    auto pump = [&]() {
        while (vorbis_analysis_blockout(&s.vd, &s.vb) == 1) {
            vorbis_analysis(&s.vb, nullptr);
            vorbis_bitrate_addblock(&s.vb);
            ogg_packet op;
            while (vorbis_bitrate_flushpacket(&s.vd, &op)) {
                ogg_stream_packetin(&s.os, &op);
                ogg_page page;
                while (ogg_stream_pageout(&s.os, &page)) {
                    if (!writePage(page)) return false;
                }
            }
        }
        return true;
    };

    ogg_packet head{}, comment{}, code{};
    if (vorbis_analysis_headerout(&s.vd, &s.vc, &head, &comment, &code) != 0) {
        error = "vorbis headers failed";
        return false;
    }
    ogg_stream_packetin(&s.os, &head);
    ogg_stream_packetin(&s.os, &comment);
    ogg_stream_packetin(&s.os, &code);
    ogg_page page;
    while (ogg_stream_flush(&s.os, &page)) {
        if (!writePage(page)) {
            error = "ogg write failed";
            return false;
        }
    }

    std::vector<float> buf(4096 * 2);
    uint64_t left = musicFrames;
    renderer->setPlaying(true);
    while (left > 0) {
        const int frames = int(std::min<uint64_t>(left, 4096));
        renderer->render(buf.data(), frames, 2);
        float** pcm = vorbis_analysis_buffer(&s.vd, frames);
        if (!pcm) {
            error = "vorbis buffer failed";
            return false;
        }
        for (int i = 0; i < frames; ++i) {
            pcm[0][i] = buf[size_t(i) * 2];
            pcm[1][i] = buf[size_t(i) * 2 + 1];
        }
        vorbis_analysis_wrote(&s.vd, frames);
        if (!pump()) {
            error = "ogg write failed";
            return false;
        }
        left -= uint64_t(frames);
    }

    renderer->setPlaying(false);
    uint64_t tail = tailFrames;
    while (tail > 0) {
        const int frames = int(std::min<uint64_t>(tail, 4096));
        renderer->render(buf.data(), frames, 2);
        float** pcm = vorbis_analysis_buffer(&s.vd, frames);
        if (!pcm) {
            error = "vorbis buffer failed";
            return false;
        }
        for (int i = 0; i < frames; ++i) {
            pcm[0][i] = buf[size_t(i) * 2];
            pcm[1][i] = buf[size_t(i) * 2 + 1];
        }
        vorbis_analysis_wrote(&s.vd, frames);
        if (!pump()) {
            error = "ogg write failed";
            return false;
        }
        tail -= uint64_t(frames);
    }

    vorbis_analysis_wrote(&s.vd, 0);
    if (!pump()) {
        error = "ogg final write failed";
        return false;
    }
    if (!f.good()) {
        error = "ogg write failed";
        return false;
    }
    return true;
}

}  // namespace mich
