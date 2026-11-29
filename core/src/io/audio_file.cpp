#include "mich/io/audio_file.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>

namespace mich {
namespace {

uint16_t rd16le(const uint8_t* p) {
    return uint16_t(uint16_t(p[0]) | (uint16_t(p[1]) << 8));
}
uint32_t rd32le(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) |
           (uint32_t(p[3]) << 24);
}
uint16_t rd16be(const uint8_t* p) {
    return uint16_t((uint16_t(p[0]) << 8) | uint16_t(p[1]));
}
uint32_t rd32be(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

float pcm24le(const uint8_t* s) {
    const int32_t v = (int32_t(s[0]) << 8) | (int32_t(s[1]) << 16) |
                      (int32_t(s[2]) << 24);
    return float(v) / 8388608.0f;
}
float pcm24be(const uint8_t* s) {
    const int32_t v = (int32_t(s[0]) << 24) | (int32_t(s[1]) << 16) |
                      (int32_t(s[2]) << 8);
    return float(v) / 8388608.0f;
}

bool readFile(const std::string& path, std::vector<uint8_t>& buf,
              std::string& error) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) {
        error = "cannot open file";
        return false;
    }
    const std::streamoff size = f.tellg();
    if (size <= 0) {
        error = "empty file";
        return false;
    }
    if (size > 256ll * 1024 * 1024) {
        error = "file too large";
        return false;
    }
    buf.resize(size_t(size));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(buf.data()), size)) {
        error = "read failed";
        return false;
    }
    return true;
}

void master(std::vector<float>& out) {
    float peak = 0.0f;
    for (float s : out) peak = std::max(peak, std::fabs(s));
    if (peak > 0.999f) {
        const float g = 0.95f / peak;
        for (float& s : out) s *= g;
    }
}

double readExtended80(const uint8_t* p) {
    const uint16_t se = rd16be(p);
    const int exp = se & 0x7FFF;
    const uint64_t mant = (uint64_t(rd32be(p + 2)) << 32) | rd32be(p + 6);
    double v = std::ldexp(double(mant), exp - 16383 - 63);
    if (se & 0x8000) v = -v;
    return v;
}

bool parseWav(const std::vector<uint8_t>& d, std::vector<float>& out,
              int& rate, std::string& error) {
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 ||
        std::memcmp(d.data() + 8, "WAVE", 4) != 0) {
        return false;
    }

    int format = 0, channels = 0, bits = 0;
    int sampleRate = 0;
    size_t dataOff = 0, dataSize = 0;

    size_t pos = 12;
    while (pos + 8 <= d.size()) {
        const uint8_t* id = d.data() + pos;
        const uint32_t csize = rd32le(d.data() + pos + 4);
        const uint8_t* body = d.data() + pos + 8;
        const size_t bodyAvail = d.size() - (pos + 8);

        if (std::memcmp(id, "fmt ", 4) == 0 && csize >= 16 &&
            csize <= bodyAvail) {
            format = rd16le(body);
            channels = rd16le(body + 2);
            sampleRate = int(rd32le(body + 4));
            bits = rd16le(body + 14);
            if (format == 0xFFFE && csize >= 26)
                format = rd16le(body + 24);
        } else if (std::memcmp(id, "data", 4) == 0) {
            dataOff = pos + 8;
            dataSize = std::min<size_t>(csize, bodyAvail);
            break;
        }

        pos += 8 + size_t(csize) + (csize & 1u);
    }

    if (channels <= 0 || sampleRate <= 0 || bits <= 0) {
        error = "bad WAV format";
        return false;
    }
    if (format != 1 && format != 3) {
        error = "unsupported WAV encoding";
        return false;
    }
    if (bits != 8 && bits != 16 && bits != 24 && bits != 32) {
        error = "unsupported WAV bit depth";
        return false;
    }
    if (format == 3 && bits != 32) {
        error = "unsupported float WAV";
        return false;
    }
    if (dataOff == 0 || dataSize == 0) {
        error = "WAV has no audio data";
        return false;
    }

    const int bytes = bits / 8;
    const size_t frameBytes = size_t(channels) * size_t(bytes);
    const size_t frames = dataSize / frameBytes;
    if (frames == 0) {
        error = "WAV is empty";
        return false;
    }

    out.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        float sum = 0.0f;
        for (int c = 0; c < channels; ++c) {
            const uint8_t* s = d.data() + dataOff + (i * size_t(channels) + size_t(c)) * size_t(bytes);
            float v = 0.0f;
            if (format == 3) {
                float f;
                std::memcpy(&f, s, 4);
                v = f;
            } else if (bits == 8) {
                v = (int(s[0]) - 128) / 128.0f;
            } else if (bits == 16) {
                v = float(int16_t(rd16le(s))) / 32768.0f;
            } else if (bits == 24) {
                v = pcm24le(s);
            } else {
                v = float(int32_t(rd32le(s))) / 2147483648.0f;
            }
            sum += v;
        }
        out[i] = sum / float(channels);
    }

    rate = sampleRate;
    master(out);
    return true;
}

bool parseAiff(const std::vector<uint8_t>& d, std::vector<float>& out,
               int& rate, std::string& error) {
    if (d.size() < 12 || std::memcmp(d.data(), "FORM", 4) != 0 ||
        std::memcmp(d.data() + 8, "AIFF", 4) != 0) {
        return false;
    }

    int channels = 0, bits = 0, sampleRate = 0;
    uint32_t declaredFrames = 0;
    size_t dataOff = 0, dataSize = 0;

    size_t pos = 12;
    while (pos + 8 <= d.size()) {
        const uint8_t* id = d.data() + pos;
        const uint32_t csize = rd32be(d.data() + pos + 4);
        const uint8_t* body = d.data() + pos + 8;
        const size_t bodyAvail = d.size() - (pos + 8);

        if (std::memcmp(id, "COMM", 4) == 0 && csize >= 18 &&
            csize <= bodyAvail) {
            channels = rd16be(body);
            declaredFrames = rd32be(body + 2);
            bits = rd16be(body + 6);
            sampleRate = int(std::lround(readExtended80(body + 8)));
        } else if (std::memcmp(id, "SSND", 4) == 0 && csize >= 8 &&
                   csize <= bodyAvail) {
            const uint32_t offset = rd32be(body);
            dataOff = pos + 8 + 8 + offset;
            dataSize = csize - 8 - offset;
        }

        pos += 8 + size_t(csize) + (csize & 1u);
    }

    if (channels <= 0 || sampleRate <= 0 || bits <= 0) {
        error = "bad AIFF format";
        return false;
    }
    if (bits != 8 && bits != 16 && bits != 24 && bits != 32) {
        error = "unsupported AIFF bit depth";
        return false;
    }
    if (dataOff == 0 || dataSize == 0) {
        error = "AIFF has no audio data";
        return false;
    }

    const int bytes = bits / 8;
    const size_t frameBytes = size_t(channels) * size_t(bytes);
    const size_t available = std::min<size_t>(dataSize / frameBytes, declaredFrames);
    if (available == 0) {
        error = "AIFF is empty";
        return false;
    }

    out.resize(available);
    for (size_t i = 0; i < available; ++i) {
        float sum = 0.0f;
        for (int c = 0; c < channels; ++c) {
            const uint8_t* s = d.data() + dataOff + (i * size_t(channels) + size_t(c)) * size_t(bytes);
            float v = 0.0f;
            if (bits == 8) {
                v = float(int8_t(s[0])) / 128.0f;
            } else if (bits == 16) {
                v = float(int16_t(rd16be(s))) / 32768.0f;
            } else if (bits == 24) {
                v = pcm24be(s);
            } else {
                v = float(int32_t(rd32be(s))) / 2147483648.0f;
            }
            sum += v;
        }
        out[i] = sum / float(channels);
    }

    rate = sampleRate;
    master(out);
    return true;
}

}  // namespace

bool loadAudioFile(const std::string& path, std::vector<float>& out,
                   int& sampleRate, std::string& error) {
    out.clear();
    sampleRate = 0;
    error.clear();

    std::vector<uint8_t> bytes;
    if (!readFile(path, bytes, error)) return false;

    if (bytes.size() >= 12 && std::memcmp(bytes.data(), "RIFF", 4) == 0) {
        if (parseWav(bytes, out, sampleRate, error)) return true;
    } else if (bytes.size() >= 12 && std::memcmp(bytes.data(), "FORM", 4) == 0) {
        if (parseAiff(bytes, out, sampleRate, error)) return true;
    }
    if (error.empty()) error = "unsupported audio file";
    return false;
}

}  // namespace mich
