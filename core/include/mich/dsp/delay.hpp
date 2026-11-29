#pragma once

// Ten-algorithm stereo delay.
//
//   DIGITAL    clean interpolated delay with tone and feedback
//   TAPE       wow/flutter, saturation and head-bump EQ
//   BBD        dark bucket-brigade emulation with clock noise
//   PINGPONG   alternating left/right cross-feedback
//   MULTITAP   four rhythmic taps with alternating pan
//   REVERSE    reversed grains
//   DIFFUSE    allpass diffusion smears every repeat
//   PITCH      pitch-shifted feedback (crystal/octave)
//   DUB        resonant filter and drive in the feedback loop
//   SYNC       tempo-locked divisions with ducking
//
// All buffers are allocated in prepare(); process() never allocates.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "mich/dsp/common.hpp"

namespace mich::dsp {

enum class DelayType : int {
    Digital = 0, Tape, Bbd, PingPong, Multitap,
    Reverse, Diffuse, Pitch, Dub, Sync, Count
};
inline constexpr int kDelayTypeCount = int(DelayType::Count);

struct DelayParams {
    int type = 0;
    float time = 0.35f;
    float feedback = 0.35f;
    float tone = 0.70f;
    float mod = 0.0f;
    float ret = 0.60f;
};

class Delay {
public:
    static float timeSeconds(int type, float t) {
        t = clamp01(t);
        switch (DelayType(std::clamp(type, 0, kDelayTypeCount - 1))) {
            case DelayType::Tape: return 0.020f * std::pow(45.0f, t);
            case DelayType::Bbd: return 0.006f * std::pow(55.0f, t);
            case DelayType::Multitap: return 0.040f * std::pow(28.0f, t);
            case DelayType::Reverse: return 0.050f * std::pow(22.0f, t);
            default: return 0.015f * std::pow(80.0f, t);
        }
    }

    static int syncIndex(float t) {
        return std::clamp(int(std::lround(clamp01(t) * 11.0f)), 0, 11);
    }

    static float syncMultiplier(int idx) {
        static const float kDiv[12] = {0.25f, 0.333333f, 0.5f, 0.75f,
                                       0.666667f, 1.0f, 1.5f, 1.333333f,
                                       2.0f, 3.0f, 4.0f, 8.0f};
        return kDiv[std::clamp(idx, 0, 11)];
    }

    static const char* syncLabel(int idx) {
        static const char* const kLabels[12] = {
            "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4",
            "1/4D", "1/2T", "1/2", "1/2D", "1/1", "2/1"};
        return kLabels[std::clamp(idx, 0, 11)];
    }

    static int pitchSemis(float mod) {
        static const int kSemis[6] = {-12, -7, 0, 5, 7, 12};
        return kSemis[std::clamp(int(std::lround(clamp01(mod) * 5.0f)),
                                 0, 5)];
    }

    int type() const { return m_type; }

    void prepare(double sampleRate) {
        m_sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
        const float scale = float(m_sr / 44100.0);

        m_lineL.assign(kCap, 0.0f);
        m_lineR.assign(kCap, 0.0f);

        static const int kAp[4] = {113, 173, 257, 337};
        for (int i = 0; i < 4; ++i) {
            m_apL[i].resize(std::max(8, int(float(kAp[i]) * scale)));
            m_apR[i].resize(std::max(8, int(float(kAp[i] + 19) * scale)));
        }

        m_pitchL.prepare(8192, 2048);
        m_pitchR.prepare(8192, 2048);

        m_bumpLoL.lowShelf(float(m_sr), 90.0f, 2.5f);
        m_bumpHiL.highShelf(float(m_sr), 7000.0f, -2.0f);
        m_bumpLoR = m_bumpLoL;
        m_bumpHiR = m_bumpHiL;

        m_type = 0;
        m_pending = -1;
        m_fade = 1.0f;
        m_fadeDir = 0;
        m_fresh = true;
        resetState();
        m_curDelayL = m_curDelayR = 0.0f;
        m_curRet = 0.6f;
    }

    void reset() {
        resetState();
        m_type = 0;
        m_pending = -1;
        m_fade = 1.0f;
        m_fadeDir = 0;
        m_fresh = true;
        m_curDelayL = m_curDelayR = 0.0f;
        m_curRet = 0.6f;
    }

    void setTempo(float bpm) {
        m_bpm = std::clamp(bpm, 20.0f, 400.0f);
    }

    void process(float* outL, float* outR,
                 const float* inL, const float* inR, int frames,
                 const DelayParams& p) {
        if (frames <= 0 || m_lineL.empty()) return;
        const int want = std::clamp(p.type, 0, kDelayTypeCount - 1);

        if (m_fresh) {
            m_type = want;
            m_fresh = false;
            resetState();
        }

        if (want == m_type) {
            if (m_fadeDir < 0) {
                m_pending = -1;
                m_fadeDir = 1;
            }
        } else if (want != m_pending) {
            m_pending = want;
            m_fadeDir = -1;
        }

        float fade = m_fade;
        float fadeTarget = m_fade;
        bool switchAfter = false;
        if (m_fadeDir < 0) {
            fadeTarget = m_fade - float(frames) / float(0.025 * m_sr);
            if (fadeTarget <= 0.0f) {
                fadeTarget = 0.0f;
                switchAfter = true;
            }
        } else if (m_fadeDir > 0) {
            fadeTarget = m_fade + float(frames) / float(0.025 * m_sr);
            if (fadeTarget >= 1.0f) {
                fadeTarget = 1.0f;
                m_fadeDir = 0;
            }
        }
        const float fadeStep = (fadeTarget - m_fade) / float(frames);
        m_fade = fadeTarget;

        const int type = m_type;
        const float sr = float(m_sr);
        float typeGain = 1.0f;
        switch (DelayType(type)) {
            case DelayType::Tape: typeGain = 1.25f; break;
            case DelayType::Bbd: typeGain = 3.0f; break;
            case DelayType::PingPong: typeGain = 0.90f; break;
            case DelayType::Reverse: typeGain = 12.0f; break;
            case DelayType::Pitch: typeGain = 1.70f; break;
            case DelayType::Dub: typeGain = 4.0f; break;
            case DelayType::Sync: typeGain = 0.45f; break;
            default: break;
        }
        const float t = clamp01(p.time);
        const float mod = clamp01(p.mod);
        const float fb = clamp01(p.feedback) * 0.95f;
        const float ret = std::clamp(p.ret, 0.0f, 1.5f);
        m_curRet += (ret - m_curRet) * 0.05f;

        const float tone = clamp01(p.tone);
        const float toneCut = 200.0f * std::pow(90.0f, tone);
        const float toneCoef = 1.0f - std::exp(
            -2.0f * kPi * std::min(toneCut, sr * 0.45f) / sr);
        const float bbdCut = 500.0f * std::pow(16.0f, tone);
        const float bbdCoef = 1.0f - std::exp(
            -2.0f * kPi * std::min(bbdCut, sr * 0.45f) / sr);
        const float dubCut = 80.0f * std::pow(100.0f, tone);
        const float dubG = std::tan(kPi * std::min(dubCut, sr * 0.45f) / sr);
        const float dubK = 1.0f / (0.65f + mod * 16.0f);

        float targetL = 0.0f, targetR = 0.0f;
        float modOffsetL = 0.0f, modOffsetR = 0.0f;

        if (type == int(DelayType::Sync)) {
            const float quarter = 60.0f / m_bpm * sr;
            targetL = targetR = std::clamp(
                quarter * syncMultiplier(syncIndex(t)),
                64.0f, float(kCap - 8));
        } else {
            const float seconds = timeSeconds(type, t);
            targetL = std::clamp(seconds * sr, 32.0f, float(kCap - 8));
            targetR = std::clamp(targetL * 1.013f, 32.0f, float(kCap - 8));
        }

        const float smooth = type == int(DelayType::Sync) ? 0.0025f : 0.0007f;
        if (type == int(DelayType::Tape)) {
            m_wowPhase += 0.27f / sr;
            if (m_wowPhase >= 1.0f) m_wowPhase -= 1.0f;
            m_flutterPhase += 5.3f / sr;
            if (m_flutterPhase >= 1.0f) m_flutterPhase -= 1.0f;
        }
        if (type == int(DelayType::Digital) ||
            type == int(DelayType::PingPong) ||
            type == int(DelayType::Diffuse) ||
            type == int(DelayType::Pitch) ||
            type == int(DelayType::Dub)) {
            m_modPhase += 0.37f / sr;
            if (m_modPhase >= 1.0f) m_modPhase -= 1.0f;
        }

        if (type == int(DelayType::Pitch)) {
            const float rate = std::pow(
                2.0f, float(pitchSemis(mod)) / 12.0f);
            m_pitchL.setRate(rate);
            m_pitchR.setRate(rate);
        }

        for (int i = 0; i < frames; ++i) {
            m_curDelayL += (targetL - m_curDelayL) * smooth;
            m_curDelayR += (targetR - m_curDelayR) * smooth;

            const float inLv = inL[i];
            const float inRv = inR[i];

            if (type == int(DelayType::Tape)) {
                const float wow = std::sin(2.0f * kPi * m_wowPhase) *
                                  (0.0005f + 0.0015f * mod) * sr;
                const float flut = std::sin(2.0f * kPi * m_flutterPhase +
                                            1.7f) *
                                   (0.00005f + 0.00035f * mod) * sr;
                modOffsetL = wow + flut;
                modOffsetR = wow * 1.03f - flut * 0.9f;
            } else if (type == int(DelayType::Bbd)) {
                m_noise ^= m_noise << 13;
                m_noise ^= m_noise >> 17;
                m_noise ^= m_noise << 5;
                const float n = float(int32_t(m_noise)) *
                                (1.0f / 2147483648.0f);
                modOffsetL = n * (0.5f + 2.5f * mod);
                modOffsetR = n * (0.45f + 2.2f * mod) * 0.9f;
            } else if (mod > 0.0001f &&
                       (type == int(DelayType::Digital) ||
                        type == int(DelayType::PingPong) ||
                        type == int(DelayType::Diffuse))) {
                // MOD is delay modulation only where the type does not
                // already use it for pattern, interval, resonance or duck.
                const float m = std::sin(2.0f * kPi * m_modPhase) *
                                mod * 0.002f * sr;
                modOffsetL = m;
                modOffsetR = -m * 0.85f;
            } else {
                modOffsetL = modOffsetR = 0.0f;
            }

            float dL = std::max(1.0f, m_curDelayL + modOffsetL);
            float dR = std::max(1.0f, m_curDelayR + modOffsetR);
            dL = std::min(dL, float(kCap - 2));
            dR = std::min(dR, float(kCap - 2));

            float wetL = 0.0f, wetR = 0.0f;

            if (type == int(DelayType::PingPong)) {
                const float dl = readRing(m_lineL, float(m_write) - dL);
                const float dr = readRing(m_lineR, float(m_write) - dR);
                wetL = dl;
                wetR = dr;
                m_toneL += (dl - m_toneL) * toneCoef;
                m_toneR += (dr - m_toneR) * toneCoef;
                wetL = m_toneL;
                wetR = m_toneR;
                m_lineL[size_t(m_write)] = inLv + m_toneR * fb;
                m_lineR[size_t(m_write)] = inRv + m_toneL * fb;
            } else if (type == int(DelayType::Multitap)) {
                static const float kMul[3][4] = {
                    {1.0f, 0.75f, 0.50f, 0.25f},
                    {1.0f, 0.666667f, 0.333333f, 0.50f},
                    {1.0f, 0.50f, 0.25f, 0.75f}};
                const int pat = std::clamp(int(mod * 2.999f), 0, 2);
                float sl = 0.0f, sr2 = 0.0f;
                float longL = 0.0f, longR = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    const float tapL = readRing(
                        m_lineL, float(m_write) - dL * kMul[pat][k]);
                    const float tapR = readRing(
                        m_lineR, float(m_write) - dR * kMul[pat][k]);
                    const float pan = (k & 1) ? 0.72f : 0.28f;
                    sl += tapL * std::cos(pan * kPi * 0.5f);
                    sr2 += tapR * std::sin(pan * kPi * 0.5f);
                    if (k == 0) {
                        longL = tapL;
                        longR = tapR;
                    }
                }
                wetL = sl * 0.55f;
                wetR = sr2 * 0.55f;
                m_toneL += (wetL - m_toneL) * toneCoef;
                m_toneR += (wetR - m_toneR) * toneCoef;
                m_lineL[size_t(m_write)] = inLv + longL * fb;
                m_lineR[size_t(m_write)] = inRv + longR * fb;
            } else if (type == int(DelayType::Reverse)) {
                const int len = std::clamp(
                    int(dL), 64, kCap - 8);
                if (--m_revSpawn <= 0) {
                    RevGrain* g = &m_rev[0];
                    for (auto& c : m_rev)
                        if (!c.active || c.age > g->age) g = &c;
                    g->active = true;
                    g->age = 0;
                    g->len = len;
                    g->start = (m_write - 1 + kCap) % kCap;
                    m_revSpawn = std::max(1, len / 4);
                }
                float rl = 0.0f, rr = 0.0f;
                for (auto& g : m_rev) {
                    if (!g.active) continue;
                    if (g.age >= g.len) {
                        g.active = false;
                        continue;
                    }
                    const float w = 0.5f - 0.5f * std::cos(
                        2.0f * kPi * float(g.age) / float(g.len));
                    const float pos = float(g.start) - float(g.age);
                    rl += readRing(m_lineL, pos) * w;
                    rr += readRing(m_lineR, pos) * w;
                    ++g.age;
                }
                wetL = rl * 0.65f;
                wetR = rr * 0.65f;
                m_toneL += (wetL - m_toneL) * toneCoef;
                m_toneR += (wetR - m_toneR) * toneCoef;
                m_lineL[size_t(m_write)] = inLv + m_toneL * fb * 0.4f;
                m_lineR[size_t(m_write)] = inRv + m_toneR * fb * 0.4f;
            } else {
                const float dl = readRing(m_lineL, float(m_write) - dL);
                const float dr = readRing(m_lineR, float(m_write) - dR);
                wetL = dl;
                wetR = dr;

                if (type == int(DelayType::Bbd)) {
                    m_bbd1L += (dl - m_bbd1L) * bbdCoef;
                    m_bbd2L += (m_bbd1L - m_bbd2L) * bbdCoef;
                    m_bbd1R += (dr - m_bbd1R) * bbdCoef;
                    m_bbd2R += (m_bbd1R - m_bbd2R) * bbdCoef;
                    wetL = m_bbd2L;
                    wetR = m_bbd2R;
                    m_noise ^= m_noise << 13;
                    m_noise ^= m_noise >> 17;
                    m_noise ^= m_noise << 5;
                    const float n = float(int32_t(m_noise)) *
                                    (1.0f / 2147483648.0f) *
                                    (0.0002f + 0.0012f * mod);
                    wetL += n;
                    wetR -= n * 0.8f;
                    m_lineL[size_t(m_write)] =
                        std::tanh(inLv + wetL * fb);
                    m_lineR[size_t(m_write)] =
                        std::tanh(inRv + wetR * fb);
                } else if (type == int(DelayType::Tape)) {
                    wetL = m_bumpHiL.process(m_bumpLoL.process(dl));
                    wetR = m_bumpHiR.process(m_bumpLoR.process(dr));
                    m_lineL[size_t(m_write)] =
                        std::tanh(inLv + wetL * fb) * 0.92f;
                    m_lineR[size_t(m_write)] =
                        std::tanh(inRv + wetR * fb) * 0.92f;
                } else if (type == int(DelayType::Diffuse)) {
                    m_toneL += (dl - m_toneL) * toneCoef;
                    m_toneR += (dr - m_toneR) * toneCoef;
                    float fbl = m_toneL * fb;
                    float fbr = m_toneR * fb;
                    for (int k = 0; k < 4; ++k) {
                        fbl = m_apL[k].process(fbl, 0.62f);
                        fbr = m_apR[k].process(fbr, 0.62f);
                    }
                    m_lineL[size_t(m_write)] = inLv + fbl;
                    m_lineR[size_t(m_write)] = inRv + fbr;
                    wetL = m_toneL;
                    wetR = m_toneR;
                } else if (type == int(DelayType::Pitch)) {
                    m_toneL += (dl - m_toneL) * toneCoef;
                    m_toneR += (dr - m_toneR) * toneCoef;
                    const float pl = m_pitchL.process(m_toneL);
                    const float pr = m_pitchR.process(m_toneR);
                    m_lineL[size_t(m_write)] = inLv + pl * fb * 0.85f;
                    m_lineR[size_t(m_write)] = inRv + pr * fb * 0.85f;
                    wetL = m_toneL;
                    wetR = m_toneR;
                } else if (type == int(DelayType::Dub)) {
                    // The resonant filter colours the wet output; feedback
                    // runs through a stable one-pole so it cannot self-
                    // oscillate into a 100x louder tail.
                    const float norm = 1.0f / (1.0f + mod * 8.0f);
                    const float fl = m_dubL.bandpass(dl, dubG, dubK) * norm;
                    const float fr = m_dubR.bandpass(dr, dubG, dubK) * norm;
                    m_lineL[size_t(m_write)] =
                        std::tanh(inLv * 1.3f + m_toneL * fb);
                    m_lineR[size_t(m_write)] =
                        std::tanh(inRv * 1.3f + m_toneR * fb);
                    m_toneL += (dl - m_toneL) * toneCoef;
                    m_toneR += (dr - m_toneR) * toneCoef;
                    wetL = fl * 0.8f;
                    wetR = fr * 0.8f;
                } else if (type == int(DelayType::Sync)) {
                    const float level = std::max(std::fabs(inLv),
                                                 std::fabs(inRv));
                    m_duckEnv += (level - m_duckEnv) *
                                 (level > m_duckEnv ? 0.010f : 0.0004f);
                    const float duck = 1.0f -
                        mod * std::min(1.0f, m_duckEnv * 3.0f);
                    m_toneL += (dl - m_toneL) * toneCoef;
                    m_toneR += (dr - m_toneR) * toneCoef;
                    wetL = m_toneL * duck;
                    wetR = m_toneR * duck;
                    m_lineL[size_t(m_write)] = inLv + m_toneL * fb;
                    m_lineR[size_t(m_write)] = inRv + m_toneR * fb;
                } else {  // Digital
                    m_toneL += (dl - m_toneL) * toneCoef;
                    m_toneR += (dr - m_toneR) * toneCoef;
                    wetL = m_toneL;
                    wetR = m_toneR;
                    m_lineL[size_t(m_write)] = inLv + wetL * fb;
                    m_lineR[size_t(m_write)] = inRv + wetR * fb;
                }
            }

            m_write = (m_write + 1) % kCap;
            outL[i] = wetL * m_curRet * fade * typeGain;
            outR[i] = wetR * m_curRet * fade * typeGain;

            fade += fadeStep;
        }

        if (switchAfter) {
            m_type = m_pending >= 0 ? m_pending : m_type;
            m_pending = -1;
            resetState();
            m_fade = 0.0f;
            m_fadeDir = 1;
            m_curDelayL = m_curDelayR = 0.0f;
        }
    }

private:
    static constexpr int kCap = 131072;

    double m_sr = 48000.0;
    float m_bpm = 120.0f;
    int m_type = 0;
    int m_pending = -1;
    float m_fade = 1.0f;
    int m_fadeDir = 0;
    bool m_fresh = true;
    float m_curRet = 0.6f;

    std::vector<float> m_lineL, m_lineR;
    int m_write = 0;

    float m_curDelayL = 0.0f, m_curDelayR = 0.0f;
    float m_toneL = 0.0f, m_toneR = 0.0f;
    float m_bbd1L = 0.0f, m_bbd2L = 0.0f;
    float m_bbd1R = 0.0f, m_bbd2R = 0.0f;
    float m_wowPhase = 0.0f, m_flutterPhase = 0.0f, m_modPhase = 0.0f;

    Allpass m_apL[4], m_apR[4];
    PitchShifter m_pitchL, m_pitchR;
    Biquad m_bumpLoL, m_bumpHiL, m_bumpLoR, m_bumpHiR;
    Svf m_dubL, m_dubR;

    struct RevGrain {
        bool active = false;
        int age = 0;
        int len = 0;
        int start = 0;
    };
    RevGrain m_rev[4];
    int m_revSpawn = 0;

    float m_duckEnv = 0.0f;
    uint32_t m_noise = 0x9e3779b9u;

    static float readRing(const std::vector<float>& b, float pos) {
        const int n = int(b.size());
        if (n <= 1) return 0.0f;
        while (pos < 0.0f) pos += float(n);
        while (pos >= float(n)) pos -= float(n);
        const int i0 = int(pos) % n;
        const int i1 = (i0 + 1) % n;
        const float f = pos - std::floor(pos);
        return b[size_t(i0)] + (b[size_t(i1)] - b[size_t(i0)]) * f;
    }

    void resetState() {
        std::fill(m_lineL.begin(), m_lineL.end(), 0.0f);
        std::fill(m_lineR.begin(), m_lineR.end(), 0.0f);
        m_write = 0;
        m_toneL = m_toneR = 0.0f;
        m_bbd1L = m_bbd2L = m_bbd1R = m_bbd2R = 0.0f;
        m_wowPhase = m_flutterPhase = m_modPhase = 0.0f;
        for (int i = 0; i < 4; ++i) {
            m_apL[i].reset();
            m_apR[i].reset();
        }
        m_pitchL.reset();
        m_pitchR.reset();
        m_bumpLoL.reset();
        m_bumpHiL.reset();
        m_bumpLoR.reset();
        m_bumpHiR.reset();
        m_dubL.reset();
        m_dubR.reset();
        for (auto& g : m_rev) g = RevGrain{};
        m_revSpawn = 0;
        m_duckEnv = 0.0f;
        m_noise = 0x9e3779b9u;
    }
};

}  // namespace mich::dsp
