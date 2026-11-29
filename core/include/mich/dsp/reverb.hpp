#pragma once

// Ten-algorithm reverb.
//
//   ROOM       short modulated FDN with strong early reflections
//   HALL       long modulated 8x8 FDN
//   PLATE      input diffusion + figure-eight plate tank
//   CHAMBER    medium FDN with early reflections
//   CATHEDRAL  very long FDN, long predelay, dark damping
//   SPRING     dispersive allpass chain + two spring delays
//   SHIMMER    FDN with an octave-up feedback path
//   GATED      plate/FDN tail cut by a transient gate
//   REVERSE    reversed grains fed into the FDN
//   CLOUD      granular grains fed into the FDN
//
// All buffers are allocated in prepare(); process() never allocates.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "mich/dsp/common.hpp"

namespace mich::dsp {

enum class ReverbType : int {
    Room = 0, Hall, Plate, Chamber, Cathedral,
    Spring, Shimmer, Gated, Reverse, Cloud, Count
};
inline constexpr int kReverbCount = int(ReverbType::Count);

struct ReverbParams {
    int type = 0;
    float size = 0.60f;
    float decay = 0.55f;
    float damp = 0.50f;
    float predelay = 0.15f;
    float ret = 0.50f;
};

class Reverb {
public:
    static float rt60(int type, float decay) {
        float lo = 0.8f, hi = 6.0f;
        switch (ReverbType(std::clamp(type, 0, kReverbCount - 1))) {
            case ReverbType::Room: lo = 0.25f; hi = 2.2f; break;
            case ReverbType::Hall: lo = 1.0f; hi = 9.0f; break;
            case ReverbType::Plate: lo = 0.8f; hi = 8.0f; break;
            case ReverbType::Chamber: lo = 0.55f; hi = 4.5f; break;
            case ReverbType::Cathedral: lo = 2.5f; hi = 16.0f; break;
            case ReverbType::Spring: lo = 0.4f; hi = 3.0f; break;
            case ReverbType::Shimmer: lo = 1.5f; hi = 10.0f; break;
            case ReverbType::Gated: lo = 0.30f; hi = 2.0f; break;
            case ReverbType::Reverse: lo = 1.0f; hi = 7.0f; break;
            case ReverbType::Cloud: lo = 1.0f; hi = 8.0f; break;
            default: break;
        }
        return lo * std::pow(hi / lo, clamp01(decay));
    }

    static float predelayMaxMs(int type) {
        switch (ReverbType(std::clamp(type, 0, kReverbCount - 1))) {
            case ReverbType::Room: return 35.0f;
            case ReverbType::Hall: return 100.0f;
            case ReverbType::Plate: return 55.0f;
            case ReverbType::Chamber: return 50.0f;
            case ReverbType::Cathedral: return 220.0f;
            case ReverbType::Spring: return 30.0f;
            case ReverbType::Shimmer: return 120.0f;
            case ReverbType::Gated: return 35.0f;
            case ReverbType::Reverse: return 60.0f;
            case ReverbType::Cloud: return 140.0f;
            default: return 40.0f;
        }
    }

    int type() const { return m_type; }

    void prepare(double sampleRate) {
        m_sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
        const float scale = float(m_sr / 44100.0);

        m_preL.assign(kPreMax, 0.0f);
        m_preR.assign(kPreMax, 0.0f);

        for (int i = 0; i < kFdn; ++i)
            m_fdn[i].assign(kFdnCap, 0.0f);

        static const int kDiff[4] = {142, 107, 379, 277};
        for (int i = 0; i < 4; ++i) {
            m_diffL[i].resize(std::max(8, int(float(kDiff[i]) * scale)));
            m_diffR[i].resize(std::max(8, int(float(kDiff[i] + 23) * scale)));
        }

        m_plateL1.assign(kPlateCap, 0.0f);
        m_plateL2.assign(kPlateCap, 0.0f);
        m_plateR1.assign(kPlateCap, 0.0f);
        m_plateR2.assign(kPlateCap, 0.0f);
        static const int kPlateApL[2] = {672, 1800};
        static const int kPlateApR[2] = {908, 2656};
        for (int i = 0; i < 2; ++i) {
            m_plateApL[i].resize(std::max(8, int(float(kPlateApL[i]) * scale)));
            m_plateApR[i].resize(std::max(8, int(float(kPlateApR[i]) * scale)));
        }

        static const int kSpringAp[6] = {37, 53, 71, 97, 131, 173};
        for (int i = 0; i < 6; ++i)
            m_springAp[i].resize(std::max(8, int(float(kSpringAp[i]) * scale)));
        m_springL.assign(kSpringCap, 0.0f);
        m_springR.assign(kSpringCap, 0.0f);

        m_shimmerL.prepare(8192, kShimmerGrain);
        m_shimmerR.prepare(8192, kShimmerGrain);
        m_shimmerL.setRate(2.0f);
        m_shimmerR.setRate(2.0f);

        m_grainL.assign(kGrainCap, 0.0f);
        m_grainR.assign(kGrainCap, 0.0f);

        resetState();
        m_curSize = 0.6f;
        m_curDecay = 0.55f;
        m_curDamp = 0.5f;
        m_curRet = 0.5f;
        m_preSamples = 0.0f;
        m_type = 0;
        m_pending = -1;
        m_fade = 1.0f;
        m_fadeDir = 0;
        m_fresh = true;
    }

    void reset() {
        resetState();
        m_type = 0;
        m_pending = -1;
        m_fade = 1.0f;
        m_fadeDir = 0;
        m_fresh = true;
        m_curSize = 0.6f;
        m_curDecay = 0.55f;
        m_curDamp = 0.5f;
        m_curRet = 0.5f;
        m_preSamples = 0.0f;
    }

    void process(float* outL, float* outR,
                 const float* inL, const float* inR, int frames,
                 const ReverbParams& p) {
        if (frames <= 0 || m_preL.empty()) return;
        const int want = std::clamp(p.type, 0, kReverbCount - 1);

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

        // A type change fades the old state out at a block boundary, then
        // resets and fades the new algorithm in. No allocation happens.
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

        m_curSize += (clamp01(p.size) - m_curSize) * 0.05f;
        m_curDecay += (clamp01(p.decay) - m_curDecay) * 0.05f;
        m_curDamp += (clamp01(p.damp) - m_curDamp) * 0.05f;
        m_curRet += (std::clamp(p.ret, 0.0f, 1.5f) - m_curRet) * 0.05f;

        const int type = m_type;
        const float sr = float(m_sr);
        float typeGain = 3.0f;
        if (type == int(ReverbType::Cloud)) typeGain = 12.0f;
        else if (type == int(ReverbType::Room)) typeGain = 3.5f;
        else if (type == int(ReverbType::Plate)) typeGain = 3.0f;
        else if (type == int(ReverbType::Cathedral)) typeGain = 2.4f;
        else if (type == int(ReverbType::Shimmer)) typeGain = 2.6f;
        const float dampCoef = 1.0f - std::exp(
            -2.0f * kPi * (18000.0f * std::pow(0.035f, m_curDamp)) / sr);
        const float dcCoef = 1.0f - std::exp(-2.0f * kPi * 18.0f / sr);

        // Predelay: type-dependent range, smoothed in samples.
        const float preMaxMs = predelayMaxMs(type);
        const float preTarget = clamp01(p.predelay) * preMaxMs * 0.001f * sr;

        configureFdn(type);
        configurePlate(type);

        // Gate for GATED.
        const float gateSeconds = 0.05f + 0.60f * m_curDecay;
        const float gateAttack = 1.0f - std::exp(-1.0f / (0.0015f * sr));
        const float gateRelease = 1.0f - std::exp(-1.0f / (0.020f * sr));

        for (int i = 0; i < frames; ++i) {
            m_preSamples += (preTarget - m_preSamples) * 0.0008f;
            float preDelay = m_preSamples;
            preDelay = std::clamp(preDelay, 0.0f, float(kPreMax - 2));

            m_preL[size_t(m_preWrite)] = inL[i];
            m_preR[size_t(m_preWrite)] = inR[i];
            const float dryPreL = readRing(m_preL, float(m_preWrite) - preDelay);
            const float dryPreR = readRing(m_preR, float(m_preWrite) - preDelay);
            m_preWrite = (m_preWrite + 1) % kPreMax;

            float wetL = 0.0f, wetR = 0.0f;

            if (type == int(ReverbType::Spring)) {
                processSpring(dryPreL, dryPreR, dampCoef, wetL, wetR);
            } else if (type == int(ReverbType::Plate)) {
                float l = dryPreL, r = dryPreR;
                for (int k = 0; k < 4; ++k) {
                    l = m_diffL[k].process(l, 0.72f);
                    r = m_diffR[k].process(r, 0.72f);
                }
                processPlate(l * 0.7f, r * 0.7f, dampCoef, wetL, wetR);
            } else {
                float l = dryPreL, r = dryPreR;

                if (type == int(ReverbType::Reverse)) {
                    reverseGrains(l, r);
                    l = m_revL * 0.8f;
                    r = m_revR * 0.8f;
                } else if (type == int(ReverbType::Cloud)) {
                    cloudGrains(dryPreL, dryPreR, l, r);
                    l *= 0.8f;
                    r *= 0.8f;
                }

                for (int k = 0; k < 4; ++k) {
                    l = m_diffL[k].process(l, 0.72f);
                    r = m_diffR[k].process(r, 0.72f);
                }

                float shimmerL = 0.0f, shimmerR = 0.0f;
                if (type == int(ReverbType::Shimmer)) {
                    shimmerL = m_shimmerFbL;
                    shimmerR = m_shimmerFbR;
                    l += shimmerL;
                    r += shimmerR;
                }

                processFdn(l * 0.65f, r * 0.65f, dampCoef, wetL, wetR);

                // Early reflections for the room/chamber/cathedral family.
                float early = 0.0f;
                if (type == int(ReverbType::Room)) early = 1.0f;
                else if (type == int(ReverbType::Chamber)) early = 0.55f;
                else if (type == int(ReverbType::Cathedral)) early = 0.35f;
                if (early > 0.0f) {
                    static const float kTapMs[6] = {7.0f, 11.0f, 13.0f,
                                                    17.0f, 23.0f, 29.0f};
                    static const float kTapGain[6] = {0.50f, -0.34f, 0.26f,
                                                      -0.19f, 0.14f, -0.10f};
                    float el = 0.0f, er = 0.0f;
                    for (int k = 0; k < 6; ++k) {
                        const float tap = kTapMs[k] * 0.001f * sr;
                        el += readRing(m_preL, float(m_preWrite) - tap) *
                              kTapGain[k];
                        er += readRing(m_preR, float(m_preWrite) - tap) *
                              kTapGain[k];
                    }
                    wetL += el * early * 0.55f;
                    wetR += er * early * 0.55f;
                }

                if (type == int(ReverbType::Shimmer)) {
                    m_shimmerFbL = m_shimmerL.process(wetL) * 0.28f;
                    m_shimmerFbR = m_shimmerR.process(wetR) * 0.28f;
                }

                if (type == int(ReverbType::Gated)) {
                    const float level = std::max(std::fabs(dryPreL),
                                                 std::fabs(dryPreR));
                    if (level > 0.008f) {
                        m_gateHold = int(gateSeconds * sr);
                        m_gateTarget = 1.0f;
                    } else if (m_gateHold > 0) {
                        --m_gateHold;
                    } else {
                        m_gateTarget = 0.0f;
                    }
                    const float coef = m_gateTarget > m_gateEnv
                                           ? gateAttack : gateRelease;
                    m_gateEnv += (m_gateTarget - m_gateEnv) * coef;
                    wetL *= m_gateEnv;
                    wetR *= m_gateEnv;
                }
            }

            // Gentle high-pass to keep the send from adding DC.
            m_dcL += (wetL - m_dcL) * dcCoef;
            m_dcR += (wetR - m_dcR) * dcCoef;
            wetL -= m_dcL;
            wetR -= m_dcR;

            wetL *= m_curRet * fade * typeGain;
            wetR *= m_curRet * fade * typeGain;
            outL[i] = wetL;
            outR[i] = wetR;

            fade += fadeStep;
        }

        if (switchAfter) {
            m_type = m_pending >= 0 ? m_pending : m_type;
            m_pending = -1;
            resetState();
            m_fade = 0.0f;
            m_fadeDir = 1;
        }
    }

private:
    static constexpr int kPreMax = 16384;
    static constexpr int kFdn = 8;
    static constexpr int kFdnCap = 8192;
    static constexpr int kPlateCap = 8192;
    static constexpr int kSpringCap = 8192;
    static constexpr int kShimmerGrain = 2048;
    static constexpr int kGrainCap = 98304;  // 2.05 s at 48 kHz

    double m_sr = 48000.0;
    int m_type = 0;
    int m_pending = -1;
    float m_fade = 1.0f;
    int m_fadeDir = 0;
    bool m_fresh = true;

    float m_curSize = 0.6f, m_curDecay = 0.55f, m_curDamp = 0.5f;
    float m_curRet = 0.5f, m_preSamples = 0.0f;

    std::vector<float> m_preL, m_preR;
    int m_preWrite = 0;

    std::vector<float> m_fdn[kFdn];
    int m_fdnWrite[kFdn] = {};
    int m_fdnLen[kFdn] = {};
    float m_fdnDamp[kFdn] = {};
    float m_fdnGain[kFdn] = {};
    float m_fdnPhase[kFdn] = {};

    Allpass m_diffL[4], m_diffR[4];

    std::vector<float> m_plateL1, m_plateL2, m_plateR1, m_plateR2;
    int m_plateW[4] = {};
    int m_plateLen[4] = {};
    Allpass m_plateApL[2], m_plateApR[2];
    float m_plateFbL = 0.0f, m_plateFbR = 0.0f;
    float m_plateDampL = 0.0f, m_plateDampR = 0.0f;
    float m_platePhase = 0.0f;
    float m_plateGain = 0.8f;

    Allpass m_springAp[6];
    std::vector<float> m_springL, m_springR;
    int m_springWriteL = 0, m_springWriteR = 0;
    int m_springLenL = 0, m_springLenR = 0;
    float m_springFb = 0.7f, m_springPhase = 0.0f;
    float m_springDampL = 0.0f, m_springDampR = 0.0f;

    PitchShifter m_shimmerL, m_shimmerR;
    float m_shimmerFbL = 0.0f, m_shimmerFbR = 0.0f;

    std::vector<float> m_grainL, m_grainR;
    int m_grainWrite = 0;

    struct CloudGrain {
        bool active = false;
        int age = 0;
        int len = 0;
        float pos = 0.0f;
        float rate = 1.0f;
        float panL = 0.707f, panR = 0.707f;
    };
    CloudGrain m_cloud[8];
    int m_cloudSpawn = 0;

    struct RevGrain {
        bool active = false;
        int age = 0;
        int len = 0;
        int start = 0;
    };
    RevGrain m_rev[4];
    int m_revSpawn = 0;
    float m_revL = 0.0f, m_revR = 0.0f;

    float m_gateEnv = 0.0f, m_gateTarget = 0.0f;
    int m_gateHold = 0;
    float m_dcL = 0.0f, m_dcR = 0.0f;
    uint32_t m_rng = 0x1234567u;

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

    float frand() {
        m_rng ^= m_rng << 13;
        m_rng ^= m_rng >> 17;
        m_rng ^= m_rng << 5;
        return float(int32_t(m_rng)) * (1.0f / 2147483648.0f);
    }

    void resetState() {
        std::fill(m_preL.begin(), m_preL.end(), 0.0f);
        std::fill(m_preR.begin(), m_preR.end(), 0.0f);
        m_preWrite = 0;
        for (int i = 0; i < kFdn; ++i) {
            std::fill(m_fdn[i].begin(), m_fdn[i].end(), 0.0f);
            m_fdnWrite[i] = 0;
            m_fdnDamp[i] = 0.0f;
            m_fdnPhase[i] = 0.03f * float(i);
        }
        for (int i = 0; i < 4; ++i) {
            m_diffL[i].reset();
            m_diffR[i].reset();
        }
        std::fill(m_plateL1.begin(), m_plateL1.end(), 0.0f);
        std::fill(m_plateL2.begin(), m_plateL2.end(), 0.0f);
        std::fill(m_plateR1.begin(), m_plateR1.end(), 0.0f);
        std::fill(m_plateR2.begin(), m_plateR2.end(), 0.0f);
        for (int i = 0; i < 4; ++i) m_plateW[i] = 0;
        m_plateApL[0].reset();
        m_plateApL[1].reset();
        m_plateApR[0].reset();
        m_plateApR[1].reset();
        m_plateFbL = m_plateFbR = 0.0f;
        m_plateDampL = m_plateDampR = 0.0f;
        m_platePhase = 0.0f;
        for (int i = 0; i < 6; ++i) m_springAp[i].reset();
        std::fill(m_springL.begin(), m_springL.end(), 0.0f);
        std::fill(m_springR.begin(), m_springR.end(), 0.0f);
        m_springWriteL = m_springWriteR = 0;
        m_springPhase = 0.0f;
        m_springDampL = m_springDampR = 0.0f;
        m_shimmerL.reset();
        m_shimmerR.reset();
        m_shimmerFbL = m_shimmerFbR = 0.0f;
        std::fill(m_grainL.begin(), m_grainL.end(), 0.0f);
        std::fill(m_grainR.begin(), m_grainR.end(), 0.0f);
        m_grainWrite = 0;
        for (auto& g : m_cloud) g = CloudGrain{};
        m_cloudSpawn = 0;
        for (auto& g : m_rev) g = RevGrain{};
        m_revSpawn = 0;
        m_revL = m_revR = 0.0f;
        m_gateEnv = m_gateTarget = 0.0f;
        m_gateHold = 0;
        m_dcL = m_dcR = 0.0f;
        m_rng = 0x1234567u;
    }

    void configureFdn(int type) {
        static const int kBase[8] = {1116, 1188, 1277, 1356,
                                     1422, 1491, 1557, 1617};
        static const int kOff[8] = {0, 11, 23, 37, 53, 71, 89, 107};
        float scale = 0.7f;
        switch (ReverbType(type)) {
            case ReverbType::Room: scale = 0.45f + 0.35f * m_curSize; break;
            case ReverbType::Hall: scale = 0.80f + 1.00f * m_curSize; break;
            case ReverbType::Chamber: scale = 0.55f + 0.55f * m_curSize; break;
            case ReverbType::Cathedral: scale = 1.20f + 1.20f * m_curSize; break;
            case ReverbType::Shimmer: scale = 0.80f + 0.80f * m_curSize; break;
            case ReverbType::Gated: scale = 0.55f + 0.55f * m_curSize; break;
            case ReverbType::Reverse: scale = 0.75f + 0.75f * m_curSize; break;
            case ReverbType::Cloud: scale = 0.75f + 0.75f * m_curSize; break;
            default: break;
        }
        const float rt = rt60(type, m_curDecay);
        const float sr = float(m_sr);
        for (int i = 0; i < kFdn; ++i) {
            int len = int(float(kBase[i] * scale + float(kOff[i])) *
                          sr / 44100.0f);
            len = std::clamp(len, 64, kFdnCap - 8);
            m_fdnLen[i] = len;
            float g = std::pow(10.0f, -3.0f * float(len) / (rt * sr));
            m_fdnGain[i] = std::min(g, 0.9990f);
        }
    }

    void configurePlate(int type) {
        if (type != int(ReverbType::Plate)) return;
        const float scale = (0.50f + 0.90f * m_curSize) *
                            float(m_sr / 44100.0);
        static const int kLen[4] = {4453, 3720, 4217, 3163};
        for (int i = 0; i < 4; ++i)
            m_plateLen[i] = std::clamp(int(float(kLen[i]) * scale), 64,
                                       kPlateCap - 8);
        const float rt60 = 0.8f * std::pow(10.0f, m_curDecay);
        const float loop = float(m_plateLen[0] + m_plateLen[1]);
        float g = std::pow(10.0f, -3.0f * loop /
                           (rt60 * float(m_sr)));
        m_plateGain = std::min(g, 0.975f);
    }

    void processFdn(float inL, float inR, float dampCoef,
                    float& outL, float& outR) {
        const int cap = kFdnCap;
        float y[kFdn];
        float modDepth = 1.5f + 4.0f * m_curSize;
        const float sr = float(m_sr);

        for (int i = 0; i < kFdn; ++i) {
            const float ph = m_fdnPhase[i] * 2.0f * kPi;
            const float mod = modDepth * std::sin(ph);
            m_fdnPhase[i] += (0.07f + 0.03f * float(i)) / sr;
            if (m_fdnPhase[i] >= 1.0f) m_fdnPhase[i] -= 1.0f;

            const float pos = float(m_fdnWrite[i]) -
                              float(m_fdnLen[i]) + mod;
            const float raw = readRing(m_fdn[i], pos);
            m_fdnDamp[i] += (raw - m_fdnDamp[i]) * dampCoef;
            y[i] = m_fdnDamp[i];
        }

        outL = (y[0] - y[2] + y[4] - y[6]) * 0.24f;
        outR = (y[1] - y[3] + y[5] - y[7]) * 0.24f;

        float v[kFdn];
        for (int i = 0; i < kFdn; ++i) v[i] = y[i] * m_fdnGain[i];
        hadamard8(v);

        const float inj[8] = {
            inL, inR, -inL, -inR,
            inL * 0.72f, inR * 0.72f, -inL * 0.72f, -inR * 0.72f};
        for (int i = 0; i < kFdn; ++i) {
            m_fdn[i][size_t(m_fdnWrite[i])] = inj[i] + v[i];
            m_fdnWrite[i] = (m_fdnWrite[i] + 1) % cap;
        }
    }

    void processPlate(float inL, float inR, float dampCoef,
                      float& outL, float& outR) {
        const float sr = float(m_sr);
        m_platePhase += 0.13f / sr;
        if (m_platePhase >= 1.0f) m_platePhase -= 1.0f;
        const float mod = 2.5f * std::sin(2.0f * kPi * m_platePhase);
        const float mod2 = 1.8f * std::sin(2.0f * kPi *
                                          (m_platePhase + 0.31f));

        const float in = (inL + inR) * 0.5f;
        float l = in + m_plateFbR * m_plateGain;
        float r = in + m_plateFbL * m_plateGain;

        l = m_plateApL[0].process(l, 0.70f);
        r = m_plateApR[0].process(r, 0.70f);

        const float y1 = readRing(m_plateL1, float(m_plateW[0]) -
                                  float(m_plateLen[0]) + mod);
        const float y4 = readRing(m_plateR1, float(m_plateW[2]) -
                                  float(m_plateLen[2]) + mod2);
        m_plateL1[size_t(m_plateW[0])] = l;
        m_plateR1[size_t(m_plateW[2])] = r;
        m_plateW[0] = (m_plateW[0] + 1) % kPlateCap;
        m_plateW[2] = (m_plateW[2] + 1) % kPlateCap;

        l = m_plateApL[1].process(y1, 0.70f);
        r = m_plateApR[1].process(y4, 0.70f);

        const float y2 = readRing(m_plateL2, float(m_plateW[1]) -
                                  float(m_plateLen[1]) + mod2);
        const float y5 = readRing(m_plateR2, float(m_plateW[3]) -
                                  float(m_plateLen[3]) + mod);
        m_plateL2[size_t(m_plateW[1])] = l;
        m_plateR2[size_t(m_plateW[3])] = r;
        m_plateW[1] = (m_plateW[1] + 1) % kPlateCap;
        m_plateW[3] = (m_plateW[3] + 1) % kPlateCap;

        m_plateDampL += (y2 - m_plateDampL) * dampCoef;
        m_plateDampR += (y5 - m_plateDampR) * dampCoef;
        m_plateFbL = m_plateDampL;
        m_plateFbR = m_plateDampR;

        outL = (y1 * 0.55f + y2 * 0.45f) * 0.55f;
        outR = (y4 * 0.55f + y5 * 0.45f) * 0.55f;
    }

    void processSpring(float inL, float inR, float dampCoef,
                       float& outL, float& outR) {
        const float sr = float(m_sr);
        m_springPhase += 0.23f / sr;
        if (m_springPhase >= 1.0f) m_springPhase -= 1.0f;
        const float mod = 1.8f * std::sin(2.0f * kPi * m_springPhase);

        float x = (inL + inR) * 0.5f;
        for (int i = 0; i < 6; ++i) x = m_springAp[i].process(x, 0.68f);

        m_springLenL = std::clamp(
            int((0.040f + 0.030f * m_curSize) * sr), 64, kSpringCap - 8);
        m_springLenR = std::clamp(
            int((0.049f + 0.034f * m_curSize) * sr), 64, kSpringCap - 8);
        m_springFb = 0.55f + 0.36f * m_curDecay;

        const float yL = readRing(m_springL, float(m_springWriteL) -
                                  float(m_springLenL) + mod);
        const float yR = readRing(m_springR, float(m_springWriteR) -
                                  float(m_springLenR) - mod);
        m_springDampL += (yL - m_springDampL) * dampCoef;
        m_springDampR += (yR - m_springDampR) * dampCoef;

        m_springL[size_t(m_springWriteL)] = x + m_springDampL * m_springFb;
        m_springR[size_t(m_springWriteR)] = x + m_springDampR * m_springFb;
        m_springWriteL = (m_springWriteL + 1) % kSpringCap;
        m_springWriteR = (m_springWriteR + 1) % kSpringCap;

        outL = (yL * 0.75f + x * 0.12f) * 0.55f;
        outR = (yR * 0.75f + x * 0.12f) * 0.55f;
    }

    void reverseGrains(float inL, float inR) {
        m_grainL[size_t(m_grainWrite)] = inL;
        m_grainR[size_t(m_grainWrite)] = inR;

        const int len = std::clamp(
            int((0.16f + 0.80f * m_curDecay) * float(m_sr)),
            512, kGrainCap - 8);
        if (--m_revSpawn <= 0) {
            RevGrain* g = &m_rev[0];
            for (auto& c : m_rev)
                if (!c.active || c.age > g->age) g = &c;
            g->active = true;
            g->age = 0;
            g->len = len;
            g->start = m_grainWrite;
            m_revSpawn = std::max(1, len / 4);
        }

        float l = 0.0f, r = 0.0f;
        for (auto& g : m_rev) {
            if (!g.active) continue;
            if (g.age >= g.len) {
                g.active = false;
                continue;
            }
            const float w = 0.5f - 0.5f * std::cos(
                2.0f * kPi * float(g.age) / float(g.len));
            const float pos = float(g.start) - 1.0f - float(g.age);
            l += readRing(m_grainL, pos) * w;
            r += readRing(m_grainR, pos) * w;
            ++g.age;
        }
        m_revL = l * 0.55f;
        m_revR = r * 0.55f;

        m_grainWrite = (m_grainWrite + 1) % kGrainCap;
    }

    void cloudGrains(float inL, float inR, float& outL, float& outR) {
        const int len = std::clamp(
            int((0.025f + 0.140f * m_curSize) * float(m_sr)),
            128, kGrainCap / 8);
        m_grainL[size_t(m_grainWrite)] = inL + m_cloudLastL * 0.20f;
        m_grainR[size_t(m_grainWrite)] = inR + m_cloudLastR * 0.20f;

        if (--m_cloudSpawn <= 0) {
            CloudGrain* g = &m_cloud[0];
            for (auto& c : m_cloud)
                if (!c.active || c.age > g->age) g = &c;
            g->active = true;
            g->age = 0;
            g->len = len;
            const int span = std::min(kGrainCap - len - 8,
                                      int(1.6f * float(m_sr)));
            const int back = len + int((0.001f + 0.999f *
                                        (0.5f + 0.5f * frand())) *
                                       float(std::max(1, span)));
            g->pos = float(m_grainWrite - (back % kGrainCap));
            g->rate = 0.90f + 0.20f * (0.5f + 0.5f * frand());
            const float pan = 0.5f + 0.5f * frand();
            g->panL = std::cos(pan * kPi * 0.5f);
            g->panR = std::sin(pan * kPi * 0.5f);
            m_cloudSpawn = std::max(1, len / 4);
        }

        float l = 0.0f, r = 0.0f;
        for (auto& g : m_cloud) {
            if (!g.active) continue;
            if (g.age >= g.len) {
                g.active = false;
                continue;
            }
            const float w = 0.5f - 0.5f * std::cos(
                2.0f * kPi * float(g.age) / float(g.len));
            const float pl = readRing(m_grainL, g.pos);
            const float pr = readRing(m_grainR, g.pos);
            l += pl * w * g.panL;
            r += pr * w * g.panR;
            g.pos += g.rate;
            if (g.pos >= float(kGrainCap)) g.pos -= float(kGrainCap);
            ++g.age;
        }

        outL = l * 0.45f;
        outR = r * 0.45f;
        m_cloudLastL = outL;
        m_cloudLastR = outR;
        m_grainWrite = (m_grainWrite + 1) % kGrainCap;
    }

    float m_cloudLastL = 0.0f, m_cloudLastR = 0.0f;
};

}  // namespace mich::dsp
