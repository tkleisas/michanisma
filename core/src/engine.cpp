#include "mich/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <utility>

namespace mich {
namespace {

constexpr float kPi = 3.14159265358979323846f;

const char* const kWave[] = {"SIN", "TRI", "SAW", "SQR", "METL", "GLS"};
const char* const kRatio[] = {"0.50", "1.00", "1.50", "2.00", "3.00",
                              "4.00", "5.00", "6.00", "7.00", "8.00"};
const char* const kFltType[] = {"LP24", "LP12", "BP12", "HP12"};
const char* const kDest[] = {"CUT", "PITCH", "PD", "AMP", "PAN", "RATE"};
const char* const kLfoWave[] = {"SIN", "TRI", "SAW", "SQR", "S&H", "RND"};
const char* const kMode[] = {"FREE", "TRIG"};
const char* const kBits[] = {"16", "12", "10", "8", "6", "4"};
const char* const kSr[] = {"1X", "2X", "3X", "4X", "6X", "8X"};
const char* const kOffOn[] = {"OFF", "ON"};
const char* const kFwdRev[] = {"FWD", "REV"};
const char* const kMachines[] = {"BOREAS", "SAMPLER", "DRUM",
                                 "GRANULAR", "PHYSICAL", "FM4"};
const char* const kFm4Algo[] = {"A0 STACK", "A1 PAIR", "A2 BRANCH",
                                "A3 Y", "A4 FAN", "A5 ADD"};
const char* const kPhysMaterials[] = {"STRING", "MEMBRANE", "METAL", "WOOD"};
const char* const kDrumTypes[] = {"KICK", "SNARE", "HAT", "TOM", "CLAP", "METAL"};
const char* const kFxTypes[] = {"OFF", "CHR", "PHS", "FLG"};
const char* const kSendModes[] = {"POST", "PRE"};
const char* const kRevTypes[] = {"ROOM", "HALL", "PLATE", "CHAMBER",
                                 "CATHEDRAL", "SPRING", "SHIMMER",
                                 "GATED", "REVERSE", "CLOUD"};
const char* const kDlyTypes[] = {"DIGITAL", "TAPE", "BBD", "PINGPONG",
                                 "MULTITAP", "REVERSE", "DIFFUSE",
                                 "PITCH", "DUB", "SYNC"};

const ParamInfo kInfo[30] = {
    {"WAVE", "WAVE", 0.40f, Kind::Enum, kWave, 6},
    {"PD", "PHASE DIST", 0.15f, Kind::Cont, nullptr, 0},
    {"RATIO", "FM RATIO", 0.111111f, Kind::Enum, kRatio, 10},
    {"FM", "FM INDEX", 0.25f, Kind::Cont, nullptr, 0},
    {"NOISE", "NOISE", 0.00f, Kind::Cont, nullptr, 0},
    {"RING", "RING MOD", 0.00f, Kind::Cont, nullptr, 0},

    {"CUT", "CUTOFF", 0.55f, Kind::Cont, nullptr, 0},
    {"RES", "RESONANCE", 0.25f, Kind::Cont, nullptr, 0},
    {"TYPE", "FILTER TYPE", 0.0f, Kind::Enum, kFltType, 4},
    {"ENV", "FILTER ENV", 0.35f, Kind::Cont, nullptr, 0},
    {"KEY", "KEY TRACK", 0.50f, Kind::Cont, nullptr, 0},
    {"DRV", "INPUT DRIVE", 0.15f, Kind::Cont, nullptr, 0},

    {"ATK", "ATTACK", 0.0f, Kind::Cont, nullptr, 0},
    {"DEC", "DECAY", 0.35f, Kind::Cont, nullptr, 0},
    {"SUS", "SUSTAIN", 0.25f, Kind::Cont, nullptr, 0},
    {"REL", "RELEASE", 0.20f, Kind::Cont, nullptr, 0},
    {"PAN", "PAN", 0.50f, Kind::Cont, nullptr, 0},
    {"LEVEL", "LEVEL", 0.75f, Kind::Cont, nullptr, 0},

    {"RATE", "LFO RATE", 0.35f, Kind::Cont, nullptr, 0},
    {"DEPTH", "LFO DEPTH", 0.00f, Kind::Cont, nullptr, 0},
    {"DEST", "LFO DEST", 0.0f, Kind::Enum, kDest, 6},
    {"SHAPE", "LFO SHAPE", 0.2f, Kind::Enum, kLfoWave, 6},
    {"PHASE", "LFO PHASE", 0.0f, Kind::Cont, nullptr, 0},
    {"MODE", "LFO MODE", 0.0f, Kind::Enum, kMode, 2},

    {"BITS", "BIT DEPTH", 0.2f, Kind::Enum, kBits, 6},
    {"SR", "DECIMATE", 0.0f, Kind::Enum, kSr, 6},
    {"FOLD", "WAVEFOLD", 0.0f, Kind::Cont, nullptr, 0},
    {"DRIVE", "LOFI DRIVE", 0.10f, Kind::Cont, nullptr, 0},
    {"TONE", "LOFI TONE", 0.80f, Kind::Cont, nullptr, 0},
    {"MIX", "LOFI MIX", 0.50f, Kind::Cont, nullptr, 0},
};

// SAMPLER page 0. FLT/AMP/LFO/LOFI are shared with BOREAS.
const ParamInfo kDrumSrc[6] = {
    {"TYPE", "DRUM TYPE", 0.0f, Kind::Enum, kDrumTypes, 6},
    {"TUNE", "TUNE", 0.35f, Kind::Cont, nullptr, 0},
    {"PUNCH", "PUNCH", 0.55f, Kind::Cont, nullptr, 0},
    {"NOISE", "NOISE", 0.10f, Kind::Cont, nullptr, 0},
    {"TONE", "TONE", 0.72f, Kind::Cont, nullptr, 0},
    {"LEVEL", "DRUM LEVEL", 0.85f, Kind::Cont, nullptr, 0},
};

const ParamInfo kFxInfo[6] = {
    {"TYPE", "FX TYPE", 0.0f, Kind::Enum, kFxTypes, 4},
    {"RATE", "FX RATE", 0.35f, Kind::Cont, nullptr, 0},
    {"DEPTH", "FX DEPTH", 0.50f, Kind::Cont, nullptr, 0},
    {"FDBK", "FX FEEDBACK", 0.20f, Kind::Cont, nullptr, 0},
    {"MIX", "FX MIX", 0.50f, Kind::Cont, nullptr, 0},
    {"TONE", "FX TONE", 0.80f, Kind::Cont, nullptr, 0},
};

const ParamInfo kSndInfo[6] = {
    {"DLY", "DELAY SEND", 0.0f, Kind::Cont, nullptr, 0},
    {"REV", "REVERB SEND", 0.0f, Kind::Cont, nullptr, 0},
    {"DTON", "DELAY SEND TONE", 0.80f, Kind::Cont, nullptr, 0},
    {"RTON", "REVERB SEND TONE", 0.80f, Kind::Cont, nullptr, 0},
    {"DMOD", "DELAY MODE", 0.0f, Kind::Enum, kSendModes, 2},
    {"RMOD", "REVERB MODE", 0.0f, Kind::Enum, kSendModes, 2},
};

const ParamInfo kRevInfo[6] = {
    {"TYPE", "REVERB TYPE", 0.0f, Kind::Enum, kRevTypes, 10},
    {"SIZE", "REVERB SIZE", 0.60f, Kind::Cont, nullptr, 0},
    {"DECAY", "REVERB DECAY", 0.55f, Kind::Cont, nullptr, 0},
    {"DAMP", "REVERB DAMP", 0.50f, Kind::Cont, nullptr, 0},
    {"PREDLY", "PRE-DELAY", 0.15f, Kind::Cont, nullptr, 0},
    {"RET", "REVERB RETURN", 0.50f, Kind::Cont, nullptr, 0},
};

const ParamInfo kDlyInfo[6] = {
    {"TYPE", "DELAY TYPE", 0.0f, Kind::Enum, kDlyTypes, 10},
    {"TIME", "DELAY TIME", 0.35f, Kind::Cont, nullptr, 0},
    {"FDBK", "DELAY FEEDBACK", 0.35f, Kind::Cont, nullptr, 0},
    {"TONE", "DELAY TONE", 0.70f, Kind::Cont, nullptr, 0},
    {"MOD", "DELAY MOD", 0.0f, Kind::Cont, nullptr, 0},
    {"RET", "DELAY RETURN", 0.60f, Kind::Cont, nullptr, 0},
};

const ParamInfo kMstrInfo[6] = {
    {"LIMIT", "LIMITER CEILING", 0.90f, Kind::Cont, nullptr, 0},
    {"WIDTH", "STEREO WIDTH", 0.50f, Kind::Cont, nullptr, 0},
    {"LEVEL", "MASTER LEVEL", 0.6667f, Kind::Cont, nullptr, 0},
    {"SP1", "", 0.0f, Kind::Cont, nullptr, 0},
    {"SP2", "", 0.0f, Kind::Cont, nullptr, 0},
    {"SP3", "", 0.0f, Kind::Cont, nullptr, 0},
};

// Per-step trigger page. STEP, PROB and RATCH are routed to the step
// selected in the pattern rather than stored as ordinary track parameters.
const ParamInfo kTrigInfo[6] = {
    {"STEP", "SELECTED STEP", 0.0f, Kind::Cont, nullptr, 0, 128.0f, 0, 1.0f, 128.0f, false},
    {"PROB", "STEP PROBABILITY", 1.0f, Kind::Cont, nullptr, 0, 100.0f, 0, 0.0f, 100.0f, false},
    {"RATCH", "RATCHET COUNT", 0.0f, Kind::Cont, nullptr, 0, 8.0f, 0, 1.0f, 8.0f, false},
    {"VEL", "STEP VELOCITY", 0.7874f, Kind::Cont, nullptr, 0, 127.0f, 0, 1.0f, 127.0f, false},
    {"SWG", "PATTERN SWING", 0.5f, Kind::Cont, nullptr, 0, 100.0f, 0, 50.0f, 75.0f, false},
    {"S2", "", 0.0f, Kind::Cont, nullptr, 0},
};

const ParamInfo kModInfo[6] = {
    {"SLOT", "MOD SLOT", 0.0f, Kind::Cont, nullptr, 0, 4.0f, 0},
    {"SRC", "MOD SOURCE", 0.0f, Kind::Cont, nullptr, 0, 7.0f, 0},
    {"DST", "MOD DESTINATION", 0.0f, Kind::Cont, nullptr, 0, 6.0f, 0},
    {"AMT", "MOD AMOUNT", 0.5f, Kind::Cont, nullptr, 0, 100.0f, 0},
    {"S1", "", 0.0f, Kind::Cont, nullptr, 0},
    {"S2", "", 0.0f, Kind::Cont, nullptr, 0},
};

const char* const kArpModes[] = {"OFF", "UP", "DOWN", "UPDN", "RND"};
const char* const kArpRates[] = {"X1/8", "X1/4", "X1/2", "X1", "X2", "X4", "X8"};
const char* const kArpOcts[] = {"1", "2", "3", "4"};
const char* const kChordTypes[] = {"OFF", "MAJ", "MIN", "5TH",
                                   "7TH", "OCT", "SUS", "DIM"};
const ParamInfo kMfxInfo[6] = {
    {"ARP", "ARP MODE", 0.0f, Kind::Enum, kArpModes, 5},
    {"RATE", "ARP RATE", 0.50f, Kind::Enum, kArpRates, 7},
    {"OCT", "ARP OCTAVES", 0.0f, Kind::Enum, kArpOcts, 4},
    {"GATE", "ARP GATE", 0.50f, Kind::Cont, nullptr, 0, 100.0f, 0},
    {"CHORD", "MIDI CHORD", 0.0f, Kind::Enum, kChordTypes, 8},
    {"PITCH", "PITCH", 0.5f, Kind::Cont, nullptr, 0, 48.0f, 0,
     -24.0f, 24.0f, true},
};

const ParamInfo kSamplerSrc[6] = {
    {"STRT", "SAMPLE START", 0.0f, Kind::Cont, nullptr, 0, 1000.0f, 4, 0.0f, 1.0f, false},
    {"END", "SAMPLE END", 1.0f, Kind::Cont, nullptr, 0, 1000.0f, 4, 0.0f, 1.0f, false},
    {"LOOP", "LOOP", 0.0f, Kind::Enum, kOffOn, 2},
    {"PITCH", "PITCH", 0.5f, Kind::Cont, nullptr, 0, 48.0f, 0, -24.0f, 24.0f, true},
    {"DIR", "DIRECTION", 0.0f, Kind::Enum, kFwdRev, 2},
    {"LEVEL", "SAMPLE LEVEL", 0.80f, Kind::Cont, nullptr, 0},
};

// GRANULAR source page.
const ParamInfo kGranSrc[6] = {
    {"POS", "GRAIN POSITION", 0.25f, Kind::Cont, nullptr, 0},
    {"SIZE", "GRAIN SIZE", 0.35f, Kind::Cont, nullptr, 0},
    {"DENS", "GRAIN DENSITY", 0.50f, Kind::Cont, nullptr, 0},
    {"SPRAY", "GRAIN SPRAY", 0.20f, Kind::Cont, nullptr, 0},
    {"PITCH", "GRAIN PITCH", 0.50f, Kind::Cont, nullptr, 0, 48.0f, 0, -24.0f, 24.0f, true},
    {"REV", "REVERSE", 0.0f, Kind::Enum, kFwdRev, 2},
};
const ParamInfo kGranExtra[2] = {
    {"SPRD", "STEREO SPREAD", 0.50f, Kind::Cont, nullptr, 0},
    {"LEVEL", "GRAIN LEVEL", 0.80f, Kind::Cont, nullptr, 0},
};

// PHYSICAL source page.
const ParamInfo kPhysSrc[6] = {
    {"TUNE", "STRING TUNE", 0.50f, Kind::Cont, nullptr, 0, 48.0f, 0, -24.0f, 24.0f, true},
    {"DECAY", "STRING DECAY", 0.60f, Kind::Cont, nullptr, 0},
    {"BRIGHT", "BRIGHTNESS", 0.60f, Kind::Cont, nullptr, 0},
    {"EXC", "EXCITER", 0.50f, Kind::Cont, nullptr, 0},
    {"EXTON", "EXCITER TONE", 0.60f, Kind::Cont, nullptr, 0},
    {"MAT", "MATERIAL", 0.0f, Kind::Enum, kPhysMaterials, 4},
};
const ParamInfo kPhysExtra[2] = {
    {"POS", "PICK POSITION", 0.20f, Kind::Cont, nullptr, 0},
    {"LEVEL", "LEVEL", 0.80f, Kind::Cont, nullptr, 0},
};

// FM4 page 0: algorithm, global index, feedback and output level.
const ParamInfo kFm4Src[6] = {
    {"ALGO", "FM ALGORITHM", 0.0f, Kind::Enum, kFm4Algo, 6},
    {"INDEX", "FM INDEX", 0.30f, Kind::Cont, nullptr, 0},
    {"FBK", "FM FEEDBACK", 0.0f, Kind::Cont, nullptr, 0},
    {"LEVEL", "FM LEVEL", 0.75f, Kind::Cont, nullptr, 0},
    {"", "", 0.0f, Kind::Cont, nullptr, 0},
    {"", "", 0.0f, Kind::Cont, nullptr, 0},
};

// FM4 operator pages: ratio, level and a full ADSR per operator.
const ParamInfo kFm4Extra[24] = {
    {"RT1", "OP1 RATIO", 0.111111f, Kind::Enum, kRatio, 10},
    {"L1", "OP1 LEVEL", 0.75f, Kind::Cont, nullptr, 0},
    {"A1", "OP1 ATTACK", 0.0f, Kind::Cont, nullptr, 0},
    {"D1", "OP1 DECAY", 0.35f, Kind::Cont, nullptr, 0},
    {"S1", "OP1 SUSTAIN", 0.70f, Kind::Cont, nullptr, 0},
    {"RL1", "OP1 RELEASE", 0.20f, Kind::Cont, nullptr, 0},
    {"RT2", "OP2 RATIO", 0.111111f, Kind::Enum, kRatio, 10},
    {"L2", "OP2 LEVEL", 0.75f, Kind::Cont, nullptr, 0},
    {"A2", "OP2 ATTACK", 0.0f, Kind::Cont, nullptr, 0},
    {"D2", "OP2 DECAY", 0.35f, Kind::Cont, nullptr, 0},
    {"S2", "OP2 SUSTAIN", 0.70f, Kind::Cont, nullptr, 0},
    {"RL2", "OP2 RELEASE", 0.20f, Kind::Cont, nullptr, 0},
    {"RT3", "OP3 RATIO", 0.111111f, Kind::Enum, kRatio, 10},
    {"L3", "OP3 LEVEL", 0.75f, Kind::Cont, nullptr, 0},
    {"A3", "OP3 ATTACK", 0.0f, Kind::Cont, nullptr, 0},
    {"D3", "OP3 DECAY", 0.35f, Kind::Cont, nullptr, 0},
    {"S3", "OP3 SUSTAIN", 0.70f, Kind::Cont, nullptr, 0},
    {"RL3", "OP3 RELEASE", 0.20f, Kind::Cont, nullptr, 0},
    {"RT4", "OP4 RATIO", 0.111111f, Kind::Enum, kRatio, 10},
    {"L4", "OP4 LEVEL", 0.75f, Kind::Cont, nullptr, 0},
    {"A4", "OP4 ATTACK", 0.0f, Kind::Cont, nullptr, 0},
    {"D4", "OP4 DECAY", 0.35f, Kind::Cont, nullptr, 0},
    {"S4", "OP4 SUSTAIN", 0.70f, Kind::Cont, nullptr, 0},
    {"RL4", "OP4 RELEASE", 0.20f, Kind::Cont, nullptr, 0},
};


inline float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

inline float mapCutoff(float n) {
    return 40.0f * std::pow(2.0f, clamp01(n) * 8.8f);  // 40 Hz .. 17.8 kHz
}

inline float mapTime(float n, float lo, float hi) {
    return lo * std::pow(hi / lo, clamp01(n));
}

inline float lookup(const float* tbl, float ph) {
    ph -= std::floor(ph);
    const float x = ph * 2048.0f;
    const int i0 = int(x) & 2047;
    const int i1 = (i0 + 1) & 2047;
    const float f = x - std::floor(x);
    return tbl[i0] + (tbl[i1] - tbl[i0]) * f;
}

inline int enumIndex(float v, int n) {
    return std::clamp(int(std::lround(v * float(n - 1))), 0, n - 1);
}

// Cytomic TPT state-variable filter. Returns lowpass; bp/hp are derived.
struct SvfOut {
    float lp, bp, hp;
};

inline SvfOut svf(float x, float g, float k, float& ic1, float& ic2) {
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float a2 = g * a1;
    const float a3 = g * a2;
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    return {v2, v1, x - k * v1 - v2};
}

constexpr int kFxSize = 4096;

inline float readDelay(const float* buf, int write, float delay) {
    float pos = float(write) - delay;
    while (pos < 0.0f) pos += float(kFxSize);
    const int i0 = int(pos) & (kFxSize - 1);
    const int i1 = (i0 + 1) & (kFxSize - 1);
    const float frac = pos - std::floor(pos);
    return buf[i0] + (buf[i1] - buf[i0]) * frac;
}

inline float allpass1(float x, float& z, float a) {
    const float y = a * x + z;
    z = x - a * y;
    return y;
}

constexpr int kNotes[Engine::kTracks] = {33, 45, 48, 50, 52, 55, 57, 60};
constexpr uint16_t kMasks[Engine::kTracks] = {
    0x1111, 0x4444, 0x0808, 0x8080, 0x0101, 0x4040, 0x0800, 0x2222,
};
constexpr const char* kNoteNames[Engine::kTracks] = {
    "A1", "A2", "C3", "D3", "E3", "G3", "A3", "C4",
};

int arpSpacingFor(int rate, int base) {
    static const int kNum[7] = {8, 4, 2, 1, 2, 4, 8};
    const int n = kNum[std::clamp(rate, 0, 6)];
    return rate <= 3 ? base * n : std::max(1, base / n);
}

}  // namespace

const ParamInfo& paramInfo(Machine machine, int index) {
    static const ParamInfo kBlank = {"", "", 0.0f, Kind::Cont, nullptr, 0};
    index = std::clamp(index, 0, kParamCount - 1);
    if (index < 6) {
        switch (machine) {
            case Machine::Sampler: return kSamplerSrc[index];
            case Machine::Drum: return kDrumSrc[index];
            case Machine::Granular: return kGranSrc[index];
            case Machine::Physical: return kPhysSrc[index];
            case Machine::Fm4: return kFm4Src[index];
            default: return kInfo[index];
        }
    }
    if (index < 30) return kInfo[index];
    if (index < 54) {
        if (machine == Machine::Fm4) return kFm4Extra[index - 30];
        if (machine == Machine::Granular && index < 32)
            return kGranExtra[index - 30];
        if (machine == Machine::Physical && index < 32)
            return kPhysExtra[index - 30];
        return kBlank;
    }
    if (index >= 54 && index < 60) return kFxInfo[index - 54];
    if (index >= 60 && index < 66) return kSndInfo[index - 60];
    if (index >= kRevBase && index < kRevBase + 6)
        return kRevInfo[index - kRevBase];
    if (index >= kDlyBase && index < kDlyBase + 6)
        return kDlyInfo[index - kDlyBase];
    if (index >= kMstrBase && index < kMstrBase + 6)
        return kMstrInfo[index - kMstrBase];
    if (index >= kTrigBase && index < kTrigBase + 6)
        return kTrigInfo[index - kTrigBase];
    if (index >= kModBase && index < kModBase + 6)
        return kModInfo[index - kModBase];
    if (index >= kMfxBase && index < kMfxBase + 6)
        return kMfxInfo[index - kMfxBase];
    return kBlank;
}

const char* pageLabel(Machine machine, int page) {
    static const char* const kBoreas[kPageCount] = {
        "SRC", "FLT", "AMP", "LFO", "LOF", "MCH",
        "PTN", "SNG", "PRJ", "FX", "SND", "MIX",
        "REV", "DLY", "MST", "TRG", "SET", "MOD",
        "MFX", "UI", "D3", "D4", "D5", "D6"};
    static const char* const kSampler[kPageCount] = {
        "SMP", "FLT", "AMP", "LFO", "LOF", "MCH",
        "PTN", "SNG", "PRJ", "FX", "SND", "MIX",
        "REV", "DLY", "MST", "TRG", "SET", "MOD",
        "MFX", "UI", "D3", "D4", "D5", "D6"};
    static const char* const kDrum[kPageCount] = {
        "DRM", "FLT", "AMP", "LFO", "LOF", "MCH",
        "PTN", "SNG", "PRJ", "FX", "SND", "MIX",
        "REV", "DLY", "MST", "TRG", "SET", "MOD",
        "MFX", "UI", "D3", "D4", "D5", "D6"};
    static const char* const kGranular[kPageCount] = {
        "GRN", "FLT", "AMP", "LFO", "LOF", "MCH",
        "PTN", "SNG", "PRJ", "FX", "SND", "MIX",
        "REV", "DLY", "MST", "TRG", "SET", "MOD",
        "MFX", "UI", "D3", "D4", "D5", "D6"};
    static const char* const kPhysical[kPageCount] = {
        "PHY", "FLT", "AMP", "LFO", "LOF", "MCH",
        "PTN", "SNG", "PRJ", "FX", "SND", "MIX",
        "REV", "DLY", "MST", "TRG", "SET", "MOD",
        "MFX", "UI", "D3", "D4", "D5", "D6"};
    static const char* const kFm4[kPageCount] = {
        "FM4", "FLT", "AMP", "LFO", "LOF", "MCH",
        "PTN", "SNG", "PRJ", "FX", "SND", "MIX",
        "REV", "DLY", "MST", "TRG", "SET", "MOD",
        "MFX", "UI", "D3", "D4", "D5", "D6"};
    page = std::clamp(page, 0, kPageCount - 1);
    switch (machine) {
        case Machine::Sampler: return kSampler[page];
        case Machine::Drum: return kDrum[page];
        case Machine::Granular: return kGranular[page];
        case Machine::Physical: return kPhysical[page];
        case Machine::Fm4: return kFm4[page];
        default: return kBoreas[page];
    }
}

Engine::Engine() {
    for (int t = 0; t < kTracks; ++t) {
        for (int p = 0; p < kParamCount; ++p)
            m_params[t][p].store(paramInfo(Machine::Boreas, p).def,
                                 std::memory_order_relaxed);
        for (int w = 0; w < kWords; ++w)
            m_steps[t][w].store(0, std::memory_order_relaxed);
        m_steps[t][0].store(kMasks[t], std::memory_order_relaxed);
        m_lfoPhase[t] = 0.13f * float(t);
        m_machine[t].store(int(Machine::Boreas), std::memory_order_relaxed);
        m_samplePos[t].store(-1.0f, std::memory_order_relaxed);
        m_grainActivity[t].store(0.0f, std::memory_order_relaxed);
        m_envLevelUi[t].store(0.0f, std::memory_order_relaxed);
        m_envStageUi[t].store(0, std::memory_order_relaxed);
        m_lfoPhaseUi[t].store(0.0f, std::memory_order_relaxed);
        m_machineReset[t].store(false, std::memory_order_relaxed);
        m_lastNote[t].store(kNotes[t], std::memory_order_relaxed);
        for (int step = 0; step < kSteps; ++step) {
            m_stepNote[t][step].store(0, std::memory_order_relaxed);
            m_stepVel[t][step].store(0, std::memory_order_relaxed);
            m_stepProb[t][step].store(100, std::memory_order_relaxed);
            m_stepRatchet[t][step].store(1, std::memory_order_relaxed);
            m_lockMask[t][step].store(0, std::memory_order_relaxed);
            for (int p = 0; p < kLockParams; ++p)
                m_lockValue[t][step][p].store(0.0f, std::memory_order_relaxed);
        }
    }

    const float cut[kTracks] = {0.44f, 0.55f, 0.60f, 0.64f, 0.52f, 0.47f,
                                0.58f, 0.72f};
    for (int t = 0; t < kTracks; ++t)
        m_params[t][pid::Cut].store(cut[t], std::memory_order_relaxed);

    // Track 8 starts as the sampler.
    setMachine(kTracks - 1, Machine::Sampler);
    for (int i = 0; i < kGlobalCount; ++i)
        m_global[i].store(paramInfo(Machine::Boreas, kGlobalBase + i).def,
                          std::memory_order_relaxed);

    for (int i = 0; i < 7; ++i)
        m_motion[i].store(0.0f, std::memory_order_relaxed);
    for (int t = 0; t < kTracks; ++t) {
        for (int s = 0; s < 4; ++s) {
            m_modSource[t][s].store(0, std::memory_order_relaxed);
            m_modDest[t][s].store(0, std::memory_order_relaxed);
            m_modAmount[t][s].store(0.5f, std::memory_order_relaxed);
        }
    }
    for (int pi = 0; pi < kPatternCount; ++pi) {
        for (int t = 0; t < kTracks; ++t) {
            m_patterns[pi].steps[t][0] = kMasks[t];
            for (int s = 0; s < kSteps; ++s) {
                m_patterns[pi].probability[t][s] = 100;
                m_patterns[pi].ratchet[t][s] = 1;
            }
        }
    }
    for (int i = 0; i < kSongSlots; ++i) m_song[i] = uint8_t(i);
    m_patternLoad.store(false, std::memory_order_relaxed);
}

void Engine::resetFx() {
    for (auto& f : m_fx) f = Fx{};
}

void Engine::resetSends() {
    m_reverb.reset();
    m_delay.reset();
    std::fill(m_sendDelayL, m_sendDelayL + kMaxFrames, 0.0f);
    std::fill(m_sendDelayR, m_sendDelayR + kMaxFrames, 0.0f);
    std::fill(m_sendVerbL, m_sendVerbL + kMaxFrames, 0.0f);
    std::fill(m_sendVerbR, m_sendVerbR + kMaxFrames, 0.0f);
    std::fill(m_dlyOutL, m_dlyOutL + kMaxFrames, 0.0f);
    std::fill(m_dlyOutR, m_dlyOutR + kMaxFrames, 0.0f);
    std::fill(m_revOutL, m_revOutL + kMaxFrames, 0.0f);
    std::fill(m_revOutR, m_revOutR + kMaxFrames, 0.0f);
    m_limGain = 1.0f;
    m_dcXL = m_dcYL = m_dcXR = m_dcYR = 0.0f;
}

void Engine::processSends(int frames, float* out, int channels) {
    if (frames <= 0) return;

    dsp::ReverbParams rp;
    rp.type = enumIndex(m_global[0].load(std::memory_order_relaxed),
                        dsp::kReverbCount);
    rp.size = m_global[1].load(std::memory_order_relaxed);
    rp.decay = m_global[2].load(std::memory_order_relaxed);
    rp.damp = m_global[3].load(std::memory_order_relaxed);
    rp.predelay = m_global[4].load(std::memory_order_relaxed);
    rp.ret = m_global[5].load(std::memory_order_relaxed);

    dsp::DelayParams dp;
    dp.type = enumIndex(m_global[6].load(std::memory_order_relaxed),
                        dsp::kDelayTypeCount);
    dp.time = m_global[7].load(std::memory_order_relaxed);
    dp.feedback = m_global[8].load(std::memory_order_relaxed);
    dp.tone = m_global[9].load(std::memory_order_relaxed);
    dp.mod = m_global[10].load(std::memory_order_relaxed);
    dp.ret = m_global[11].load(std::memory_order_relaxed);

    m_delay.setTempo(m_tempo.load(std::memory_order_relaxed));
    m_delay.process(m_dlyOutL, m_dlyOutR, m_sendDelayL, m_sendDelayR,
                    frames, dp);
    m_reverb.process(m_revOutL, m_revOutR, m_sendVerbL, m_sendVerbR,
                     frames, rp);

    const float width = std::clamp(m_global[13].load(), 0.0f, 1.0f) * 2.0f;
    const float master = std::clamp(m_global[14].load(), 0.0f, 1.0f) * 1.5f;
    const float ceiling = 0.5f + 0.5f * std::clamp(
        m_global[12].load(), 0.0f, 1.0f);

    for (int i = 0; i < frames; ++i) {
        float l = out[size_t(i) * channels + 0] +
                  m_dlyOutL[i] + m_revOutL[i];
        float r = channels > 1
                      ? out[size_t(i) * channels + 1] +
                            m_dlyOutR[i] + m_revOutR[i]
                      : l;

        const float mid = (l + r) * 0.5f;
        const float side = (l - r) * 0.5f * width;
        l = (mid + side) * master;
        r = (mid - side) * master;

        m_dcYL = l - m_dcXL + 0.995f * m_dcYL;
        m_dcXL = l;
        l = m_dcYL;
        m_dcYR = r - m_dcXR + 0.995f * m_dcYR;
        m_dcXR = r;
        r = m_dcYR;

        const float peak = std::max(std::fabs(l), std::fabs(r));
        const float target = peak > ceiling ? ceiling / peak : 1.0f;
        if (target < m_limGain)
            m_limGain += (target - m_limGain) * 0.10f;
        else
            m_limGain += (target - m_limGain) * 0.0005f;
        l *= m_limGain;
        r *= m_limGain;

        out[size_t(i) * channels + 0] = std::tanh(l);
        if (channels > 1)
            out[size_t(i) * channels + 1] = std::tanh(r);
    }
}

void Engine::buildSample(int index) {
    Sample& smp = m_samples[index];
    const int n = std::max(1, int(m_sampleRate * 1.5));
    smp.data.assign(size_t(n), 0.0f);

    uint32_t rng = 0x2545F491u;
    float peak = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) / float(m_sampleRate);
        const float tau = 2.0f * kPi * t;
        const float env = std::exp(-2.6f * t);

        float s = 0.55f * std::sin(tau * 180.0f + 1.8f * std::sin(tau * 277.0f)) +
                  0.28f * std::sin(tau * 404.0f) +
                  0.12f * std::sin(tau * 733.0f);

        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float noise = float(int32_t(rng)) * (1.0f / 2147483648.0f);
        s += noise * std::exp(-60.0f * t) * 0.8f;
        s *= env;

        const int fade = 256;
        if (i > n - fade) s *= float(n - i) / float(fade);
        smp.data[size_t(i)] = s;
        peak = std::max(peak, std::fabs(s));
    }
    if (peak > 0.0001f) {
        const float g = 0.9f / peak;
        for (float& v : smp.data) v *= g;
    }
    smp.rate = int(m_sampleRate);
    smp.name = "GENERATED";
}

void Engine::prepare(double sampleRate) {
    m_sampleRate = sampleRate > 0 ? sampleRate : 48000.0;

    for (int i = 0; i < 2048; ++i) {
        const float x = float(i) / 2048.0f;
        const float tau = 2.0f * kPi * x;
        m_table[0][i] = std::sin(tau);
        m_table[1][i] = 1.0f - 4.0f * std::fabs(x - 0.5f);
        m_table[2][i] = 2.0f * x - 1.0f;
        m_table[3][i] = x < 0.5f ? 1.0f : -1.0f;
        m_table[4][i] =
            0.55f * std::sin(tau * 1.41f) + 0.30f * std::sin(tau * 2.73f) +
            0.15f * std::sin(tau * 4.13f);
        m_table[5][i] = std::sin(tau + 2.2f * std::sin(tau * 3.0f)) * 0.8f;
    }

    if (m_samples[0].data.empty() && m_samples[1].data.empty()) {
        buildSample(0);
        m_activeSample.store(0, std::memory_order_relaxed);
    }
    m_reverb.prepare(m_sampleRate);
    m_delay.prepare(m_sampleRate);
    resetFx();
    resetSends();

    for (int t = 0; t < kTracks; ++t) {
        for (int v = 0; v < kVoices; ++v) m_voices[t][v] = Voice{};
        m_activeVoicesUi[t].store(0, std::memory_order_relaxed);
        m_lfoRng[t] = 0x1234567u + uint32_t(t) * 0x9e3779b9u;
        m_liveHeld[t] = 0;
        m_lfoPhase[t] = 0.13f * float(t);
        m_lfoPrevPhase[t] = m_lfoPhase[t];
        m_lfoSH[t] = 0.0f;
        m_lfoSmooth[t] = 0.0f;
        m_samplePos[t].store(-1.0f, std::memory_order_relaxed);
        m_grainActivity[t].store(0.0f, std::memory_order_relaxed);
        m_envLevelUi[t].store(0.0f, std::memory_order_relaxed);
        m_envStageUi[t].store(0, std::memory_order_relaxed);
        m_lfoPhaseUi[t].store(0.0f, std::memory_order_relaxed);
    }
    m_step = -1;
    m_samplesToStep = 0;
    setTempo(m_tempo.load(std::memory_order_relaxed));
}

Machine Engine::machine(int track) const {
    if (track < 0 || track >= kTracks) return Machine::Boreas;
    return Machine(m_machine[track].load(std::memory_order_relaxed));
}

void Engine::setMachine(int track, Machine m) {
    if (track < 0 || track >= kTracks) return;

    const int mi = std::clamp(int(m), 0, kMachineCount - 1);
    m_machine[track].store(mi, std::memory_order_relaxed);
    m_machineReset[track].store(true, std::memory_order_relaxed);

    // Machine source parameters live in 0..5 and the extra bank 30..53.
    for (int p = 0; p < 6; ++p)
        m_params[track][p].store(paramInfo(m, p).def,
                                 std::memory_order_relaxed);
    for (int p = 30; p < 54; ++p)
        m_params[track][p].store(paramInfo(m, p).def,
                                 std::memory_order_relaxed);

    // A, D, S, R, PAN, LEVEL
    static constexpr float kAmpDefaults[kMachineCount][6] = {
        {0.00f, 0.35f, 0.25f, 0.20f, 0.50f, 0.75f},  // BOREAS
        {0.00f, 1.00f, 1.00f, 0.35f, 0.50f, 0.75f},  // SAMPLER
        {0.00f, 0.45f, 0.00f, 0.10f, 0.50f, 0.80f},  // DRUM
        {0.00f, 0.50f, 0.70f, 0.35f, 0.50f, 0.80f},  // GRANULAR
        {0.00f, 0.80f, 0.80f, 0.60f, 0.50f, 0.80f},  // PHYSICAL
        {0.00f, 0.35f, 0.50f, 0.25f, 0.50f, 0.80f},  // FM4
    };
    for (int i = 0; i < 6; ++i)
        m_params[track][pid::Atk + i].store(kAmpDefaults[mi][i],
                                            std::memory_order_relaxed);

    m_srcPage.store(0, std::memory_order_relaxed);
    m_lastNote[track].store(m == Machine::Boreas ? kNotes[track] : 60,
                            std::memory_order_relaxed);
}

void Engine::setParam(int track, int param, float normalized) {
    setParamInternal(track, param, normalized, true);
}

void Engine::setParamBase(int track, int param, float normalized) {
    setParamInternal(track, param, normalized, false);
}

void Engine::setParamInternal(int track, int param, float normalized,
                              bool lockable) {
    if (track < 0 || track >= kTracks) return;
    param = std::clamp(param, 0, kParamCount - 1);
    normalized = clamp01(normalized);
    if (param >= kTrigBase && param < kTrigBase + 4) {
        const int step = selectedStep();
        switch (param) {
            case tpid::Step:
                setSelectedStep(int(std::lround(normalized * (kSteps - 1))));
                break;
            case tpid::Prob:
                setStepProbability(track, step,
                                   int(std::lround(normalized * 100.0f)));
                break;
            case tpid::Ratch:
                setStepRatchet(track, step,
                               1 + int(std::lround(normalized * 7.0f)));
                break;
            default:
                setStepNote(track, step, stepNote(track, step),
                            std::clamp(int(std::lround(normalized * 127.0f)),
                                       1, 127));
                break;
        }
        return;
    }
    if (param == tpid::Swing) {
        setSwing(0.5f + normalized * 0.25f);
        return;
    }
    if (param >= kModBase && param < kModBase + 4) {
        const int slot = m_modSlot.load(std::memory_order_relaxed);
        if (param == mpid::Slot) {
            m_modSlot.store(std::clamp(int(std::lround(normalized * 3.0f)),
                                       0, 3), std::memory_order_relaxed);
        } else if (param == mpid::Source) {
            m_modSource[track][slot].store(
                uint8_t(std::clamp(int(std::lround(normalized * 6.0f)), 0, 6)),
                std::memory_order_relaxed);
        } else if (param == mpid::Dest) {
            m_modDest[track][slot].store(
                uint8_t(std::clamp(int(std::lround(normalized * 5.0f)), 0, 5)),
                std::memory_order_relaxed);
        } else {
            m_modAmount[track][slot].store(clamp01(normalized),
                                           std::memory_order_relaxed);
        }
        return;
    }
    if (param >= kGlobalBase && param < kGlobalEnd) {
        m_global[param - kGlobalBase].store(clamp01(normalized),
                                            std::memory_order_relaxed);
        return;
    }
    if (param >= 66 && param < kMfxBase) return;
    if (param >= kMfxBase + 6) return;
    if (lockable && param < kLockParams) {
        const int step = paramEditStep();
        if (step >= 0) {
            m_lockValue[track][step][param].store(
                clamp01(normalized), std::memory_order_relaxed);
            m_lockMask[track][step].fetch_or(uint64_t(1) << param,
                                             std::memory_order_relaxed);
            return;
        }
    }
    m_params[track][param].store(clamp01(normalized), std::memory_order_relaxed);
}

float Engine::param(int track, int param) const {
    if (track < 0 || track >= kTracks) return 0.0f;
    param = std::clamp(param, 0, kParamCount - 1);
    if (param >= kGlobalBase && param < kGlobalEnd)
        return m_global[param - kGlobalBase].load(std::memory_order_relaxed);
    if (param == tpid::Swing)
        return (swing() - 0.5f) / 0.25f;
    if (param >= kModBase && param < kModBase + 4) {
        const int slot = m_modSlot.load(std::memory_order_relaxed);
        switch (param) {
            case mpid::Slot: return float(slot) / 3.0f;
            case mpid::Source:
                return float(modSource(track, slot)) / 6.0f;
            case mpid::Dest:
                return float(modDest(track, slot)) / 5.0f;
            default: return modAmount(track, slot);
        }
    }
    if (param >= kTrigBase && param < kTrigBase + 4) {
        const int step = selectedStep();
        switch (param) {
            case tpid::Step: return float(step) / float(kSteps - 1);
            case tpid::Prob:
                return float(stepProbability(track, step)) / 100.0f;
            case tpid::Ratch:
                return float(stepRatchet(track, step) - 1) / 7.0f;
            default: {
                const int vel = stepVelocity(track, step);
                return float(vel > 0 ? vel : 127) / 127.0f;
            }
        }
    }
    return m_params[track][param].load(std::memory_order_relaxed);
}

int Engine::uiValue(int track, int p) const {
    return int(std::lround(param(track, p) * 127.0f));
}

const char* Engine::uiText(int track, int p, char* buf, int n) const {
    const ParamInfo& info = paramInfo(machine(track), p);
    const int lock = paramDisplayStep();
    const float v = clamp01(lock >= 0 ? paramValue(track, lock, p)
                                      : param(track, p));
    if (info.kind == Kind::Enum)
        return info.labels[enumIndex(v, info.labelCount)];

    if (p >= kTrigBase && p < kTrigBase + 4) {
        const int step = selectedStep();
        switch (p) {
            case tpid::Step:
                std::snprintf(buf, size_t(n), "%d", step + 1);
                break;
            case tpid::Prob:
                std::snprintf(buf, size_t(n), "%d%%",
                              stepProbability(track, step));
                break;
            case tpid::Ratch:
                std::snprintf(buf, size_t(n), "%dX",
                              stepRatchet(track, step));
                break;
            default: {
                const int vel = stepVelocity(track, step);
                std::snprintf(buf, size_t(n), "%d", vel > 0 ? vel : 127);
                break;
            }
        }
        return buf;
    }

    if (p == tpid::Swing) {
        std::snprintf(buf, size_t(n), "%d%%",
                      int(std::lround(swing() * 100.0f)));
        return buf;
    }
    if (p == mfx::Gate) {
        std::snprintf(buf, size_t(n), "%d%%",
                      int(std::lround(v * 100.0f)));
        return buf;
    }

    if (p >= kModBase && p < kModBase + 4) {
        static const char* const kSources[7] = {
            "OFF", "ACCX", "ACCY", "ACCZ", "GYRX", "GYRY", "GYRZ"};
        static const char* const kDests[6] = {
            "CUT", "PIT", "PD", "AMP", "PAN", "RAT"};
        const int slot = m_modSlot.load(std::memory_order_relaxed);
        if (p == mpid::Slot) {
            std::snprintf(buf, size_t(n), "S%d", slot + 1);
        } else if (p == mpid::Source) {
            std::snprintf(buf, size_t(n), "%s",
                          kSources[std::clamp(modSource(track, slot), 0, 6)]);
        } else if (p == mpid::Dest) {
            std::snprintf(buf, size_t(n), "%s",
                          kDests[std::clamp(modDest(track, slot), 0, 5)]);
        } else {
            const int percent =
                int(std::lround((modAmount(track, slot) * 2.0f - 1.0f) *
                                100.0f));
            std::snprintf(buf, size_t(n), "%+d%%", percent);
        }
        return buf;
    }

    // The send page and the effects pages use physical units rather than
    // the generic 0..127 display.
    if (p >= 60 && p < 64) {
        std::snprintf(buf, size_t(n), "%d%%", int(std::lround(v * 100.0f)));
        return buf;
    }
    if (p >= kRevBase && p < kRevBase + 6) {
        const int row = p - kRevBase;
        const int rt = enumIndex(
            m_global[0].load(std::memory_order_relaxed), dsp::kReverbCount);
        if (row == 1 || row == 3 || row == 5) {
            std::snprintf(buf, size_t(n), "%d%%",
                          int(std::lround(v * 100.0f)));
        } else if (row == 2) {
            std::snprintf(buf, size_t(n), "%.1fS",
                          double(dsp::Reverb::rt60(rt, v)));
        } else if (row == 4) {
            const float ms = v * dsp::Reverb::predelayMaxMs(rt);
            std::snprintf(buf, size_t(n), "%dMS", int(std::lround(ms)));
        } else {
            std::snprintf(buf, size_t(n), "%d%%",
                          int(std::lround(v * 100.0f)));
        }
        return buf;
    }
    if (p >= kDlyBase && p < kDlyBase + 6) {
        const int row = p - kDlyBase;
        const int dt = enumIndex(
            m_global[kDlyBase - kGlobalBase].load(std::memory_order_relaxed),
            dsp::kDelayTypeCount);
        if (row == 1 && dt == int(dsp::DelayType::Sync)) {
            std::snprintf(buf, size_t(n), "%s",
                          dsp::Delay::syncLabel(dsp::Delay::syncIndex(v)));
        } else if (row == 1) {
            const float ms = dsp::Delay::timeSeconds(dt, v) * 1000.0f;
            if (ms >= 1000.0f)
                std::snprintf(buf, size_t(n), "%.2fS", double(ms / 1000.0f));
            else
                std::snprintf(buf, size_t(n), "%dMS", int(std::lround(ms)));
        } else if (row == 4 && dt == int(dsp::DelayType::Pitch)) {
            std::snprintf(buf, size_t(n), "%+d",
                          dsp::Delay::pitchSemis(v));
        } else if (row == 4 && dt == int(dsp::DelayType::Multitap)) {
            std::snprintf(buf, size_t(n), "P%d",
                          std::clamp(int(v * 2.999f), 0, 2) + 1);
        } else {
            std::snprintf(buf, size_t(n), "%d%%",
                          int(std::lround(v * 100.0f)));
        }
        return buf;
    }
    if (p >= kMstrBase && p < kMstrBase + 6) {
        const int row = p - kMstrBase;
        if (row == 0) {
            const float ceiling = 0.5f + 0.5f * v;
            std::snprintf(buf, size_t(n), "%.1fDB",
                          double(20.0f * std::log10(ceiling)));
        } else if (row == 1) {
            std::snprintf(buf, size_t(n), "%d%%",
                          int(std::lround(v * 100.0f)));
        } else if (row == 2) {
            const float gain = v * 1.5f;
            if (gain < 0.001f)
                std::snprintf(buf, size_t(n), "-INF");
            else
                std::snprintf(buf, size_t(n), "%.1fDB",
                              double(20.0f * std::log10(gain)));
        } else {
            std::snprintf(buf, size_t(n), "-");
        }
        return buf;
    }

    const float d = info.dispMin + v * (info.dispMax - info.dispMin);
    if (info.decimals == 0) {
        const int iv = int(std::lround(d));
        if (info.signedDisp)
            std::snprintf(buf, size_t(n), "%+d", iv);
        else
            std::snprintf(buf, size_t(n), "%d", iv);
    } else {
        std::snprintf(buf, size_t(n), "%.*f", info.decimals, double(d));
    }
    return buf;
}

const float* Engine::sampleData(int& count) const {
    const Sample& smp =
        m_samples[m_activeSample.load(std::memory_order_relaxed)];
    count = int(smp.data.size());
    return smp.data.empty() ? nullptr : smp.data.data();
}

void Engine::loadSample(std::vector<float> data, int rate, std::string name) {
    if (data.empty()) return;
    const int next = 1 - m_activeSample.load(std::memory_order_relaxed);
    m_samples[next].data = std::move(data);
    m_samples[next].rate = rate > 0 ? rate : int(m_sampleRate);
    m_samples[next].name = std::move(name);
    m_activeSample.store(next, std::memory_order_relaxed);
    m_sampleChanged.store(true, std::memory_order_relaxed);
}

const std::string& Engine::sampleName() const {
    return m_samples[m_activeSample.load(std::memory_order_relaxed)].name;
}

float Engine::samplePosition(int track) const {
    if (track < 0 || track >= kTracks) return -1.0f;
    return m_samplePos[track].load(std::memory_order_relaxed);
}

float Engine::grainActivity(int track) const {
    if (track < 0 || track >= kTracks) return 0.0f;
    return m_grainActivity[track].load(std::memory_order_relaxed);
}

void Engine::toggleStep(int track, int step) {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return;
    const int word = step >> 5;
    m_steps[track][word].fetch_xor(uint32_t(1u) << (step & 31),
                                   std::memory_order_relaxed);
}

bool Engine::stepActive(int track, int step) const {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return false;
    const int word = step >> 5;
    return ((m_steps[track][word].load(std::memory_order_relaxed) >>
             (step & 31)) & 1u) != 0u;
}

uint16_t Engine::pageMask(int track, int page) const {
    if (track < 0 || track >= kTracks) return 0;
    const int base = page * kStepsPerPage;
    uint16_t out = 0;
    for (int i = 0; i < kStepsPerPage; ++i)
        if (stepActive(track, base + i)) out |= uint16_t(1u << i);
    return out;
}

uint16_t Engine::stepMask(int track) const {
    return pageMask(track, m_stepPage.load(std::memory_order_relaxed));
}

void Engine::clearTrack(int track) {
    if (track < 0 || track >= kTracks) return;
    for (int w = 0; w < kWords; ++w)
        m_steps[track][w].store(0, std::memory_order_relaxed);
}

void Engine::setPatternLength(int steps) {
    steps = std::clamp(steps, 1, kSteps);
    m_patternLength.store(steps, std::memory_order_relaxed);
    const int maxPage = (steps + kStepsPerPage - 1) / kStepsPerPage - 1;
    if (m_stepPage.load(std::memory_order_relaxed) > maxPage)
        m_stepPage.store(maxPage, std::memory_order_relaxed);
}

int Engine::patternLength() const {
    return m_patternLength.load(std::memory_order_relaxed);
}

void Engine::setStepPage(int page) {
    const int len = m_patternLength.load(std::memory_order_relaxed);
    const int maxPage = (len + kStepsPerPage - 1) / kStepsPerPage - 1;
    page = std::clamp(page, 0, maxPage);
    m_stepPage.store(page, std::memory_order_relaxed);
    m_selectedStep.store(page * kStepsPerPage, std::memory_order_relaxed);
}

int Engine::stepPage() const {
    return m_stepPage.load(std::memory_order_relaxed);
}

void Engine::noteOn(int track, int note, int velocity) {
    if (track < 0 || track >= kTracks) return;
    note = std::clamp(note, 0, 127);
    velocity = std::clamp(velocity, 1, 127);
    pushEvent({1, uint8_t(track), uint8_t(note), uint8_t(velocity)});
    m_lastNote[track].store(note, std::memory_order_relaxed);

    if (m_recording.load(std::memory_order_relaxed)) {
        const bool live = m_playing.load(std::memory_order_relaxed);
        const int step = live ? m_playhead.load(std::memory_order_relaxed)
                              : selectedStep();
        if (step >= 0) {
            if (live) {
                addStepNote(track, step, note, velocity);
            } else if (m_recordHeld.fetch_add(
                           1, std::memory_order_relaxed) == 0) {
                // First note of a step-entry group replaces the old chord.
                setStepNote(track, step, note, velocity);
            } else {
                addStepNote(track, step, note, velocity);
            }
        }
    }
}

void Engine::noteOff(int track, int note) {
    if (track < 0 || track >= kTracks) return;
    pushEvent({0, uint8_t(track), uint8_t(std::clamp(note, 0, 127)), 0});

    if (!m_recording.load(std::memory_order_relaxed) ||
        m_playing.load(std::memory_order_relaxed))
        return;
    const int previous = m_recordHeld.fetch_sub(1, std::memory_order_relaxed);
    if (previous <= 0) {
        m_recordHeld.store(0, std::memory_order_relaxed);
        return;
    }
    if (previous == 1) {
        const int len = std::clamp(
            m_patternLength.load(std::memory_order_relaxed), 1, kSteps);
        setSelectedStep((selectedStep() + 1) % len);
    }
}

void Engine::setRecording(bool on) {
    m_recordHeld.store(0, std::memory_order_relaxed);
    m_recording.store(on, std::memory_order_relaxed);
}

bool Engine::recording() const {
    return m_recording.load(std::memory_order_relaxed);
}

int Engine::lastNote(int track) const {
    if (track < 0 || track >= kTracks) return 60;
    return m_lastNote[track].load(std::memory_order_relaxed);
}

int Engine::activeVoiceCount(int track) const {
    if (track < 0 || track >= kTracks) return 0;
    return m_activeVoicesUi[track].load(std::memory_order_relaxed);
}

void Engine::formatNote(int note, char* buf, int n) {
    static const char* const kNames[12] = {"C", "C#", "D", "D#", "E", "F",
                                           "F#", "G", "G#", "A", "A#", "B"};
    note = std::clamp(note, 0, 127);
    std::snprintf(buf, size_t(n), "%s%d", kNames[note % 12], note / 12 - 1);
}

void Engine::setStepNote(int track, int step, int note, int velocity) {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return;
    for (int i = 0; i < kChordNotes - 1; ++i) {
        m_stepChordNote[track][step][i].store(0, std::memory_order_relaxed);
        m_stepChordVel[track][step][i].store(0, std::memory_order_relaxed);
    }
    if (note < 0) {
        m_stepNote[track][step].store(0, std::memory_order_relaxed);
        m_stepVel[track][step].store(0, std::memory_order_relaxed);
        return;
    }
    note = std::clamp(note, 0, 127);
    m_stepNote[track][step].store(uint8_t(note + 1), std::memory_order_relaxed);
    m_stepVel[track][step].store(uint8_t(std::clamp(velocity, 1, 127)),
                                 std::memory_order_relaxed);
    const int word = step >> 5;
    m_steps[track][word].fetch_or(uint32_t(1u) << (step & 31),
                                  std::memory_order_relaxed);
}

void Engine::setStepChord(int track, int step, const int* notes,
                          const int* velocities, int count) {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return;
    count = std::clamp(count, 0, kChordNotes);
    for (int i = 0; i < kChordNotes - 1; ++i) {
        m_stepChordNote[track][step][i].store(0, std::memory_order_relaxed);
        m_stepChordVel[track][step][i].store(0, std::memory_order_relaxed);
    }
    if (count == 0) {
        m_stepNote[track][step].store(0, std::memory_order_relaxed);
        m_stepVel[track][step].store(0, std::memory_order_relaxed);
        return;
    }
    const int root = std::clamp(notes[0], 0, 127);
    m_stepNote[track][step].store(uint8_t(root + 1),
                                  std::memory_order_relaxed);
    m_stepVel[track][step].store(
        uint8_t(std::clamp(velocities[0], 1, 127)),
        std::memory_order_relaxed);
    for (int i = 1; i < count; ++i) {
        m_stepChordNote[track][step][i - 1].store(
            uint8_t(std::clamp(notes[i], 0, 127) + 1),
            std::memory_order_relaxed);
        m_stepChordVel[track][step][i - 1].store(
            uint8_t(std::clamp(velocities[i], 1, 127)),
            std::memory_order_relaxed);
    }
    const int word = step >> 5;
    m_steps[track][word].fetch_or(uint32_t(1u) << (step & 31),
                                  std::memory_order_relaxed);
}

void Engine::addStepNote(int track, int step, int note, int velocity) {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return;
    note = std::clamp(note, 0, 127);
    velocity = std::clamp(velocity, 1, 127);
    // Recording into an inactive step replaces its old chord data. An
    // active step appends, which is how chords are entered.
    if (!stepActive(track, step)) {
        setStepNote(track, step, note, velocity);
        return;
    }
    const int count = stepChordCount(track, step);
    for (int i = 0; i < count; ++i) {
        if (stepChordNote(track, step, i) == note) {
            if (i == 0)
                m_stepVel[track][step].store(uint8_t(velocity),
                                             std::memory_order_relaxed);
            else
                m_stepChordVel[track][step][i - 1].store(
                    uint8_t(velocity), std::memory_order_relaxed);
            return;
        }
    }
    if (count == 0) {
        setStepNote(track, step, note, velocity);
        return;
    }
    const int slot = std::min(count - 1, kChordNotes - 2);
    m_stepChordNote[track][step][slot].store(uint8_t(note + 1),
                                             std::memory_order_relaxed);
    m_stepChordVel[track][step][slot].store(uint8_t(velocity),
                                            std::memory_order_relaxed);
    if (count < kChordNotes) {
        const int word = step >> 5;
        m_steps[track][word].fetch_or(uint32_t(1u) << (step & 31),
                                      std::memory_order_relaxed);
    }
}

int Engine::stepNote(int track, int step) const {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return -1;
    const uint8_t v = m_stepNote[track][step].load(std::memory_order_relaxed);
    return v ? int(v) - 1 : -1;
}

int Engine::stepVelocity(int track, int step) const {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return 0;
    return int(m_stepVel[track][step].load(std::memory_order_relaxed));
}

int Engine::stepChordCount(int track, int step) const {
    if (stepNote(track, step) < 0) return 0;
    int count = 1;
    for (int i = 0; i < kChordNotes - 1; ++i) {
        if (m_stepChordNote[track][step][i].load(
                std::memory_order_relaxed) == 0)
            break;
        ++count;
    }
    return count;
}

int Engine::stepChordNote(int track, int step, int index) const {
    if (index == 0) return stepNote(track, step);
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps ||
        index < 0 || index >= kChordNotes)
        return -1;
    const uint8_t v = m_stepChordNote[track][step][index - 1].load(
        std::memory_order_relaxed);
    return v ? int(v) - 1 : -1;
}

int Engine::stepChordVelocity(int track, int step, int index) const {
    if (index == 0) return stepVelocity(track, step);
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps ||
        index < 0 || index >= kChordNotes)
        return 0;
    return int(m_stepChordVel[track][step][index - 1].load(
        std::memory_order_relaxed));
}

uint16_t Engine::pageChordMask(int track, int page) const {
    if (track < 0 || track >= kTracks) return 0;
    const int base = page * kStepsPerPage;
    uint16_t out = 0;
    for (int i = 0; i < kStepsPerPage; ++i)
        if (stepChordCount(track, base + i) > 1)
            out |= uint16_t(1u << i);
    return out;
}

void Engine::setStepProbability(int track, int step, int percent) {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return;
    m_stepProb[track][step].store(
        uint8_t(std::clamp(percent, 0, 100)), std::memory_order_relaxed);
}

int Engine::stepProbability(int track, int step) const {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return 100;
    return int(m_stepProb[track][step].load(std::memory_order_relaxed));
}

void Engine::setStepRatchet(int track, int step, int count) {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return;
    m_stepRatchet[track][step].store(
        uint8_t(std::clamp(count, 1, 8)), std::memory_order_relaxed);
}

int Engine::stepRatchet(int track, int step) const {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return 1;
    return int(m_stepRatchet[track][step].load(std::memory_order_relaxed));
}

void Engine::setSelectedStep(int step) {
    const int len = std::clamp(
        m_patternLength.load(std::memory_order_relaxed), 1, kSteps);
    step = std::clamp(step, 0, len - 1);
    m_selectedStep.store(step, std::memory_order_relaxed);
    m_stepPage.store(step / kStepsPerPage, std::memory_order_relaxed);
}

int Engine::selectedStep() const {
    return m_selectedStep.load(std::memory_order_relaxed);
}

void Engine::setSwing(float amount) {
    m_swing.store(std::clamp(amount, 0.5f, 0.75f),
                  std::memory_order_relaxed);
}

float Engine::swing() const {
    return m_swing.load(std::memory_order_relaxed);
}

void Engine::setMotionSource(int source, float value) {
    if (source < 1 || source > 6) return;
    m_motion[source].store(std::clamp(value, -1.0f, 1.0f),
                           std::memory_order_relaxed);
}

float Engine::motionSource(int source) const {
    if (source < 0 || source > 6) return 0.0f;
    return m_motion[source].load(std::memory_order_relaxed);
}

void Engine::setModSlot(int track, int slot, int source, int dest,
                        float amount) {
    if (track < 0 || track >= kTracks || slot < 0 || slot >= 4) return;
    m_modSource[track][slot].store(
        uint8_t(std::clamp(source, 0, 6)), std::memory_order_relaxed);
    m_modDest[track][slot].store(
        uint8_t(std::clamp(dest, 0, 5)), std::memory_order_relaxed);
    m_modAmount[track][slot].store(clamp01(amount),
                                   std::memory_order_relaxed);
}

int Engine::modSource(int track, int slot) const {
    if (track < 0 || track >= kTracks || slot < 0 || slot >= 4) return 0;
    return int(m_modSource[track][slot].load(std::memory_order_relaxed));
}

int Engine::modDest(int track, int slot) const {
    if (track < 0 || track >= kTracks || slot < 0 || slot >= 4) return 0;
    return int(m_modDest[track][slot].load(std::memory_order_relaxed));
}

float Engine::modAmount(int track, int slot) const {
    if (track < 0 || track >= kTracks || slot < 0 || slot >= 4) return 0.5f;
    return m_modAmount[track][slot].load(std::memory_order_relaxed);
}

void Engine::setLockStep(int step) {
    m_lockStep.store(step >= 0 && step < kSteps ? step : -1,
                     std::memory_order_relaxed);
}

int Engine::lockStep() const {
    return m_lockStep.load(std::memory_order_relaxed);
}

float Engine::paramValue(int track, int step, int param) const {
    if (track < 0 || track >= kTracks) return 0.0f;
    if (param < 0 || param >= kLockParams) return this->param(track, param);
    if (step >= 0 && step < kSteps) {
        const uint64_t mask = m_lockMask[track][step].load(std::memory_order_relaxed);
        if ((mask >> param) & 1u)
            return m_lockValue[track][step][param].load(std::memory_order_relaxed);
    }
    return this->param(track, param);
}

bool Engine::stepLocked(int track, int step, int param) const {
    if (track < 0 || track >= kTracks || step < 0 || step >= kSteps) return false;
    if (param < 0 || param >= kLockParams) return false;
    const uint64_t mask = m_lockMask[track][step].load(std::memory_order_relaxed);
    return ((mask >> param) & 1u) != 0u;
}

uint16_t Engine::lockedSteps(int track, int page) const {
    if (track < 0 || track >= kTracks) return 0;
    const int base = page * kStepsPerPage;
    uint16_t out = 0;
    for (int i = 0; i < kStepsPerPage; ++i) {
        const int step = base + i;
        if (step < kSteps &&
            m_lockMask[track][step].load(std::memory_order_relaxed) != 0ull)
            out |= uint16_t(1u << i);
    }
    return out;
}

float Engine::pval(int track, int param) const {
    if (track < 0 || track >= kTracks) return 0.0f;
    if (param >= kGlobalBase && param < kGlobalEnd)
        return m_global[param - kGlobalBase].load(std::memory_order_relaxed);
    if (param < 0 || param >= kLockParams) return this->param(track, param);
    if (m_step >= 0 && m_step < kSteps) {
        const uint32_t mask =
            m_lockMask[track][m_step].load(std::memory_order_relaxed);
        if ((mask >> param) & 1u)
            return m_lockValue[track][m_step][param].load(std::memory_order_relaxed);
    }
    return this->param(track, param);
}

void Engine::pushEvent(const NoteEvent& e) {
    const uint32_t h = m_evHead.load(std::memory_order_relaxed);
    const uint32_t t = m_evTail.load(std::memory_order_acquire);
    if (h - t >= uint32_t(kEventQueue)) return;
    m_events[h % kEventQueue] = e;
    m_evHead.store(h + 1, std::memory_order_release);
}

void Engine::drainEvents() {
    uint32_t t = m_evTail.load(std::memory_order_relaxed);
    const uint32_t h = m_evHead.load(std::memory_order_acquire);
    while (t != h) {
        handleEvent(m_events[t % kEventQueue]);
        ++t;
    }
    m_evTail.store(t, std::memory_order_release);
}

void Engine::handleEvent(const NoteEvent& e) {
    if (e.track >= kTracks) return;
    const int note = std::clamp(int(e.note), 0, 127);
    const int word = note >> 6;
    const uint64_t bit = uint64_t(1) << (note & 63);
    const bool arp = enumIndex(pval(e.track, mfx::Arp), 5) != 0;
    if (e.kind == 1) {
        ++m_liveHeld[e.track];
        m_liveMask[e.track][word] |= bit;
        m_liveVel[e.track] = e.velocity;
        if (!arp)
            triggerLiveFx(e.track, note, e.velocity);
    } else {
        m_liveMask[e.track][word] &= ~bit;
        if (m_liveHeld[e.track] > 0) --m_liveHeld[e.track];
        if (arp) {
            if (m_liveHeld[e.track] == 0) {
                ArpRuntime& a = m_arp[e.track];
                if (a.voice >= 0 && m_voices[e.track][a.voice].active)
                    m_voices[e.track][a.voice].gate = 1;
                a = ArpRuntime{};
            }
            return;
        }
        for (int i = 0; i < kVoices; ++i) {
            Voice& v = m_voices[e.track][i];
            if (v.active && v.live && v.sourceNote == note) {
                v.gate = 1;
                v.live = false;
            }
        }
    }
}

void Engine::capturePattern(int index) {
    if (index < 0 || index >= kPatternCount) return;
    Pattern& p = m_patterns[index];
    p.length = m_patternLength.load(std::memory_order_relaxed);
    p.swing = swing();
    for (int t = 0; t < kTracks; ++t) {
        for (int w = 0; w < kWords; ++w)
            p.steps[t][w] = m_steps[t][w].load(std::memory_order_relaxed);
        for (int step = 0; step < kSteps; ++step) {
            p.note[t][step] =
                m_stepNote[t][step].load(std::memory_order_relaxed);
            p.velocity[t][step] =
                m_stepVel[t][step].load(std::memory_order_relaxed);
            for (int c = 0; c < kChordNotes - 1; ++c) {
                p.chordNote[t][step][c] =
                    m_stepChordNote[t][step][c].load(
                        std::memory_order_relaxed);
                p.chordVelocity[t][step][c] =
                    m_stepChordVel[t][step][c].load(
                        std::memory_order_relaxed);
            }
            p.probability[t][step] =
                m_stepProb[t][step].load(std::memory_order_relaxed);
            p.ratchet[t][step] =
                m_stepRatchet[t][step].load(std::memory_order_relaxed);
            p.lockMask[t][step] =
                m_lockMask[t][step].load(std::memory_order_relaxed);
            for (int q = 0; q < kLockParams; ++q)
                p.lockValue[t][step][q] =
                    m_lockValue[t][step][q].load(std::memory_order_relaxed);
        }
    }
}

void Engine::loadPatternLive(int index) {
    if (index < 0 || index >= kPatternCount) return;
    const Pattern& p = m_patterns[index];
    m_patternLength.store(std::clamp(p.length, 1, kSteps),
                          std::memory_order_relaxed);
    m_swing.store(std::clamp(p.swing, 0.5f, 0.75f),
                  std::memory_order_relaxed);
    m_stepPage.store(0, std::memory_order_relaxed);
    for (int t = 0; t < kTracks; ++t) {
        for (int w = 0; w < kWords; ++w)
            m_steps[t][w].store(p.steps[t][w], std::memory_order_relaxed);
        for (int step = 0; step < kSteps; ++step) {
            m_stepNote[t][step].store(p.note[t][step],
                                      std::memory_order_relaxed);
            m_stepVel[t][step].store(p.velocity[t][step],
                                     std::memory_order_relaxed);
            for (int c = 0; c < kChordNotes - 1; ++c) {
                m_stepChordNote[t][step][c].store(
                    p.chordNote[t][step][c], std::memory_order_relaxed);
                m_stepChordVel[t][step][c].store(
                    p.chordVelocity[t][step][c], std::memory_order_relaxed);
            }
            m_stepProb[t][step].store(p.probability[t][step],
                                      std::memory_order_relaxed);
            m_stepRatchet[t][step].store(p.ratchet[t][step],
                                         std::memory_order_relaxed);
            m_lockMask[t][step].store(p.lockMask[t][step],
                                      std::memory_order_relaxed);
            for (int q = 0; q < kLockParams; ++q)
                m_lockValue[t][step][q].store(p.lockValue[t][step][q],
                                              std::memory_order_relaxed);
        }
    }
}

int Engine::currentPattern() const {
    return m_currentPattern.load(std::memory_order_relaxed);
}

void Engine::selectPattern(int pattern) {
    if (pattern < 0 || pattern >= kPatternCount) return;
    const int current = m_currentPattern.load(std::memory_order_relaxed);
    if (pattern == current) return;
    capturePattern(current);
    m_pendingPattern.store(pattern, std::memory_order_relaxed);
    m_patternLoad.store(true, std::memory_order_release);
    m_currentPattern.store(pattern, std::memory_order_relaxed);
}

int Engine::songSlot(int slot) const {
    if (slot < 0 || slot >= kSongSlots) return 0;
    return m_song[slot];
}

void Engine::setSongSlot(int slot, int pattern) {
    if (slot < 0 || slot >= kSongSlots) return;
    m_song[slot] = uint8_t(std::clamp(pattern, 0, kPatternCount - 1));
}

void Engine::setSongMode(bool on) {
    m_songMode.store(on, std::memory_order_relaxed);
    if (on) {
        m_songPos.store(0, std::memory_order_relaxed);
        selectPattern(m_song[0]);
    }
}

bool Engine::songMode() const {
    return m_songMode.load(std::memory_order_relaxed);
}

int Engine::songPosition() const {
    return m_songPos.load(std::memory_order_relaxed);
}

const std::string& Engine::projectName() const {
    return m_projectName;
}

void Engine::setSamplePath(const std::string& path) {
    m_samplePath = path;
}

const std::string& Engine::samplePath() const {
    return m_samplePath;
}

void Engine::setPlaying(bool playing) {
    m_recordHeld.store(0, std::memory_order_relaxed);
    if (playing && !m_playing.load(std::memory_order_relaxed))
        m_restart.store(true, std::memory_order_relaxed);
    if (!playing) {
        m_allNotesOff.store(true, std::memory_order_relaxed);
        m_playhead.store(-1, std::memory_order_relaxed);
    }
    m_playing.store(playing, std::memory_order_relaxed);
}

bool Engine::playing() const { return m_playing.load(std::memory_order_relaxed); }

void Engine::setTempo(float bpm) {
    bpm = std::clamp(bpm, 30.0f, 300.0f);
    m_tempo.store(bpm, std::memory_order_relaxed);
    m_samplesPerStep = std::max(1, int(m_sampleRate * 60.0 / double(bpm) / 4.0));
}

float Engine::tempo() const { return m_tempo.load(std::memory_order_relaxed); }

void Engine::syncToHostPosition(double ppqPosition) {
    const int len = std::clamp(
        m_patternLength.load(std::memory_order_relaxed), 1, kSteps);
    const double steps = ppqPosition * 4.0;
    int step = int(std::floor(std::fmod(steps, double(len))));
    if (step < 0) step += len;
    // render() advances into the synced step at the first sample.
    m_step = (step + len - 1) % len;
    m_samplesToStep = 0;
    m_playhead.store(step, std::memory_order_relaxed);
    m_restart.store(false, std::memory_order_relaxed);
    m_allNotesOff.store(true, std::memory_order_relaxed);
}

void Engine::setMasterVolume(float volume) {
    m_global[kMstrBase - kGlobalBase + 2].store(
        clamp01(volume), std::memory_order_relaxed);
}

float Engine::masterVolume() const {
    return m_global[kMstrBase - kGlobalBase + 2].load(
        std::memory_order_relaxed);
}

void Engine::setTheme(int theme) {
    m_theme.store(std::clamp(theme, 0, 3), std::memory_order_relaxed);
}

int Engine::theme() const {
    return m_theme.load(std::memory_order_relaxed);
}

void Engine::setThemeScope(int scope) {
    m_themeScope.store(std::clamp(scope, 0, 1), std::memory_order_relaxed);
}

int Engine::themeScope() const {
    return m_themeScope.load(std::memory_order_relaxed);
}

void Engine::setMidiOut(bool on) {
    if (!on) m_midiFlush.store(true, std::memory_order_relaxed);
    m_midiOut.store(on, std::memory_order_relaxed);
}

bool Engine::midiOut() const {
    return m_midiOut.load(std::memory_order_relaxed);
}

void Engine::setMidiFocus(bool on) {
    m_midiFocus.store(on, std::memory_order_relaxed);
}

bool Engine::midiFocus() const {
    return m_midiFocus.load(std::memory_order_relaxed);
}

void Engine::setPopupMode(int mode) {
    m_popupMode.store(std::clamp(mode, 0, 2), std::memory_order_relaxed);
}

int Engine::popupMode() const {
    return m_popupMode.load(std::memory_order_relaxed);
}

int Engine::midiInputCount() const {
    return int(m_midiInputCount.load(std::memory_order_relaxed));
}

void Engine::midiNoteOn(int channel, int note, int velocity) {
    m_midiInputCount.fetch_add(1, std::memory_order_relaxed);
    const int selected = track();
    const int target = (midiFocus() || channel < 0 || channel >= kTracks)
                           ? selected : channel;
    noteOn(target, note, velocity);
}

void Engine::midiNoteOff(int channel, int note) {
    m_midiInputCount.fetch_add(1, std::memory_order_relaxed);
    const int selected = track();
    const int target = (midiFocus() || channel < 0 || channel >= kTracks)
                           ? selected : channel;
    noteOff(target, note);
}

void Engine::pushMidi(uint8_t status, uint8_t data1, uint8_t data2) {
    if (!m_midiOut.load(std::memory_order_relaxed)) return;
    const uint32_t h = m_midiHead.load(std::memory_order_relaxed);
    const uint32_t t = m_midiTail.load(std::memory_order_acquire);
    if (h - t >= uint32_t(kMidiQueue)) return;
    const uint32_t packed = (uint32_t(status) << 16) |
                            (uint32_t(data1) << 8) | uint32_t(data2);
    m_midiQueue[h % uint32_t(kMidiQueue)].store(
        packed, std::memory_order_relaxed);
    m_midiHead.store(h + 1, std::memory_order_release);
}

bool Engine::popMidiEvent(MidiEvent& event) {
    const uint32_t t = m_midiTail.load(std::memory_order_relaxed);
    const uint32_t h = m_midiHead.load(std::memory_order_acquire);
    if (t == h) return false;
    const uint32_t packed = m_midiQueue[t % uint32_t(kMidiQueue)].load(
        std::memory_order_relaxed);
    event.status = uint8_t((packed >> 16) & 0xFFu);
    event.data1 = uint8_t((packed >> 8) & 0xFFu);
    event.data2 = uint8_t(packed & 0xFFu);
    m_midiTail.store(t + 1, std::memory_order_release);
    return true;
}

void Engine::setTrack(int track) {
    m_track.store(std::clamp(track, 0, kTracks - 1), std::memory_order_relaxed);
}

int Engine::track() const { return m_track.load(std::memory_order_relaxed); }

void Engine::setPage(int page) {
    page = std::clamp(page, 0, kPageCount - 1);
    m_page.store(page, std::memory_order_relaxed);
    if (page == int(Page::Src))
        m_srcPage.store(0, std::memory_order_relaxed);
    if (page >= int(Page::Mach)) {
        m_row.store(0, std::memory_order_relaxed);
    } else if (m_row.load(std::memory_order_relaxed) > 5) {
        m_row.store(5, std::memory_order_relaxed);
    }
}

int Engine::page() const { return m_page.load(std::memory_order_relaxed); }

int Engine::sourcePageCount(Machine machine) {
    return machine == Machine::Fm4 ? 5 : 1;
}

void Engine::setSourcePage(int page) {
    const int count = sourcePageCount(machine(m_track.load(
        std::memory_order_relaxed)));
    m_srcPage.store(std::clamp(page, 0, count - 1), std::memory_order_relaxed);
    m_row.store(0, std::memory_order_relaxed);
}

int Engine::sourcePage() const {
    const int count = sourcePageCount(machine(m_track.load(
        std::memory_order_relaxed)));
    return std::clamp(m_srcPage.load(std::memory_order_relaxed), 0, count - 1);
}

void Engine::nextSourcePage() {
    const int count = sourcePageCount(machine(m_track.load(
        std::memory_order_relaxed)));
    if (count <= 1) return;
    m_srcPage.store((sourcePage() + 1) % count, std::memory_order_relaxed);
    m_row.store(0, std::memory_order_relaxed);
}

void Engine::setRow(int row) {
    m_row.store(std::clamp(row, 0, 7), std::memory_order_relaxed);
}

int Engine::row() const {
    return std::clamp(m_row.load(std::memory_order_relaxed), 0, 7);
}

void Engine::setTempoFocus(bool on) {
    m_tempoFocus.store(on, std::memory_order_relaxed);
}

bool Engine::tempoFocus() const {
    return m_tempoFocus.load(std::memory_order_relaxed);
}

bool Engine::gridView() const {
    return m_gridView.load(std::memory_order_relaxed);
}

void Engine::setGridView(bool on) {
    if (on == m_gridView.load(std::memory_order_relaxed)) return;
    if (!on)
        m_row.store(std::min(m_row.load(std::memory_order_relaxed), 5),
                    std::memory_order_relaxed);
    else
        m_row.store(std::clamp(m_row.load(std::memory_order_relaxed), 0, 7),
                    std::memory_order_relaxed);
    m_gridView.store(on, std::memory_order_relaxed);
}

void Engine::toggleView() { setGridView(!gridView()); }

int Engine::pageSlotParam(int slot) const {
    const int page = m_page.load(std::memory_order_relaxed);
    if (!pageHasGrid(page) || slot < 0 || slot > 7) return -1;

    if (page == int(Page::Mstr)) {
        static const int kMap[8] = {84, 85, 86, -1, -1, -1, -1, -1};
        return kMap[slot];
    }
    if (page == int(Page::Flt)) {
        // CUT RES ENV KEY / TYPE DRIVE
        static const int kMap[8] = {6, 7, 9, 10, 8, 11, -1, -1};
        return kMap[slot];
    }
    if (page == int(Page::Fx)) {
        // TYPE RATE DEPTH MIX / FDBK TONE
        static const int kMap[8] = {54, 55, 56, 58, 57, 59, -1, -1};
        return kMap[slot];
    }
    if (page == int(Page::Trig)) {
        static const int kMap[8] = {tpid::Step, tpid::Prob, tpid::Ratch,
                                    tpid::Vel, tpid::Swing, -1, -1, -1};
        return kMap[slot];
    }
    if (page == int(Page::Mod)) {
        static const int kMap[8] = {mpid::Slot, mpid::Source, mpid::Dest,
                                    mpid::Amount, -1, -1, -1, -1};
        return kMap[slot];
    }
    if (page == int(Page::Src)) {
        const int ti = m_track.load(std::memory_order_relaxed);
        const Machine m = Machine(
            m_machine[std::clamp(ti, 0, kTracks - 1)].load(
                std::memory_order_relaxed));
        if (m == Machine::Fm4) {
            const int sp = sourcePage();
            if (sp == 0) {
                static const int kMap[8] = {0, 1, 2, 3, -1, -1, -1, -1};
                return kMap[slot];
            }
            if (slot < 6) return 30 + (sp - 1) * 6 + slot;
            return -1;
        }
        if (m == Machine::Granular || m == Machine::Physical) {
            static const int kMap[8] = {0, 1, 2, 3, 4, 5, 30, 31};
            return kMap[slot];
        }
        if (m == Machine::Boreas) {
            // WAVE PD FM RING / RATIO NOISE
            static const int kMap[8] = {0, 1, 3, 5, 2, 4, -1, -1};
            return kMap[slot];
        }
        if (m == Machine::Sampler) {
            // START END PITCH LOOP / DIR LEVEL
            static const int kMap[8] = {0, 1, 3, 2, 4, 5, -1, -1};
            return kMap[slot];
        }
        // DRUM: TYPE TUNE PUNCH NOISE / TONE LEVEL
        static const int kMap[8] = {0, 1, 2, 3, 4, 5, -1, -1};
        return kMap[slot];
    }
    if (slot < 6) return page * kRows + slot;
    return -1;
}

int Engine::focusParam(int slot) const {
    if (slot < 0 || slot > 3) return -1;
    return pageSlotParam(slot);
}

float Engine::envLevel(int track) const {
    if (track < 0 || track >= kTracks) return 0.0f;
    return m_envLevelUi[track].load(std::memory_order_relaxed);
}

int Engine::envStage(int track) const {
    if (track < 0 || track >= kTracks) return 0;
    return m_envStageUi[track].load(std::memory_order_relaxed);
}

float Engine::lfoPhase(int track) const {
    if (track < 0 || track >= kTracks) return 0.0f;
    return m_lfoPhaseUi[track].load(std::memory_order_relaxed);
}

int Engine::playhead() const { return m_playhead.load(std::memory_order_relaxed); }

void Engine::jogParam(int t, int p, int detents, bool fine, float speed) {
    if (p < 0 || p >= kParamCount) return;
    const ParamInfo& info = paramInfo(machine(t), p);
    const int lock = paramEditStep();
    float v = lock >= 0 ? paramValue(t, lock, p) : param(t, p);

    if (p >= kTrigBase && p < kTrigBase + 4) {
        const int step = selectedStep();
        const int accel = fine ? 1 : (speed > 45.0f ? 10
                                      : speed > 15.0f ? 5 : 1);
        switch (p) {
            case tpid::Step:
                setSelectedStep(step + detents * accel);
                break;
            case tpid::Prob:
                setStepProbability(t, step,
                                   stepProbability(t, step) + detents * accel);
                break;
            case tpid::Ratch:
                setStepRatchet(t, step, stepRatchet(t, step) + detents);
                break;
            default: {
                const int old = stepVelocity(t, step);
                const int base = old > 0 ? old : 127;
                setStepNote(t, step, stepNote(t, step),
                            std::clamp(base + detents * accel, 1, 127));
                break;
            }
        }
        return;
    }

    if (p == tpid::Swing) {
        setSwing(swing() + float(detents) * (fine ? 0.002f : 0.01f));
        return;
    }
    if (p >= kModBase && p < kModBase + 4) {
        const int slot = m_modSlot.load(std::memory_order_relaxed);
        const int accel = fine ? 1 : (speed > 45.0f ? 10
                                      : speed > 15.0f ? 5 : 1);
        if (p == mpid::Slot) {
            m_modSlot.store(std::clamp(slot + detents, 0, 3),
                            std::memory_order_relaxed);
        } else if (p == mpid::Source) {
            m_modSource[t][slot].store(
                uint8_t(std::clamp(modSource(t, slot) + detents, 0, 6)),
                std::memory_order_relaxed);
        } else if (p == mpid::Dest) {
            m_modDest[t][slot].store(
                uint8_t(std::clamp(modDest(t, slot) + detents, 0, 5)),
                std::memory_order_relaxed);
        } else {
            const float v = modAmount(t, slot) +
                            float(detents * accel) / 100.0f;
            m_modAmount[t][slot].store(clamp01(v),
                                       std::memory_order_relaxed);
        }
        return;
    }

    if (p >= kDlyBase && p < kDlyBase + 6) {
        const int row = p - kDlyBase;
        const int dlyType = enumIndex(
            m_global[kDlyBase - kGlobalBase].load(std::memory_order_relaxed),
            dsp::kDelayTypeCount);
        if (row == 1 && dlyType == int(dsp::DelayType::Sync)) {
            int idx = dsp::Delay::syncIndex(v) + detents;
            idx = std::clamp(idx, 0, 11);
            v = float(idx) / 11.0f;
        } else if (row == 4 && dlyType == int(dsp::DelayType::Pitch)) {
            int idx = std::clamp(int(std::lround(v * 5.0f)) + detents, 0, 5);
            v = float(idx) / 5.0f;
        } else if (row == 4 && dlyType == int(dsp::DelayType::Multitap)) {
            int idx = std::clamp(int(std::lround(v * 2.0f)) + detents, 0, 2);
            v = float(idx) / 2.0f;
        } else if (info.kind == Kind::Enum) {
            int idx = enumIndex(v, info.labelCount) + detents;
            idx = std::clamp(idx, 0, info.labelCount - 1);
            v = float(idx) / float(info.labelCount - 1);
        } else {
            const float accel = fine ? 0.25f : (speed > 45.0f ? 8.0f
                                                : speed > 15.0f ? 3.0f : 1.0f);
            v = clamp01(v + float(detents) * accel / info.jogScale);
        }
    } else if (info.kind == Kind::Enum) {
        int idx = enumIndex(v, info.labelCount) + detents;
        idx = std::clamp(idx, 0, info.labelCount - 1);
        v = float(idx) / float(info.labelCount - 1);
    } else {
        // Slow = one display unit per click; fast = jump; FINE = quarter
        // step so long samples can be trimmed without a second control.
        const float accel = fine ? 0.25f : (speed > 45.0f ? 8.0f
                                            : speed > 15.0f ? 3.0f : 1.0f);
        v = clamp01(v + float(detents) * accel / info.jogScale);
    }

    if (lock >= 0 && p < kLockParams) {
        m_lockValue[t][lock][p].store(v, std::memory_order_relaxed);
        m_lockMask[t][lock].fetch_or(uint64_t(1) << p,
                                     std::memory_order_relaxed);
    } else if (p >= kGlobalBase && p < kGlobalEnd) {
        m_global[p - kGlobalBase].store(v, std::memory_order_relaxed);
    } else {
        m_params[t][p].store(v, std::memory_order_relaxed);
    }
}

void Engine::jog(int detents, bool fine, float speed) {
    if (detents == 0) return;
    if (m_tempoFocus.load(std::memory_order_relaxed)) {
        const float step = fine ? 0.1f
                                : speed > 45.0f ? 5.0f
                                : speed > 15.0f ? 2.0f : 1.0f;
        setTempo(m_tempo.load(std::memory_order_relaxed) +
                 float(detents) * step);
        return;
    }
    const int t = m_track.load(std::memory_order_relaxed);
    const int page = m_page.load(std::memory_order_relaxed);

    if (page == int(Page::Mach)) {
        const int current = int(machine(t));
        const int next = std::clamp(current + detents, 0, kMachineCount - 1);
        if (next != current) setMachine(t, Machine(next));
        return;
    }
    if (page == int(Page::Pattern)) {
        const int step = fine ? 1 : (speed > 45.0f ? 16 : (speed > 15.0f ? 4 : 1));
        setPatternLength(m_patternLength.load(std::memory_order_relaxed) +
                         detents * step);
        return;
    }
    if (page == int(Page::Song) || page == int(Page::Project) ||
        page == int(Page::Set))
        return;

    int p = -1;
    if (page == int(Page::Mix)) {
        p = pid::Level;
    } else if (gridView()) {
        p = pageSlotParam(m_row.load(std::memory_order_relaxed));
    } else {
        p = page * kRows + m_row.load(std::memory_order_relaxed);
    }
    if (p >= 0) jogParam(t, p, detents, fine, speed);
}

void Engine::jogCell(int slot, int detents, bool fine, float speed) {
    if (detents == 0) return;
    m_tempoFocus.store(false, std::memory_order_relaxed);
    const int page = m_page.load(std::memory_order_relaxed);
    if (!m_gridView.load(std::memory_order_relaxed) || !pageHasGrid(page))
        return;
    const int p = pageSlotParam(slot);
    if (p < 0) return;
    m_row.store(std::clamp(slot, 0, 7), std::memory_order_relaxed);
    const int t = m_track.load(std::memory_order_relaxed);
    jogParam(t, p, detents, fine, speed);
}

void Engine::resetCell(int slot) {
    m_tempoFocus.store(false, std::memory_order_relaxed);
    const int page = m_page.load(std::memory_order_relaxed);
    if (!m_gridView.load(std::memory_order_relaxed) || !pageHasGrid(page))
        return;
    if (pageSlotParam(slot) < 0) return;
    m_row.store(std::clamp(slot, 0, 7), std::memory_order_relaxed);
    resetParam();
}

void Engine::cycleParam(int delta) {
    if (m_tempoFocus.load(std::memory_order_relaxed)) return;
    const int page = m_page.load(std::memory_order_relaxed);
    if (gridView() && pageHasGrid(page)) {
        int row = m_row.load(std::memory_order_relaxed);
        for (int k = 0; k < 8; ++k) {
            row = (row + delta + 8) % 8;
            if (pageSlotParam(row) >= 0) {
                m_row.store(row, std::memory_order_relaxed);
                return;
            }
        }
        return;
    }
    // Skip the MACH page: it is a structural browser, reached via its tab.
    constexpr int total = 30;
    if (page >= int(Page::Mach)) return;
    int flat = page * kRows + m_row.load(std::memory_order_relaxed) + delta;
    flat = ((flat % total) + total) % total;
    m_page.store(flat / kRows, std::memory_order_relaxed);
    m_row.store(flat % kRows, std::memory_order_relaxed);
}

void Engine::resetParam() {
    if (m_tempoFocus.load(std::memory_order_relaxed)) {
        setTempo(120.0f);
        return;
    }
    const int t = m_track.load(std::memory_order_relaxed);
    const int page = m_page.load(std::memory_order_relaxed);
    if (page == int(Page::Mach)) {
        setMachine(t, Machine::Boreas);
        return;
    }
    if (page == int(Page::Pattern) || page == int(Page::Song) ||
        page == int(Page::Project) || page == int(Page::Set))
        return;
    int p = -1;
    if (page == int(Page::Mix)) {
        p = pid::Level;
    } else if (gridView()) {
        p = pageSlotParam(m_row.load(std::memory_order_relaxed));
    } else {
        p = page * kRows + m_row.load(std::memory_order_relaxed);
    }
    if (p < 0) return;
    if (p >= kTrigBase && p < kTrigBase + 4) {
        const int step = selectedStep();
        if (p == tpid::Step) {
            setSelectedStep(0);
        } else if (p == tpid::Prob) {
            setStepProbability(t, step, 100);
        } else if (p == tpid::Ratch) {
            setStepRatchet(t, step, 1);
        } else {
            setStepNote(t, step, stepNote(t, step), 127);
        }
        return;
    }
    if (p == tpid::Swing) {
        setSwing(0.5f);
        return;
    }
    if (p >= kModBase && p < kModBase + 4) {
        const int slot = m_modSlot.load(std::memory_order_relaxed);
        if (p == mpid::Slot) {
            m_modSlot.store(0, std::memory_order_relaxed);
        } else if (p == mpid::Source) {
            m_modSource[t][slot].store(0, std::memory_order_relaxed);
        } else if (p == mpid::Dest) {
            m_modDest[t][slot].store(0, std::memory_order_relaxed);
        } else {
            m_modAmount[t][slot].store(0.5f, std::memory_order_relaxed);
        }
        return;
    }
    if (page == int(Page::Mstr) && p >= kMstrBase + 3) return;
    const int lock = m_lockStep.load(std::memory_order_relaxed);
    if (lock >= 0 && p < kLockParams) {
        m_lockMask[t][lock].fetch_and(~(uint64_t(1) << p),
                                      std::memory_order_relaxed);
    } else if (p >= kGlobalBase && p < kGlobalEnd) {
        m_global[p - kGlobalBase].store(
            paramInfo(machine(t), p).def, std::memory_order_relaxed);
    } else {
        m_params[t][p].store(paramInfo(machine(t), p).def,
                             std::memory_order_relaxed);
    }
}

uint16_t Engine::defaultMask(int track) {
    if (track < 0 || track >= kTracks) return 0;
    return kMasks[track];
}

const char* Engine::trackNoteName(int track) {
    if (track < 0 || track >= kTracks) return "--";
    return kNoteNames[track];
}

void Engine::buildFxNotes(int track, const int* base, int count, int* out,
                          int& outCount) const {
    outCount = 0;
    if (count <= 0) return;
    const int pitch = int(std::lround(
        (pval(track, mfx::Pitch) - 0.5f) * 48.0f));
    const int chord = enumIndex(pval(track, mfx::Chord), 8);
    static const int kIntervals[8][4] = {
        {0, 0, 0, 0}, {0, 4, 7, 0}, {0, 3, 7, 0},
        {0, 7, 12, 0}, {0, 4, 7, 11}, {0, 12, 24, 0},
        {0, 5, 7, 0}, {0, 3, 6, 0}};
    if (chord > 0 && count == 1) {
        const int root = std::clamp(base[0] + pitch, 0, 127);
        const int n = chord == 4 ? 4 : 3;
        for (int i = 0; i < n; ++i)
            out[outCount++] = std::clamp(root + kIntervals[chord][i], 0, 127);
        return;
    }
    for (int i = 0; i < count && outCount < kVoices; ++i)
        out[outCount++] = std::clamp(base[i] + pitch, 0, 127);
}

void Engine::buildArpNotes(int track, const int* base, int count, int* out,
                           int& outCount) const {
    int root[kVoices];
    int rootCount = 0;
    buildFxNotes(track, base, count, root, rootCount);
    const int octaves = 1 + enumIndex(pval(track, mfx::Oct), 4);
    outCount = 0;
    for (int o = 0; o < octaves && outCount < 16; ++o)
        for (int i = 0; i < rootCount && outCount < 16; ++i)
            out[outCount++] = std::clamp(root[i] + 12 * o, 0, 127);
    std::sort(out, out + outCount);
}

void Engine::triggerLiveFx(int track, int note, int velocity) {
    int notes[kVoices];
    int count = 0;
    buildFxNotes(track, &note, 1, notes, count);
    for (int i = 0; i < count; ++i) {
        const int vi = trigger(track, notes[i], float(velocity) / 127.0f,
                               std::numeric_limits<int>::max(), true);
        m_voices[track][vi].sourceNote = note;
    }
    m_liveVel[track] = velocity;
}

void Engine::armStepArp(int track, const int* base, int count, int velocity,
                        int gateSamples) {
    ArpRuntime& a = m_arp[track];
    int seq[16];
    int n = 0;
    buildArpNotes(track, base, count, seq, n);
    a = ArpRuntime{};
    if (n == 0) return;
    a.active = true;
    a.live = false;
    a.count = n;
    for (int i = 0; i < n; ++i) a.notes[i] = seq[i];
    a.mode = enumIndex(pval(track, mfx::Arp), 5);
    a.octaves = 1 + enumIndex(pval(track, mfx::Oct), 4);
    const int rateIdx = enumIndex(pval(track, mfx::Rate), 7);
    a.rate = rateIdx;
    a.spacing = arpSpacingFor(rateIdx, m_samplesPerStep);
    static const int kHits[4] = {1, 2, 4, 8};
    a.ticksLeft = rateIdx >= 3 ? kHits[rateIdx - 3]
                               : std::numeric_limits<int>::max();
    a.gate = std::max(1, int(float(a.spacing) *
                             std::clamp(pval(track, mfx::Gate), 0.05f, 1.0f)));
    a.velocity = velocity;
    a.countdown = 0;
    a.voice = -1;
    a.index = a.mode == 2 ? n - 1 : 0;
    a.dir = a.mode == 2 ? -1 : 1;
    if (a.mode == 4) {
        uint32_t r = m_seqRng;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        m_seqRng = r;
        a.index = int(r % uint32_t(n));
    }
    (void)gateSamples;
}

void Engine::arpTick(int track) {
    ArpRuntime& a = m_arp[track];
    if (a.live) {
        int base[8];
        int count = 0;
        for (int w = 0; w < 2 && count < 8; ++w) {
            uint64_t bits = m_liveMask[track][w];
            while (bits && count < 8) {
                const int bit = __builtin_ctzll(bits);
                base[count++] = w * 64 + bit;
                bits &= bits - 1;
            }
        }
        int seq[16];
        int n = 0;
        buildArpNotes(track, base, count, seq, n);
        if (n == 0) {
            a.active = false;
            return;
        }
        a.count = n;
        for (int i = 0; i < n; ++i) a.notes[i] = seq[i];
        a.index = std::clamp(a.index, 0, n - 1);
        a.velocity = m_liveVel[track] > 0 ? m_liveVel[track] : 100;
        a.mode = enumIndex(pval(track, mfx::Arp), 5);
    }
    if (!a.active || a.count <= 0) return;
    const int idx = std::clamp(a.index, 0, a.count - 1);
    const int note = a.notes[idx];
    switch (a.mode) {
        case 1: a.index = (a.index + 1) % a.count; break;
        case 2:
            --a.index;
            if (a.index < 0) a.index = a.count - 1;
            break;
        case 3:
            if (a.count > 1) {
                if (a.dir > 0) {
                    ++a.index;
                    if (a.index >= a.count) {
                        a.index = a.count - 2;
                        a.dir = -1;
                    }
                } else {
                    --a.index;
                    if (a.index < 0) {
                        a.index = 1;
                        a.dir = 1;
                    }
                }
            }
            break;
        case 4: {
            uint32_t r = m_seqRng;
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            m_seqRng = r;
            a.index = int(r % uint32_t(a.count));
            break;
        }
        default: break;
    }
    const int gate = std::max(1, a.gate);
    if (a.voice < 0)
        a.voice = trigger(track, note, float(a.velocity) / 127.0f,
                          gate, false);
    else
        startVoice(track, m_voices[track][a.voice], note,
                   float(a.velocity) / 127.0f, gate, false);
    a.countdown = a.spacing;
    if (!a.live) {
        --a.ticksLeft;
        if (a.ticksLeft <= 0) a.active = false;
    }
}

int Engine::paramEditStep() const {
    int step = m_lockStep.load(std::memory_order_relaxed);
    if (step < 0 && m_recording.load(std::memory_order_relaxed) &&
        m_playing.load(std::memory_order_relaxed)) {
        const int head = m_playhead.load(std::memory_order_relaxed);
        if (head >= 0) step = head;
    }
    return step;
}

int Engine::paramDisplayStep() const {
    int step = m_lockStep.load(std::memory_order_relaxed);
    if (step < 0 && m_playing.load(std::memory_order_relaxed)) {
        const int head = m_playhead.load(std::memory_order_relaxed);
        if (head >= 0) step = head;
    }
    return step;
}

void Engine::advanceStep() {
    const int len = std::clamp(m_patternLength.load(std::memory_order_relaxed),
                               1, kSteps);
    if (m_songMode.load(std::memory_order_relaxed) && m_step == len - 1) {
        capturePattern(m_currentPattern.load(std::memory_order_relaxed));
        int pos = m_songPos.load(std::memory_order_relaxed);
        pos = (pos + 1) % kSongSlots;
        m_songPos.store(pos, std::memory_order_relaxed);
        const int next = m_song[pos] % kPatternCount;
        loadPatternLive(next);
        m_currentPattern.store(next, std::memory_order_relaxed);
        m_step = -1;
    }
    m_step = (m_step + 1) % len;
    m_playhead.store(m_step, std::memory_order_relaxed);
    {
        const int base = std::max(
            1, int(m_sampleRate * 60.0 / double(m_tempo.load(
                       std::memory_order_relaxed)) / 4.0));
        const int pair = base * 2;
        const int first = std::clamp(
            int(std::lround(double(pair) * double(swing()))), 1, pair - 1);
        m_samplesPerStep = (m_step & 1) ? pair - first : first;
    }
    for (int t = 0; t < kTracks; ++t) {
        if (m_liveHeld[t] > 0) continue;   // a held key owns the track
        const int arpMode = enumIndex(pval(t, mfx::Arp), 5);
        if (!stepActive(t, m_step)) {
            if (!m_arp[t].live) m_arp[t].active = false;
            continue;
        }
        if (arpMode == 0 && !m_arp[t].live) m_arp[t] = ArpRuntime{};

        const int probability = stepProbability(t, m_step);
        if (probability < 100) {
            uint32_t r = m_seqRng;
            r ^= r << 13;
            r ^= r >> 17;
            r ^= r << 5;
            m_seqRng = r;
            if (probability <= 0 || int(r % 100u) >= probability) {
                if (!m_arp[t].live) m_arp[t].active = false;
                continue;
            }
        }

        const int fallback = machine(t) == Machine::Boreas ? kNotes[t] : 60;
        const int ratchet = std::clamp(stepRatchet(t, m_step), 1, 8);
        int base[4] = {};
        int baseVel[4] = {};
        int count = 0;
        const int chordCount = stepChordCount(t, m_step);
        for (int i = 0; i < chordCount && i < kChordNotes; ++i) {
            const int note = stepChordNote(t, m_step, i);
            if (note < 0) continue;
            base[count] = note;
            baseVel[count] = stepChordVelocity(t, m_step, i);
            if (baseVel[count] == 0) baseVel[count] = 100;
            ++count;
        }
        if (count == 0) {
            base[0] = fallback;
            baseVel[0] = 100;
            count = 1;
        }
        int maxVel = 1;
        for (int i = 0; i < count; ++i)
            maxVel = std::max(maxVel, baseVel[i]);
        const int gateSamples = int(m_samplesPerStep * 0.55f);
        if (arpMode != 0) {
            const int rateIdx = enumIndex(pval(t, mfx::Rate), 7);
            ArpRuntime& a = m_arp[t];
            if (a.active && !a.live && a.rate == rateIdx &&
                a.spacing > m_samplesPerStep) {
                int seq[16];
                int n = 0;
                buildArpNotes(t, base, count, seq, n);
                if (n == 0) {
                    a.active = false;
                } else {
                    a.count = n;
                    for (int i = 0; i < n; ++i) a.notes[i] = seq[i];
                    a.index = std::clamp(a.index, 0, n - 1);
                    a.velocity = maxVel;
                    a.mode = arpMode;
                    a.octaves = 1 + enumIndex(pval(t, mfx::Oct), 4);
                }
                continue;
            }
            armStepArp(t, base, count, maxVel, gateSamples);
            continue;
        }
        auto armRatchet = [&](int vi) {
            if (ratchet <= 1) return;
            Voice& v = m_voices[t][vi];
            v.ratchetLeft = ratchet - 1;
            v.ratchetSpacing = std::max(1, m_samplesPerStep / ratchet);
            v.ratchetCountdown = v.ratchetSpacing;
            v.ratchetGate = std::max(1, int(float(v.ratchetSpacing) * 0.60f));
            v.gate = v.ratchetGate;
        };
        if (count == 1) {
            int notes[kVoices];
            int n = 0;
            buildFxNotes(t, base, 1, notes, n);
            for (int i = 0; i < n; ++i) {
                const int vi = trigger(t, notes[i],
                                       float(baseVel[0]) / 127.0f,
                                       gateSamples, false);
                armRatchet(vi);
            }
        } else {
            const int pitch = int(std::lround(
                (pval(t, mfx::Pitch) - 0.5f) * 48.0f));
            for (int i = 0; i < count; ++i) {
                const int vi = trigger(
                    t, std::clamp(base[i] + pitch, 0, 127),
                    float(baseVel[i]) / 127.0f, gateSamples, false);
                armRatchet(vi);
            }
        }
    }
}

int Engine::trigger(int track, int note, float velocity, int gateSamples,
                    bool live) {
    if (track < 0 || track >= kTracks) return 0;
    int chosen = 0;
    float best = 1.0e9f;
    for (int i = 0; i < kVoices; ++i) {
        Voice& v = m_voices[track][i];
        if (!v.active) { chosen = i; break; }
        float score = v.env * v.vel;
        if (v.envStage == 4) score *= 0.05f;
        if (score < best) { best = score; chosen = i; }
    }
    startVoice(track, m_voices[track][chosen], note, velocity, gateSamples,
               live);
    return chosen;
}

void Engine::startVoice(int track, Voice& v, int note, float velocity,
                        int gateSamples, bool live) {
    if (v.midiSent) {
        pushMidi(uint8_t(0x80 | (track & 0x0F)), uint8_t(v.note), 0);
        v.midiSent = false;
    }
    v.active = true;
    v.sampler = machine(track) == Machine::Sampler;
    v.drum = machine(track) == Machine::Drum;
    v.granular = machine(track) == Machine::Granular;
    v.physical = machine(track) == Machine::Physical;
    v.fm4 = machine(track) == Machine::Fm4;
    v.live = live;
    v.note = note;
    v.sourceNote = note;
    v.freq = 440.0f * std::pow(2.0f, float(note - 69) / 12.0f);
    v.vel = std::clamp(velocity, 0.02f, 1.0f);
    v.env = 0.0f;            // hard digital retrigger
    v.envStage = 1;
    v.ic1 = v.ic2 = v.ic3 = v.ic4 = 0.0f;
    v.holdCount = 0;
    v.ratchetLeft = 0;
    v.ratchetCountdown = 0;
    v.ratchetSpacing = 0;
    v.ratchetGate = 0;

    const Sample& smp =
        m_samples[m_activeSample.load(std::memory_order_relaxed)];
    if (v.drum) {
        v.drumType = enumIndex(pval(track, 0), 6);
        const float tune = 40.0f * std::pow(10.0f, pval(track, 1));
        v.freq = tune * std::pow(2.0f, (float(note) - 60.0f) / 12.0f);
        v.phase = 0.0f;
        v.pitchEnv = 1.0f;
        v.noiseEnv = 1.0f;
        v.drumZ = 0.0f;
        v.hold = 0.0f;
        v.gate = std::numeric_limits<int>::max();
    } else if (v.sampler && !smp.data.empty()) {
        const float len = float(smp.data.size());
        const float start = pval(track, spid::Start) * len;
        const float end = std::max(start + 1.0f, pval(track, spid::End) * len);
        const float semis =
            (float(note) - 60.0f) +
            (pval(track, spid::Pitch) * 48.0f - 24.0f);
        const float ratio = std::pow(2.0f, semis / 12.0f) *
                            (float(smp.rate) / float(m_sampleRate));
        const bool reverse = pval(track, spid::Dir) > 0.5f;
        v.sampleInc = ratio * (reverse ? -1.0f : 1.0f);
        v.samplePos = reverse ? (end - 1.0f) : start;
        v.gate = std::numeric_limits<int>::max();
        v.vel = 1.0f;
    } else {
        v.inc = std::min(0.45f, v.freq / float(m_sampleRate));
        v.gate = gateSamples;
        if (v.fm4) {
            for (int o = 0; o < 4; ++o) {
                v.opPhase[o] = 0.0f;
                v.opPrev[o] = 0.0f;
                v.opEnv[o] = 0.0f;
                v.opStage[o] = 1;
            }
        } else if (v.physical) {
            const float tune = pval(track, 0);
            float f = v.freq * std::pow(
                2.0f, (tune * 48.0f - 24.0f) / 12.0f);
            f = std::clamp(f, 20.0f, 8000.0f);
            v.stringLen = std::clamp(
                int(float(m_sampleRate) / f), 2, 8191);
            const float exc = pval(track, 3);
            const float tone = pval(track, 4);
            const float coef = 1.0f - std::exp(
                -2.0f * kPi * (200.0f * std::pow(30.0f, tone)) /
                float(m_sampleRate));
            uint32_t r = v.rng;
            float z = 0.0f;
            for (int i = 0; i < v.stringLen; ++i) {
                r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                const float n = float(int32_t(r)) *
                                (1.0f / 2147483648.0f);
                z += (n - z) * coef;
                v.stringBuf[i] = z * (0.2f + 0.8f * exc);
            }
            v.stringPos = 0;
            v.stringDamp = 0.0f;
        } else if (v.granular) {
            for (auto& g : v.grains) g.active = false;
            v.grainSpawn = 0;
            v.grainRng = v.rng ^ 0x9e3779b9u;
        }
    }

    m_lastNote[track].store(note, std::memory_order_relaxed);
    if (!live) {
        pushMidi(uint8_t(0x90 | (track & 0x0F)), uint8_t(note),
                 uint8_t(std::clamp(int(std::lround(v.vel * 127.0f)), 1, 127)));
        v.midiSent = true;
    }
    if (pval(track, pid::LfoMode) > 0.5f) m_lfoPhase[track] = 0.0f;
}

float Engine::lfoValue(int track, int shape) {
    const float p = m_lfoPhase[track];
    switch (shape) {
        case 0: return std::sin(2.0f * kPi * p);
        case 1: return 1.0f - 4.0f * std::fabs(p - 0.5f);
        case 2: return 2.0f * p - 1.0f;
        case 3: return p < 0.5f ? 1.0f : -1.0f;
        case 4: return m_lfoSH[track];
        case 5: return m_lfoSmooth[track];
        default: return 0.0f;
    }
}

void Engine::render(float* out, int frames, int channels) {
    std::fill(out, out + size_t(frames) * size_t(channels), 0.0f);

    if (m_restart.exchange(false, std::memory_order_relaxed)) {
        m_step = -1;
        m_samplesToStep = 0;
    }
    if (m_sampleChanged.exchange(false, std::memory_order_relaxed)) {
        for (int t = 0; t < kTracks; ++t) {
            for (int vi = 0; vi < kVoices; ++vi) {
                Voice& v = m_voices[t][vi];
                if (!v.sampler) continue;
                if (v.midiSent)
                    pushMidi(uint8_t(0x80 | (t & 0x0F)),
                             uint8_t(v.note), 0);
                v.midiSent = false;
                v.active = false;
            }
        }
    }
    if (m_midiFlush.exchange(false, std::memory_order_relaxed)) {
        for (int t = 0; t < kTracks; ++t) {
            for (int vi = 0; vi < kVoices; ++vi) {
                Voice& v = m_voices[t][vi];
                if (!v.midiSent) continue;
                pushMidi(uint8_t(0x80 | (t & 0x0F)), uint8_t(v.note), 0);
                v.midiSent = false;
            }
        }
    }
    if (m_allNotesOff.exchange(false, std::memory_order_relaxed)) {
        for (int t = 0; t < kTracks; ++t) {
            m_liveHeld[t] = 0;
            m_liveMask[t][0] = m_liveMask[t][1] = 0;
            if (m_arp[t].voice >= 0 && m_voices[t][m_arp[t].voice].active)
                m_voices[t][m_arp[t].voice].gate = 1;
            m_arp[t] = ArpRuntime{};
            for (int vi = 0; vi < kVoices; ++vi) {
                Voice& v = m_voices[t][vi];
                if (v.midiSent) {
                    pushMidi(uint8_t(0x80 | (t & 0x0F)),
                             uint8_t(v.note), 0);
                    v.midiSent = false;
                }
                if (v.active) v.envStage = 4;
            }
        }
    }
    for (int t = 0; t < kTracks; ++t) {
        if (m_machineReset[t].exchange(false, std::memory_order_relaxed)) {
            for (int vi = 0; vi < kVoices; ++vi) {
                Voice& v = m_voices[t][vi];
                if (v.midiSent)
                    pushMidi(uint8_t(0x80 | (t & 0x0F)),
                             uint8_t(v.note), 0);
                v = Voice{};
            }
            m_samplePos[t].store(-1.0f, std::memory_order_relaxed);
            m_activeVoicesUi[t].store(0, std::memory_order_relaxed);
            m_liveHeld[t] = 0;
            m_liveMask[t][0] = m_liveMask[t][1] = 0;
            m_arp[t] = ArpRuntime{};
        }
    }
    if (m_patternLoad.exchange(false, std::memory_order_acquire)) {
        loadPatternLive(m_pendingPattern.load(std::memory_order_relaxed));
        m_step = -1;
        m_samplesToStep = 0;
    }
    drainEvents();

    const bool playing = m_playing.load(std::memory_order_relaxed);
    if (!playing) m_step = -1;
    const float bpm = m_tempo.load(std::memory_order_relaxed);
    const int stepLen = std::max(1, int(m_sampleRate * 60.0 / double(bpm) / 4.0));
    m_samplesPerStep = stepLen;
    const float sr = float(m_sampleRate);
    const Sample& smp =
        m_samples[m_activeSample.load(std::memory_order_relaxed)];
    const float sampleLen = float(smp.data.size());

    // Per-block constants.
    struct Block {
        float atkInc, decCoef, relCoef, sus;
        float cutBase, envAmt, keyAmt, drive;
        float g, k;
        float lfoInc, lfoDepth, lfoPhaseOff;
        float modCut, modPitch, modPd, modAmp, modPan, modRate;
        int fltType, lfoDest, lfoShape;
        float bitsQ, decim, fold, ldrive, toneCoef, mix, panL, panR, level;
        int waveIdx, ratioIdx;
        float pd, fmIdx, noiseLvl, ringLvl, pan;
        bool sampler;
        float sStart, sEnd, sLevel;
        bool sLoop;
        int fxType;
        float fxRateInc, fxDepth, fxFeedback, fxMix, fxToneCoef;
        float sndDly, sndRev, sndDTone, sndRTone;
        bool sndDPre, sndRPre;
        bool drum;
        int drumType;
        float punch, noiseAmt, drumLevel;
        float drumToneCoef, drumPitchCoef, drumClickCoef;

        bool fm4, physical, granular;
        int fmAlgo;
        float fmIndex, fmFbk, fmLevel;
        float opRatio[4], opLevel[4];
        float opAtkInc[4], opDecCoef[4], opSus[4], opRelCoef[4];
        float phDecay, phBright, phExc, phExcTone, phLevel, phPos;
        int phMaterial;
        float grPos, grSize, grDens, grSpray, grPitch, grSpread;
        float grLevel;
        bool grReverse;
    } b[kTracks];

    static constexpr int kBitTable[6] = {16, 12, 10, 8, 6, 4};
    static constexpr int kDecimTable[6] = {1, 2, 3, 4, 6, 8};
    static constexpr float kRatioTable[10] = {0.5f, 1.0f, 1.5f, 2.0f, 3.0f,
                                              4.0f, 5.0f, 6.0f, 7.0f, 8.0f};

    auto computeBlocks = [&]() {
    for (int t = 0; t < kTracks; ++t) {
        Block& x = b[t];
        x.atkInc = 1.0f / std::max(1.0f, mapTime(pval(t, pid::Atk), 0.0005f, 1.5f) * sr);
        x.decCoef = 1.0f - std::exp(-1.0f / std::max(1.0f, mapTime(pval(t, pid::Dec), 0.005f, 3.0f) * sr));
        x.relCoef = 1.0f - std::exp(-1.0f / std::max(1.0f, mapTime(pval(t, pid::Rel), 0.005f, 4.0f) * sr));
        x.sus = pval(t, pid::Sus);

        x.cutBase = pval(t, pid::Cut);
        x.envAmt = pval(t, pid::EnvAmt) * 0.6f;
        x.keyAmt = pval(t, pid::KeyTrack);
        x.drive = pval(t, pid::DriveIn);
        x.fltType = enumIndex(pval(t, pid::Type), 4);
        x.k = 1.0f / (0.5f + pval(t, pid::Res) * 11.5f);

        x.lfoInc = std::pow(2.0f, -4.6f + pval(t, pid::LfoRate) * 10.5f) / sr;  // .04 .. 30 Hz
        x.lfoDepth = pval(t, pid::LfoDepth);
        x.lfoPhaseOff = pval(t, pid::LfoPhase);
        x.lfoDest = enumIndex(pval(t, pid::LfoDest), 6);
        x.lfoShape = enumIndex(pval(t, pid::LfoWave), 6);

        const int bitsIdx = enumIndex(pval(t, pid::Bits), 6);
        x.bitsQ = std::pow(2.0f, float(kBitTable[bitsIdx] - 1));
        const int srIdx = enumIndex(pval(t, pid::Sr), 6);
        x.decim = float(kDecimTable[srIdx]);
        x.fold = pval(t, pid::Fold);
        x.ldrive = pval(t, pid::Drive);
        x.toneCoef = 1.0f - std::exp(-2.0f * kPi * (500.0f * std::pow(40.0f, pval(t, pid::Tone))) / sr);
        x.mix = pval(t, pid::Mix);

        x.pan = pval(t, pid::Pan);
        x.panL = std::cos(x.pan * kPi * 0.5f);
        x.panR = std::sin(x.pan * kPi * 0.5f);
        x.level = pval(t, pid::Level);

        x.waveIdx = enumIndex(pval(t, pid::Wave), 6);
        x.ratioIdx = enumIndex(pval(t, pid::Ratio), 10);
        x.pd = pval(t, pid::Pd);
        x.fmIdx = pval(t, pid::Fm);
        x.noiseLvl = pval(t, pid::Noise);
        x.ringLvl = pval(t, pid::Ring);

        x.drum = machine(t) == Machine::Drum;
        x.drumType = enumIndex(pval(t, 0), 6);
        x.punch = pval(t, 2);
        x.noiseAmt = pval(t, 3);
        x.drumLevel = pval(t, 5);
        x.drumToneCoef = 1.0f - std::exp(-2.0f * kPi *
                          (200.0f * std::pow(90.0f, pval(t, 4))) / sr);
        x.drumPitchCoef = std::exp(-1.0f / (0.020f * sr));
        x.drumClickCoef = std::exp(-1.0f / (0.010f * sr));

        const Machine mach = machine(t);
        x.fm4 = mach == Machine::Fm4;
        x.physical = mach == Machine::Physical;
        x.granular = mach == Machine::Granular;
        if (x.fm4) {
            x.fmAlgo = enumIndex(pval(t, 0), 6);
            x.fmIndex = pval(t, 1);
            x.fmFbk = pval(t, 2);
            x.fmLevel = pval(t, 3);
            for (int o = 0; o < 4; ++o) {
                const int base = 30 + o * 6;
                x.opRatio[o] = kRatioTable[enumIndex(pval(t, base), 10)];
                x.opLevel[o] = pval(t, base + 1);
                const float a = pval(t, base + 2);
                const float d = pval(t, base + 3);
                const float sN = pval(t, base + 4);
                const float r = pval(t, base + 5);
                x.opAtkInc[o] = 1.0f / std::max(
                    1.0f, mapTime(a, 0.0005f, 1.5f) * sr);
                x.opDecCoef[o] = 1.0f - std::exp(-1.0f / std::max(
                    1.0f, mapTime(d, 0.005f, 3.0f) * sr));
                x.opSus[o] = sN;
                x.opRelCoef[o] = 1.0f - std::exp(-1.0f / std::max(
                    1.0f, mapTime(r, 0.005f, 4.0f) * sr));
            }
        }
        if (x.physical) {
            x.phDecay = pval(t, 1);
            x.phBright = pval(t, 2);
            x.phExc = pval(t, 3);
            x.phExcTone = pval(t, 4);
            x.phMaterial = enumIndex(pval(t, 5), 4);
            x.phPos = pval(t, 30);
            x.phLevel = pval(t, 31);
        }
        if (x.granular) {
            x.grPos = pval(t, 0);
            x.grSize = pval(t, 1);
            x.grDens = pval(t, 2);
            x.grSpray = pval(t, 3);
            x.grPitch = pval(t, 4);
            x.grReverse = enumIndex(pval(t, 5), 2) == 1;
            x.grSpread = pval(t, 30);
            x.grLevel = pval(t, 31);
        }

        x.fxType = enumIndex(pval(t, 54), 4);
        x.fxRateInc = (0.05f * std::pow(100.0f, pval(t, 55))) / sr;
        x.fxDepth = pval(t, 56);
        x.fxFeedback = std::clamp(pval(t, 57), 0.0f, 0.92f);
        x.fxMix = pval(t, 58);
        x.fxToneCoef = 1.0f - std::exp(-2.0f * kPi *
                        (500.0f * std::pow(40.0f, pval(t, 59))) / sr);
        x.sndDly = pval(t, 60);
        x.sndRev = pval(t, 61);
        x.sndDTone = 1.0f - std::exp(-2.0f * kPi *
                         (500.0f * std::pow(40.0f, pval(t, 62))) / sr);
        x.sndRTone = 1.0f - std::exp(-2.0f * kPi *
                         (500.0f * std::pow(40.0f, pval(t, 63))) / sr);
        x.sndDPre = enumIndex(pval(t, 64), 2) == 1;
        x.sndRPre = enumIndex(pval(t, 65), 2) == 1;

        x.sampler = machine(t) == Machine::Sampler;
        if (x.sampler && sampleLen > 1.0f) {
            const float s = pval(t, spid::Start) * sampleLen;
            x.sStart = s;
            x.sEnd = std::max(s + 1.0f, pval(t, spid::End) * sampleLen);
            x.sLevel = pval(t, spid::SLevel);
            x.sLoop = pval(t, spid::Loop) > 0.5f;
        } else {
            x.sStart = 0.0f;
            x.sEnd = sampleLen;
            x.sLevel = 1.0f;
            x.sLoop = false;
        }

        x.modCut = x.modPitch = x.modPd = 0.0f;
        x.modAmp = x.modPan = x.modRate = 0.0f;
        for (int slot = 0; slot < 4; ++slot) {
            const int source = m_modSource[t][slot].load(
                std::memory_order_relaxed);
            if (source <= 0) continue;
            const float value = m_motion[source].load(
                std::memory_order_relaxed);
            const float amount =
                (m_modAmount[t][slot].load(std::memory_order_relaxed) -
                 0.5f) * 2.0f;
            const float mod = value * amount;
            switch (m_modDest[t][slot].load(std::memory_order_relaxed)) {
                case 0: x.modCut += mod * 0.5f; break;
                case 1: x.modPitch += mod * 0.08f; break;
                case 2: x.modPd += mod * 0.5f; break;
                case 3: x.modAmp += mod; break;
                case 4: x.modPan += mod * 0.5f; break;
                default: x.modRate += mod * 0.9f; break;
            }
        }
    }

    };

    int done = 0;
    while (done < frames) {
        int chunk = std::min(frames - done, kMaxFrames);
        if (playing) {
            if (m_samplesToStep <= 0) {
                advanceStep();
                m_samplesToStep = m_samplesPerStep;
            }
            chunk = std::min(chunk, m_samplesToStep);
        }

        // MIDI FX arpeggiator scheduling. The chunk is split at the next
        // arp tick, so notes land on the sample boundary.
        for (int t = 0; t < kTracks; ++t) {
            ArpRuntime& a = m_arp[t];
            const int mode = enumIndex(pval(t, mfx::Arp), 5);
            if (mode != 0 && m_liveHeld[t] > 0) {
                if (!a.live) {
                    for (int vi = 0; vi < kVoices; ++vi) {
                        Voice& v = m_voices[t][vi];
                        if (v.active && v.live) {
                            v.gate = 1;
                            v.live = false;
                        }
                    }
                    a = ArpRuntime{};
                    a.active = true;
                    a.live = true;
                    a.voice = -1;
                    a.velocity = m_liveVel[t] > 0 ? m_liveVel[t] : 100;
                    a.countdown = 0;
                    a.ticksLeft = std::numeric_limits<int>::max();
                }
                const int rateIdx = enumIndex(pval(t, mfx::Rate), 7);
                a.mode = mode;
                a.octaves = 1 + enumIndex(pval(t, mfx::Oct), 4);
                a.rate = rateIdx;
                a.spacing = arpSpacingFor(rateIdx, stepLen);
                a.gate = std::max(
                    1, int(float(a.spacing) *
                           std::clamp(pval(t, mfx::Gate), 0.05f, 1.0f)));
                if (a.countdown <= 0) arpTick(t);
                chunk = std::min(chunk, std::max(1, a.countdown));
            } else if (a.live) {
                if (a.voice >= 0 && m_voices[t][a.voice].active)
                    m_voices[t][a.voice].gate = 1;
                a = ArpRuntime{};
            } else if (a.active) {
                if (a.countdown <= 0) arpTick(t);
                chunk = std::min(chunk, std::max(1, a.countdown));
            }
        }

        // Locks are latched at step boundaries; recompute once per chunk.
        computeBlocks();
        std::fill(m_sendDelayL, m_sendDelayL + chunk, 0.0f);
        std::fill(m_sendDelayR, m_sendDelayR + chunk, 0.0f);
        std::fill(m_sendVerbL, m_sendVerbL + chunk, 0.0f);
        std::fill(m_sendVerbR, m_sendVerbR + chunk, 0.0f);

        for (int t = 0; t < kTracks; ++t) {
            Block& x = b[t];
            float lfoBuf[kMaxFrames];
            for (int i = 0; i < chunk; ++i) {
                m_lfoPrevPhase[t] = m_lfoPhase[t];
                float lfoInc = x.lfoInc *
                    std::clamp(1.0f + x.modRate, 0.05f, 4.0f);
                float lfo = lfoValue(t, x.lfoShape);
                if (x.lfoDest == 5)
                    lfoInc += lfo * x.lfoDepth * x.lfoInc * 0.9f;
                m_lfoPhase[t] += lfoInc;
                if (m_lfoPhase[t] >= 1.0f) {
                    m_lfoPhase[t] -= 1.0f;
                    uint32_t& r = m_lfoRng[t];
                    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                    m_lfoSH[t] = float(int32_t(r)) *
                                 (1.0f / 2147483648.0f);
                }
                m_lfoSmooth[t] += (m_lfoSH[t] - m_lfoSmooth[t]) * 0.02f;
                const float depth = x.lfoDepth * x.lfoDepth;
                lfoBuf[i] = lfo * depth;
            }

            float trackL[kMaxFrames] = {};
            float trackR[kMaxFrames] = {};
            int activeCount = 0;
            float uiEnv = 0.0f;
            int uiStage = 0;
            float uiSamplePos = -1.0f;
            float grainActivity = 0.0f;

            for (int vi = 0; vi < kVoices; ++vi) {
                Voice& v = m_voices[t][vi];
                if (!v.active) {
                    if (v.midiSent) {
                        pushMidi(uint8_t(0x80 | (t & 0x0F)),
                                 uint8_t(v.note), 0);
                        v.midiSent = false;
                    }
                    continue;
                }
                ++activeCount;
                for (int i = 0; i < chunk; ++i) {

                // Ratchets re-excite the voice on an even subdivision.
                if (v.ratchetLeft > 0 && v.ratchetCountdown > 0 &&
                    --v.ratchetCountdown == 0) {
                    const int left = v.ratchetLeft - 1;
                    const int spacing = v.ratchetSpacing;
                    const int gate = v.ratchetGate;
                    startVoice(t, v, v.note, v.vel, gate, false);
                    v.ratchetLeft = left;
                    v.ratchetSpacing = spacing;
                    v.ratchetCountdown = spacing;
                    v.ratchetGate = gate;
                }
                // ---- amp envelope ----
                if (v.gate > 0 && --v.gate == 0) {
                    if (v.midiSent) {
                        pushMidi(uint8_t(0x80 | (t & 0x0F)),
                                 uint8_t(v.note), 0);
                        v.midiSent = false;
                    }
                    if (v.envStage < 4) v.envStage = 4;
                    for (int o = 0; o < 4; ++o)
                        if (v.opStage[o] < 4) v.opStage[o] = 4;
                }
                switch (v.envStage) {
                    case 1:
                        v.env += x.atkInc;
                        if (v.env >= 1.0f) { v.env = 1.0f; v.envStage = 2; }
                        break;
                    case 2:
                        v.env += (x.sus - v.env) * x.decCoef;
                        if (std::fabs(v.env - x.sus) < 0.0005f) { v.env = x.sus; v.envStage = 3; }
                        break;
                    case 3:
                        v.env = x.sus;
                        if (v.env < 0.0002f) {
                            v.env = 0.0f;
                            v.envStage = 0;
                            v.active = false;
                            if (v.midiSent) {
                                pushMidi(uint8_t(0x80 | (t & 0x0F)),
                                         uint8_t(v.note), 0);
                                v.midiSent = false;
                            }
                        }
                        break;
                    case 4:
                        v.env -= v.env * x.relCoef;
                        if (v.env < 0.0002f) {
                            v.env = 0.0f; v.envStage = 0; v.active = false;
                            if (v.midiSent) {
                                pushMidi(uint8_t(0x80 | (t & 0x0F)),
                                         uint8_t(v.note), 0);
                                v.midiSent = false;
                            }
                        }
                        break;
                    default:
                        v.active = false;
                        if (v.midiSent) {
                            pushMidi(uint8_t(0x80 | (t & 0x0F)),
                                     uint8_t(v.note), 0);
                            v.midiSent = false;
                        }
                        break;
                }
                if (!v.active) break;

                const float lfoMod = lfoBuf[i];

                // ---- filter coefficients (every 8 samples) ----
                if ((i & 7) == 0) {
                    float cutN = x.cutBase + x.envAmt * v.env +
                                 x.modCut;
                    if (x.lfoDest == 0) cutN += lfoMod * 0.5f;
                    cutN = clamp01(cutN);
                    float fc = mapCutoff(cutN) *
                               std::pow(2.0f, (float(v.note) - 60.0f) / 12.0f * x.keyAmt);
                    fc = std::clamp(fc, 20.0f, sr * 0.45f);
                    x.g = std::tan(kPi * fc / sr);
                }

                // ---- sources ----
                float sig = 0.0f;
                float granSide = 0.0f;
                if (v.fm4) {
                    for (int o = 0; o < 4; ++o) {
                        switch (v.opStage[o]) {
                            case 1:
                                v.opEnv[o] += x.opAtkInc[o];
                                if (v.opEnv[o] >= 1.0f) {
                                    v.opEnv[o] = 1.0f;
                                    v.opStage[o] = 2;
                                }
                                break;
                            case 2:
                                v.opEnv[o] += (x.opSus[o] - v.opEnv[o]) *
                                              x.opDecCoef[o];
                                if (std::fabs(v.opEnv[o] - x.opSus[o]) <
                                    0.0005f) {
                                    v.opEnv[o] = x.opSus[o];
                                    v.opStage[o] = 3;
                                }
                                break;
                            case 3:
                                v.opEnv[o] = x.opSus[o];
                                break;
                            case 4:
                                v.opEnv[o] -= v.opEnv[o] * x.opRelCoef[o];
                                if (v.opEnv[o] < 0.0002f) {
                                    v.opEnv[o] = 0.0f;
                                    v.opStage[o] = 0;
                                }
                                break;
                            default:
                                v.opEnv[o] = 0.0f;
                                break;
                        }
                    }

                    float m[4] = {};
                    switch (x.fmAlgo) {
                        case 0:
                            m[2] = v.opPrev[3];
                            m[1] = v.opPrev[2];
                            m[0] = v.opPrev[1];
                            break;
                        case 1:
                            m[0] = v.opPrev[1];
                            m[2] = v.opPrev[3];
                            break;
                        case 2:
                            m[2] = v.opPrev[3];
                            m[1] = v.opPrev[2];
                            m[0] = v.opPrev[3];
                            break;
                        case 3:
                            m[1] = v.opPrev[2] + v.opPrev[3];
                            m[0] = v.opPrev[1];
                            break;
                        case 4:
                            m[0] = v.opPrev[1] + v.opPrev[2] + v.opPrev[3];
                            break;
                        default:
                            break;
                    }
                    m[3] += v.opPrev[3] * x.fmFbk;

                    float y[4];
                    const float idx = x.fmIndex * 4.0f;
                    for (int o = 0; o < 4; ++o) {
                        y[o] = std::sin(2.0f * kPi * v.opPhase[o] +
                                        idx * m[o]) *
                               v.opEnv[o] * x.opLevel[o];
                    }
                    float sum = 0.0f;
                    if (x.fmAlgo == 0 || x.fmAlgo == 2 ||
                        x.fmAlgo == 3 || x.fmAlgo == 4) {
                        sum = y[0];
                    } else if (x.fmAlgo == 1) {
                        sum = y[0] + y[2];
                    } else {
                        sum = y[0] + y[1] + y[2] + y[3];
                    }
                    for (int o = 0; o < 4; ++o) {
                        v.opPhase[o] += v.inc * x.opRatio[o] *
                                        (1.0f + x.modPitch);
                        v.opPhase[o] -= std::floor(v.opPhase[o]);
                        v.opPrev[o] = y[o];
                    }
                    sig = sum * x.fmLevel * 0.45f;
                } else if (v.physical) {
                    const int len = v.stringLen;
                    if (len < 2) {
                        v.active = false;
                        break;
                    }
                    const int i = v.stringPos;
                    const int i2 = (i + 1) % len;
                    const float y = v.stringBuf[i];
                    const int pick = std::clamp(
                        int(x.phPos * float(len)), 1, len - 1);
                    const int ip = (i - pick + len) % len;
                    const float pickY = v.stringBuf[ip];
                    const float coef = 1.0f - std::exp(
                        -2.0f * kPi *
                        (200.0f * std::pow(30.0f, x.phBright)) / sr);
                    v.stringDamp += (y - v.stringDamp) * coef;
                    float fb = 0.5f + 0.49f * x.phDecay;
                    if (x.phMaterial == 2) fb += 0.02f;
                    if (x.phMaterial == 3) fb -= 0.12f;
                    fb = std::clamp(fb, 0.05f, 0.999f);
                    const float nxt = 0.5f * (y + v.stringBuf[i2]);
                    v.stringBuf[i] =
                        (nxt + pickY * 0.35f * x.phPos) * fb;
                    sig = (y - pickY * 0.25f * x.phPos) *
                          x.phLevel * 2.0f;
                    v.stringPos = (i + 1) % len;
                } else if (v.granular) {
                    if (sampleLen > 1.0f) {
                        if (v.envStage != 4 && --v.grainSpawn <= 0) {
                            Voice::Grain* g = &v.grains[0];
                            for (auto& c : v.grains)
                                if (!c.active || c.age > g->age) g = &c;
                            v.grainRng ^= v.grainRng << 13;
                            v.grainRng ^= v.grainRng >> 17;
                            v.grainRng ^= v.grainRng << 5;
                            const float r0 = float(int32_t(v.grainRng)) *
                                             (1.0f / 2147483648.0f);
                            v.grainRng ^= v.grainRng << 13;
                            v.grainRng ^= v.grainRng >> 17;
                            v.grainRng ^= v.grainRng << 5;
                            const float r1 = float(int32_t(v.grainRng)) *
                                             (1.0f / 2147483648.0f);
                            const float pos = std::clamp(
                                x.grPos + (r0 * 0.5f) * x.grSpray,
                                0.0f, 1.0f) * sampleLen;
                            const int glen = std::clamp(
                                int((0.010f + 0.290f * x.grSize) * sr),
                                32, std::max(32, int(sampleLen)));
                            const float semis =
                                float(v.note - 60) +
                                x.grPitch * 48.0f - 24.0f;
                            const float inc =
                                std::pow(2.0f, semis / 12.0f) *
                                (float(smp.rate) / sr) *
                                (x.grReverse ? -1.0f : 1.0f);
                            const float pan = std::clamp(
                                0.5f + r1 * 0.5f * x.grSpread, 0.0f, 1.0f);
                            g->active = true;
                            g->pos = pos;
                            g->inc = inc;
                            g->age = 0;
                            g->len = glen;
                            g->panL = std::cos(pan * kPi * 0.5f);
                            g->panR = std::sin(pan * kPi * 0.5f);
                            v.grainSpawn = std::max(
                                1, int(sr / (1.0f + 49.0f * x.grDens)));
                        }
                        float gl = 0.0f, gr = 0.0f;
                        for (auto& g : v.grains) {
                            if (!g.active) continue;
                            if (g.age >= g.len) {
                                g.active = false;
                                continue;
                            }
                            const int i0 = int(g.pos);
                            if (i0 < 0 || i0 + 1 >= int(sampleLen)) {
                                g.active = false;
                                continue;
                            }
                            const float frac = g.pos - float(i0);
                            const float s0 = smp.data[size_t(i0)];
                            const float s1 = smp.data[size_t(i0 + 1)];
                            const float sample = s0 + (s1 - s0) * frac;
                            const float w = 0.5f - 0.5f * std::cos(
                                2.0f * kPi * float(g.age) / float(g.len));
                            gl += sample * w * g.panL;
                            gr += sample * w * g.panR;
                            g.pos += g.inc;
                            ++g.age;
                        }
                        sig = (gl + gr) * 0.5f * x.grLevel * 4.0f;
                        granSide = (gl - gr) * 0.5f * 2.0f;
                    }
                } else if (v.sampler) {
                    if (v.samplePos < x.sStart || v.samplePos >= x.sEnd) {
                        v.active = false;
                        break;
                    }
                    const int i0 = int(v.samplePos);
                    const int i1 = std::min(i0 + 1, int(sampleLen) - 1);
                    const float frac = v.samplePos - float(i0);
                    if (i0 < 0 || i0 >= int(sampleLen)) {
                        v.active = false;
                        break;
                    }
                    sig = smp.data[size_t(i0)] +
                          (smp.data[size_t(i1)] - smp.data[size_t(i0)]) * frac;

                    // Soft edges so trimming and loop points do not click.
                    const float edge = 64.0f;
                    if (v.samplePos > x.sEnd - edge)
                        sig *= std::max(0.0f, (x.sEnd - v.samplePos) / edge);
                    if (v.samplePos < x.sStart + edge)
                        sig *= std::max(0.0f, (v.samplePos - x.sStart) / edge);

                    sig *= x.sLevel;
                    v.samplePos += v.sampleInc *
                                   (1.0f + x.modPitch);

                    if (x.sLoop) {
                        const float span = x.sEnd - x.sStart;
                        if (span > 1.0f) {
                            while (v.samplePos >= x.sEnd) v.samplePos -= span;
                            while (v.samplePos < x.sStart) v.samplePos += span;
                        }
                    } else if (v.samplePos >= x.sEnd || v.samplePos < x.sStart) {
                        v.active = false;
                    }
                } else if (v.drum) {
                    v.pitchEnv *= x.drumPitchCoef;
                    v.noiseEnv *= x.drumClickCoef;

                    float f = v.freq * (1.0f + x.punch * v.pitchEnv * 3.0f) *
                              (1.0f + x.modPitch);
                    if (x.lfoDest == 1) f *= 1.0f + lfoMod * 0.08f;
                    v.phase += f / sr;
                    if (v.phase >= 1.0f) v.phase -= 1.0f;

                    const float body = std::sin(2.0f * kPi * v.phase);
                    v.rng ^= v.rng << 13; v.rng ^= v.rng >> 17; v.rng ^= v.rng << 5;
                    const float noise = float(int32_t(v.rng)) *
                                        (1.0f / 2147483648.0f);

                    switch (x.drumType) {
                        case 0:  // KICK
                            sig = body;
                            break;
                        case 1:  // SNARE
                            sig = body * 0.45f + noise * 0.85f;
                            break;
                        case 2:  // HAT
                            sig = noise;
                            break;
                        case 3:  // TOM
                            sig = body * 0.9f + noise * 0.1f;
                            break;
                        case 4: {  // CLAP
                            v.hold += 26.0f / sr;
                            if (v.hold >= 1.0f) v.hold -= 1.0f;
                            const float flutter =
                                0.55f + 0.45f * std::sin(2.0f * kPi * v.hold);
                            sig = noise * flutter;
                            break;
                        }
                        default:  // METAL
                            sig = body * 0.55f +
                                  std::sin(2.0f * kPi * v.phase * 1.414f) * 0.45f;
                            break;
                    }

                    // Snap/click and extra noise, then the drum tone filter.
                    sig += noise * x.noiseAmt * v.noiseEnv;
                    v.drumZ += (sig - v.drumZ) * x.drumToneCoef;
                    sig = v.drumZ * x.drumLevel;
                } else {
                    float pitchMod = 1.0f + x.modPitch;
                    if (x.lfoDest == 1) pitchMod += lfoMod * 0.08f;
                    float pd = clamp01(x.pd + x.modPd);
                    if (x.lfoDest == 2) pd = clamp01(pd + lfoMod * 0.5f);

                    const float ph = v.phase;
                    const float ratio = kRatioTable[x.ratioIdx];
                    const float mod = std::sin(2.0f * kPi * ph * ratio) * x.fmIdx * 2.0f;

                    float warped = ph + pd * std::sin(2.0f * kPi * ph) + mod;
                    warped -= std::floor(warped);

                    sig = lookup(m_table[x.waveIdx], warped);

                    if (x.noiseLvl > 0.0001f) {
                        v.rng ^= v.rng << 13; v.rng ^= v.rng >> 17; v.rng ^= v.rng << 5;
                        sig += float(int32_t(v.rng)) * (1.0f / 2147483648.0f) * x.noiseLvl;
                    }
                    if (x.ringLvl > 0.0001f) {
                        const float ringOsc = std::sin(2.0f * kPi * ph * ratio);
                        sig += sig * ringOsc * x.ringLvl;
                    }

                    v.phase += v.inc * pitchMod;
                    if (v.phase >= 1.0f) v.phase -= 1.0f;
                }

                if (x.drive > 0.0001f)
                    sig = std::tanh(sig * (1.0f + x.drive * 8.0f)) /
                          (1.0f + x.drive * 1.5f);

                // ---- filter ----
                SvfOut f1 = svf(sig, x.g, x.k, v.ic1, v.ic2);
                float filtered;
                switch (x.fltType) {
                    case 0: {  // LP24
                        SvfOut f2 = svf(f1.lp, x.g, 2.0f, v.ic3, v.ic4);
                        filtered = f2.lp;
                        break;
                    }
                    case 1: filtered = f1.lp; break;
                    case 2: filtered = f1.bp * 2.0f; break;
                    default: filtered = f1.hp; break;
                }

                // ---- lo-fi stage ----
                float body = filtered;
                if (x.mix > 0.0001f) {
                    float l = filtered;
                    if (x.fold > 0.01f) l = std::sin(l * (1.0f + x.fold * 9.0f));
                    if (x.ldrive > 0.0001f)
                        l = std::tanh(l * (1.0f + x.ldrive * 10.0f)) /
                            (1.0f + x.ldrive * 1.2f);
                    l = std::round(l * x.bitsQ) / x.bitsQ;
                    if (--v.holdCount <= 0) {
                        v.holdCount = int(x.decim);
                        v.hold = l;
                    }
                    l = v.hold;
                    v.toneZ += (l - v.toneZ) * x.toneCoef;
                    l = v.toneZ;
                    body = filtered * (1.0f - x.mix) + l * x.mix;
                }

                float bodyL = body, bodyR = body;
                if (v.granular) {
                    bodyL = body + granSide;
                    bodyR = body - granSide;
                }
                float amp = v.env * v.vel * x.level * 0.30f;
                if (x.lfoDest == 3) amp *= std::clamp(1.0f + lfoMod, 0.0f, 2.0f);
                amp *= std::clamp(1.0f + x.modAmp, 0.0f, 2.0f);

                float panL = x.panL, panR = x.panR;
                if (x.lfoDest == 4 || std::fabs(x.modPan) > 0.0001f) {
                    const float p = clamp01(x.pan + x.modPan +
                                            (x.lfoDest == 4
                                                 ? lfoMod * 0.5f : 0.0f));
                    panL = std::cos(p * kPi * 0.5f);
                    panR = std::sin(p * kPi * 0.5f);
                }

                trackL[i] += bodyL * amp * panL;
                trackR[i] += bodyR * amp * panR;
                }
                if (v.env > uiEnv) {
                    uiEnv = v.env;
                    uiStage = v.envStage;
                }
                if (x.sampler && sampleLen > 0.0f)
                    uiSamplePos = v.samplePos / sampleLen;
                else if (x.granular) {
                    uiSamplePos = x.grPos;
                    grainActivity = std::max(grainActivity, v.env);
                }
            }

            Fx& f = m_fx[t];
            for (int i = 0; i < chunk; ++i) {
                float bodyL = trackL[i];
                float bodyR = trackR[i];
                const float fxInL = bodyL;
                const float fxInR = bodyR;
                if (x.fxType > 0) {
                    const float lfo = std::sin(2.0f * kPi * f.phase);
                    const float lfo2 = std::sin(2.0f * kPi *
                                               (f.phase + 0.25f));
                    f.phase += x.fxRateInc;
                    if (f.phase >= 1.0f) f.phase -= 1.0f;

                    if (x.fxType == 1 || x.fxType == 3) {
                        const bool chorus = x.fxType == 1;
                        const float base = (chorus ? 0.008f : 0.0005f) * sr;
                        const float depth = x.fxDepth *
                                            (chorus ? 0.005f : 0.0025f) * sr;
                        const float d1 = base + depth * (0.5f + 0.5f * lfo);
                        const float d2 = base + depth * (0.5f + 0.5f * lfo2);
                        const float wl = readDelay(f.dl, f.write, d1);
                        const float wr = readDelay(f.dr, f.write, d2);
                        f.dl[f.write] = fxInL + x.fxFeedback * f.lastL;
                        f.dr[f.write] = fxInR + x.fxFeedback * f.lastR;
                        f.lastL = wl;
                        f.lastR = wr;
                        f.write = (f.write + 1) & (Engine::kFxSize - 1);
                        f.toneL += (wl - f.toneL) * x.fxToneCoef;
                        f.toneR += (wr - f.toneR) * x.fxToneCoef;
                        bodyL = fxInL * (1.0f - x.fxMix) +
                                f.toneL * x.fxMix;
                        bodyR = fxInR * (1.0f - x.fxMix) +
                                f.toneR * x.fxMix;
                    } else {
                        const float mod = 0.5f + 0.5f * lfo;
                        const float mod2 = 0.5f + 0.5f * lfo2;
                        const float fL = 200.0f * std::pow(
                            20.0f, x.fxDepth * mod);
                        const float fR = 200.0f * std::pow(
                            20.0f, x.fxDepth * mod2);
                        const float gL = std::tan(
                            kPi * std::min(fL, sr * 0.45f) / sr);
                        const float gR = std::tan(
                            kPi * std::min(fR, sr * 0.45f) / sr);
                        const float aL = (gL - 1.0f) / (gL + 1.0f);
                        const float aR = (gR - 1.0f) / (gR + 1.0f);
                        float yL = fxInL + x.fxFeedback * f.lastL;
                        float yR = fxInR + x.fxFeedback * f.lastR;
                        for (int k = 0; k < 4; ++k) {
                            yL = allpass1(yL, f.apL[k], aL);
                            yR = allpass1(yR, f.apR[k], aR);
                        }
                        f.lastL = yL;
                        f.lastR = yR;
                        f.toneL += (yL - f.toneL) * x.fxToneCoef;
                        f.toneR += (yR - f.toneR) * x.fxToneCoef;
                        bodyL = fxInL * (1.0f - x.fxMix) +
                                f.toneL * x.fxMix;
                        bodyR = fxInR * (1.0f - x.fxMix) +
                                f.toneR * x.fxMix;
                    }
                }

                const float tapDL = x.sndDPre ? fxInL : bodyL;
                const float tapDR = x.sndDPre ? fxInR : bodyR;
                f.sndDL += (tapDL - f.sndDL) * x.sndDTone;
                f.sndDR += (tapDR - f.sndDR) * x.sndDTone;
                m_sendDelayL[i] += f.sndDL * x.sndDly;
                m_sendDelayR[i] += f.sndDR * x.sndDly;

                const float tapVL = x.sndRPre ? fxInL : bodyL;
                const float tapVR = x.sndRPre ? fxInR : bodyR;
                f.sndVL += (tapVL - f.sndVL) * x.sndRTone;
                f.sndVR += (tapVR - f.sndVR) * x.sndRTone;
                m_sendVerbL[i] += f.sndVL * x.sndRev;
                m_sendVerbR[i] += f.sndVR * x.sndRev;

                out[size_t(done + i) * channels + 0] += bodyL;
                if (channels > 1)
                    out[size_t(done + i) * channels + 1] += bodyR;
            }

            m_activeVoicesUi[t].store(activeCount,
                                      std::memory_order_relaxed);
            if (x.sampler)
                m_samplePos[t].store(activeCount > 0 ? uiSamplePos : -1.0f,
                                     std::memory_order_relaxed);
            else if (x.granular)
                m_samplePos[t].store(activeCount > 0 ? x.grPos : -1.0f,
                                     std::memory_order_relaxed);
            m_grainActivity[t].store(activeCount > 0 ? grainActivity : 0.0f,
                                     std::memory_order_relaxed);
            m_envLevelUi[t].store(activeCount > 0 ? uiEnv : 0.0f,
                                  std::memory_order_relaxed);
            m_envStageUi[t].store(activeCount > 0 ? uiStage : 0,
                                  std::memory_order_relaxed);
            m_lfoPhaseUi[t].store(activeCount > 0 ? m_lfoPhase[t] : 0.0f,
                                  std::memory_order_relaxed);
        }

        processSends(chunk, out + size_t(done) * size_t(channels), channels);

        for (int t = 0; t < kTracks; ++t) {
            if (m_arp[t].active)
                m_arp[t].countdown = std::max(0, m_arp[t].countdown - chunk);
        }

        done += chunk;
        if (playing) {
            m_samplesToStep -= chunk;
            if (m_samplesToStep < 0) m_samplesToStep = 0;
        }
    }

    // Per-channel DC blocker, master limiter and soft ceiling.
    for (int i = 0; i < frames; ++i) {
        float l = out[size_t(i) * channels + 0];
        float r = channels > 1 ? out[size_t(i) * channels + 1] : l;

        m_dcYL = l - m_dcXL + 0.995f * m_dcYL;
        m_dcXL = l;
        l = m_dcYL;
        m_dcYR = r - m_dcXR + 0.995f * m_dcYR;
        m_dcXR = r;
        r = m_dcYR;

        const float peak = std::max(std::fabs(l), std::fabs(r));
        const float target = peak > 0.98f ? 0.98f / peak : 1.0f;
        if (target < m_limGain)
            m_limGain += (target - m_limGain) * 0.10f;
        else
            m_limGain += (target - m_limGain) * 0.0005f;
        l *= m_limGain;
        r *= m_limGain;

        out[size_t(i) * channels + 0] = std::tanh(l);
        if (channels > 1) out[size_t(i) * channels + 1] = std::tanh(r);
    }
}

}  // namespace mich
