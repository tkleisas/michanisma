#pragma once

// Shared building blocks for the time-based effects.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mich::dsp {

constexpr float kPi = 3.14159265358979323846f;

inline float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

struct DelayLine {
    std::vector<float> buf;
    int write = 0;

    void resize(int n) {
        buf.assign(size_t(std::max(2, n)), 0.0f);
        write = 0;
    }
    void reset() {
        std::fill(buf.begin(), buf.end(), 0.0f);
        write = 0;
    }
    int size() const { return int(buf.size()); }

    void push(float x) {
        buf[size_t(write)] = x;
        if (++write >= size()) write = 0;
    }

    float read(float delay) const {
        const int n = size();
        float pos = float(write) - delay;
        while (pos < 0.0f) pos += float(n);
        const int i0 = int(pos) % n;
        const int i1 = (i0 + 1) % n;
        const float f = pos - std::floor(pos);
        return buf[size_t(i0)] + (buf[size_t(i1)] - buf[size_t(i0)]) * f;
    }

    float readAt(int delay) const {
        const int n = size();
        int i = (write - delay) % n;
        if (i < 0) i += n;
        return buf[size_t(i)];
    }
};

struct Allpass {
    std::vector<float> buf;
    int idx = 0;

    void resize(int n) {
        buf.assign(size_t(std::max(2, n)), 0.0f);
        idx = 0;
    }
    void reset() {
        std::fill(buf.begin(), buf.end(), 0.0f);
        idx = 0;
    }

    float process(float x, float g) {
        // Standard Schroeder allpass: unity magnitude, no DC build-up.
        const float delayed = buf[size_t(idx)];
        const float y = -g * x + delayed;
        buf[size_t(idx)] = x + g * y;
        if (++idx >= int(buf.size())) idx = 0;
        return y;
    }
};

struct Comb {
    std::vector<float> buf;
    int idx = 0;
    float store = 0.0f;

    void resize(int n) {
        buf.assign(size_t(std::max(2, n)), 0.0f);
        idx = 0;
        store = 0.0f;
    }
    void reset() {
        std::fill(buf.begin(), buf.end(), 0.0f);
        idx = 0;
        store = 0.0f;
    }

    float process(float x, float feedback, float damp) {
        const float y = buf[size_t(idx)];
        store = y * (1.0f - damp) + store * damp;
        buf[size_t(idx)] = x + store * feedback;
        if (++idx >= int(buf.size())) idx = 0;
        return y;
    }
};

struct Svf {
    float ic1 = 0.0f, ic2 = 0.0f;
    void reset() { ic1 = ic2 = 0.0f; }

    float lowpass(float x, float g, float k) {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }

    float bandpass(float x, float g, float k) {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v1;
    }
};

struct OnePole {
    float z = 0.0f;
    void reset() { z = 0.0f; }
    float process(float x, float coef) {
        z += (x - z) * coef;
        return z;
    }
};

struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() { z1 = z2 = 0.0f; }

    float process(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void normalize(float a0) {
        const float inv = 1.0f / a0;
        b0 *= inv;
        b1 *= inv;
        b2 *= inv;
        a1 *= inv;
        a2 *= inv;
    }

    void lowShelf(float sr, float f, float gainDb) {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w = 2.0f * kPi * f / sr;
        const float c = std::cos(w);
        const float s = std::sin(w);
        const float alpha = s * 0.5f * std::sqrt(2.0f);
        const float beta = 2.0f * std::sqrt(A) * alpha;
        b0 = A * ((A + 1.0f) - (A - 1.0f) * c + beta);
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * c);
        b2 = A * ((A + 1.0f) - (A - 1.0f) * c - beta);
        float a0 = (A + 1.0f) + (A - 1.0f) * c + beta;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * c);
        a2 = (A + 1.0f) + (A - 1.0f) * c - beta;
        normalize(a0);
    }

    void highShelf(float sr, float f, float gainDb) {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w = 2.0f * kPi * f / sr;
        const float c = std::cos(w);
        const float s = std::sin(w);
        const float alpha = s * 0.5f * std::sqrt(2.0f);
        const float beta = 2.0f * std::sqrt(A) * alpha;
        b0 = A * ((A + 1.0f) + (A - 1.0f) * c + beta);
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c);
        b2 = A * ((A + 1.0f) + (A - 1.0f) * c - beta);
        float a0 = (A + 1.0f) - (A - 1.0f) * c + beta;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * c);
        a2 = (A + 1.0f) - (A - 1.0f) * c - beta;
        normalize(a0);
    }

    void peak(float sr, float f, float q, float gainDb) {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w = 2.0f * kPi * f / sr;
        const float c = std::cos(w);
        const float s = std::sin(w);
        const float alpha = s / (2.0f * q);
        b0 = 1.0f + alpha * A;
        b1 = -2.0f * c;
        b2 = 1.0f - alpha * A;
        float a0 = 1.0f + alpha / A;
        a1 = -2.0f * c;
        a2 = 1.0f - alpha / A;
        normalize(a0);
    }
};

// Two-grain overlap-add pitch shifter. A grain is spawned every half
// grain length and reads the ring buffer at `rate` times the write speed.
// rate 2.0 = one octave up, 0.5 = one octave down.
struct PitchShifter {
    std::vector<float> buf;
    int write = 0;
    int grainLen = 2048;
    int spawn = 0;
    float rate = 2.0f;

    struct Grain {
        bool active = false;
        int age = 0;
        float start = 0.0f;
        float rate = 1.0f;
    };
    Grain grains[3];

    void prepare(int maxSamples, int len) {
        buf.assign(size_t(std::max(8, maxSamples)), 0.0f);
        grainLen = std::max(64, len);
        write = 0;
        spawn = 0;
        for (auto& g : grains) g = Grain{};
    }

    void reset() {
        std::fill(buf.begin(), buf.end(), 0.0f);
        write = 0;
        spawn = 0;
        for (auto& g : grains) g = Grain{};
    }

    void setRate(float r) { rate = std::clamp(r, 0.25f, 4.0f); }

    float readAt(float pos) const {
        const int n = int(buf.size());
        float p = pos;
        while (p < 0.0f) p += float(n);
        while (p >= float(n)) p -= float(n);
        const int i0 = int(p) % n;
        const int i1 = (i0 + 1) % n;
        const float f = p - std::floor(p);
        return buf[size_t(i0)] + (buf[size_t(i1)] - buf[size_t(i0)]) * f;
    }

    float process(float x) {
        buf[size_t(write)] = x;

        if (--spawn <= 0) {
            Grain* g = &grains[0];
            for (auto& c : grains)
                if (!c.active || c.age > g->age) g = &c;
            g->active = true;
            g->age = 0;
            g->rate = rate;
            g->start = float(write) - float(grainLen) * rate;
            spawn = grainLen / 2;
        }

        float y = 0.0f;
        const float invLen = 1.0f / float(grainLen);
        for (auto& g : grains) {
            if (!g.active) continue;
            if (g.age >= grainLen) {
                g.active = false;
                continue;
            }
            const float w = 0.5f - 0.5f * std::cos(
                2.0f * kPi * float(g.age) * invLen);
            y += readAt(g.start + float(g.age) * g.rate) * w;
            ++g.age;
        }

        if (++write >= int(buf.size())) write = 0;
        return y * 0.9f;
    }
};

inline void hadamard8(float* v) {
    for (int step = 1; step < 8; step <<= 1) {
        for (int i = 0; i < 8; i += step << 1) {
            for (int j = 0; j < step; ++j) {
                const float a = v[i + j];
                const float b = v[i + j + step];
                v[i + j] = a + b;
                v[i + j + step] = a - b;
            }
        }
    }
    constexpr float kNorm = 0.35355339059f;  // 1/sqrt(8)
    for (int i = 0; i < 8; ++i) v[i] *= kNorm;
}

}  // namespace mich::dsp
