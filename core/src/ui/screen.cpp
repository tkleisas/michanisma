#include "mich/ui/screen.hpp"

#include "mich/version.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace mich::ui {
namespace {

constexpr uint64_t kPopupMs = 900;
constexpr int kTabLeft = 1;
constexpr int kTabWidth = 18;
constexpr float kPi = 3.14159265358979323846f;

// Grid geometry inside the 128x64 frame.
constexpr int kGraphX = 1;
constexpr int kGraphY = 9;
constexpr int kGraphW = 126;
constexpr int kGraphH = 20;
constexpr int kFocusY = 29;
constexpr int kFocusH = 9;
constexpr int kSecY = 38;
constexpr int kSecH = 18;
constexpr int kCellStep = 31;
constexpr int kCellW = 30;

int tabLeft(int i) { return kTabLeft + i * kTabWidth; }

uint8_t pageAccent(int page) {
    static const uint8_t kColors[kPageCount] = {
        kCyan, kBlue, kGreen, kMagenta, kOrange, kPurple,
        kYellow, kPink, kTeal, kRed, kGreen, kBlue,
        kPurple, kOrange, kGold, kLime, kCyan, kPink,
        kTeal, kGold, kGrey, kGrey, kGrey, kGrey};
    return kColors[std::clamp(page, 0, kPageCount - 1)];
}

uint8_t trackAccent(int track) {
    static const uint8_t kColors[Engine::kTracks] = {
        kRed, kOrange, kYellow, kGreen, kCyan, kBlue, kPurple, kPink};
    return kColors[std::clamp(track, 0, Engine::kTracks - 1)];
}

uint8_t machineAccent(Machine machine) {
    static const uint8_t kColors[Engine::kMachineCount] = {
        kCyan, kBlue, kOrange, kMagenta, kGreen, kYellow};
    return kColors[std::clamp(int(machine), 0, Engine::kMachineCount - 1)];
}

uint8_t opAccent(int op) {
    static const uint8_t kColors[4] = {kRed, kYellow, kGreen, kCyan};
    return kColors[std::clamp(op, 0, 3)];
}

inline float cl01(float v) { return std::clamp(v, 0.0f, 1.0f); }

inline float hash01(int i) {
    uint32_t x = uint32_t(i) * 747796405u + 2891336453u;
    x = ((x >> ((x >> 28) + 4)) ^ x) * 277803737u;
    x = (x >> 22) ^ x;
    return float(x & 0xFFFFu) / 65535.0f;
}

inline int mapY(float v, int y, int h) {
    const int mid = y + h / 2;
    return mid - int(v * float(std::max(1, h / 2 - 1)));
}

void dashedFrame(Canvas& c, int x, int y, int w, int h, uint8_t col) {
    for (int i = 0; i < w; i += 2) {
        c.plot(x + i, y, col);
        c.plot(x + i, y + h - 1, col);
    }
    for (int i = 0; i < h; i += 2) {
        c.plot(x, y + i, col);
        c.plot(x + w - 1, y + i, col);
    }
}

const char* shortName(Machine m, int p) {
    if (p < 6) {
        if (m == Machine::Granular) {
            static const char* const kNames[6] = {"POS", "SIZ", "DEN",
                                                  "SPR", "PIT", "REV"};
            return kNames[p];
        }
        if (m == Machine::Physical) {
            static const char* const kNames[6] = {"TUN", "DEC", "BRI",
                                                  "EXC", "ETN", "MAT"};
            return kNames[p];
        }
        if (m == Machine::Fm4) {
            static const char* const kNames[6] = {"ALG", "IDX", "FBK",
                                                  "LVL", "---", "---"};
            return kNames[p];
        }
        if (m == Machine::Sampler) {
            static const char* const kNames[6] = {"STR", "END", "LP",
                                                  "PIT", "DIR", "LVL"};
            return kNames[p];
        }
        if (m == Machine::Drum) {
            static const char* const kNames[6] = {"TYP", "TUN", "PCH",
                                                  "NOI", "TON", "LVL"};
            return kNames[p];
        }
        static const char* const kNames[6] = {"WAV", "PD", "RAT",
                                              "FM", "NOI", "RNG"};
        return kNames[p];
    }
    if (p >= 30 && p < 54) {
        if (m == Machine::Fm4) {
            static const char* const kNames[24] = {
                "RT1", "L1", "A1", "D1", "S1", "RL1",
                "RT2", "L2", "A2", "D2", "S2", "RL2",
                "RT3", "L3", "A3", "D3", "S3", "RL3",
                "RT4", "L4", "A4", "D4", "S4", "RL4"};
            return kNames[p - 30];
        }
        if (m == Machine::Granular) return p == 30 ? "SPRD" : "LVL";
        if (m == Machine::Physical) return p == 30 ? "POS" : "LVL";
        return "---";
    }
    if (p == tpid::Step) return "STEP";
    if (p == tpid::Prob) return "PROB";
    if (p == tpid::Ratch) return "RCH";
    if (p == tpid::Vel) return "VEL";
    if (p == mpid::Slot) return "SLOT";
    if (p == mpid::Source) return "SRC";
    if (p == mpid::Dest) return "DST";
    if (p == mpid::Amount) return "AMT";
    if (p == mfx::Arp) return "ARP";
    if (p == mfx::Rate) return "RATE";
    if (p == mfx::Oct) return "OCT";
    if (p == mfx::Gate) return "GATE";
    if (p == mfx::Chord) return "CHRD";
    if (p == mfx::Pitch) return "PIT";
    switch (p) {
        case 6: return "CUT";
        case 7: return "RES";
        case 8: return "TYP";
        case 9: return "ENV";
        case 10: return "KEY";
        case 11: return "DRV";
        case 12: return "ATK";
        case 13: return "DEC";
        case 14: return "SUS";
        case 15: return "REL";
        case 16: return "PAN";
        case 17: return "LVL";
        case 18: return "RAT";
        case 19: return "DEP";
        case 20: return "DST";
        case 21: return "SHP";
        case 22: return "PHS";
        case 23: return "MOD";
        case 24: return "BIT";
        case 25: return "SR";
        case 26: return "FLD";
        case 27: return "DRV";
        case 28: return "TON";
        case 29: return "MIX";
        case 54: return "TYP";
        case 55: return "RAT";
        case 56: return "DEP";
        case 57: return "FBK";
        case 58: return "MIX";
        case 59: return "TON";
        case 60: return "DLY";
        case 61: return "REV";
        case 62: return "DTN";
        case 63: return "RTN";
        case 64: return "DMD";
        case 65: return "RMD";
        case 72: return "TYP";
        case 73: return "SIZ";
        case 74: return "DEC";
        case 75: return "DMP";
        case 76: return "PRE";
        case 77: return "RET";
        case 78: return "TYP";
        case 79: return "TIM";
        case 80: return "FBK";
        case 81: return "TON";
        case 82: return "MOD";
        case 83: return "RET";
        case 84: return "LIM";
        case 85: return "WID";
        case 86: return "LVL";
        case 87: return "S1";
        case 88: return "S2";
        case 89: return "S3";
        default: return "---";
    }
}

const char* focusName(Machine m, int p) {
    const ParamInfo& info = paramInfo(m, p);
    if (info.kind != Kind::Enum) return shortName(m, p);
    if (p == 0) {
        if (m == Machine::Boreas) return "WV";
        if (m == Machine::Drum) return "TY";
        if (m == Machine::Fm4) return "AL";
        return shortName(m, p);
    }
    if (p == 2) return "LP";
    if (p == 4) return m == Machine::Sampler ? "DR" : "DIR";
    if (p == 5) {
        if (m == Machine::Granular) return "RV";
        if (m == Machine::Physical) return "MT";
    }
    if (p == 30 && m == Machine::Fm4) return "R1";
    if (p == 36 && m == Machine::Fm4) return "R2";
    if (p == 42 && m == Machine::Fm4) return "R3";
    if (p == 48 && m == Machine::Fm4) return "R4";
    switch (p) {
        case 8: return "TY";
        case 20: return "DS";
        case 21: return "SH";
        case 23: return "MD";
        case 24: return "BT";
        case 25: return "SR";
        case 54: return "TY";
        case 64: case 65: return "MD";
        case 72: case 78: return "TY";
        default: return shortName(m, p);
    }
}

// Compact value for the small cells. `full` comes from Engine::uiText().
void shortValue(const Engine& e, int track, Machine m, int p, float v,
                const char* full, char* out, int n, int maxChars) {
    const ParamInfo& info = paramInfo(m, p);
    const int idx = info.kind == Kind::Enum
                        ? int(std::lround(cl01(v) * float(info.labelCount - 1)))
                        : 0;
    const char* s = nullptr;
    if (p == 0 && m == Machine::Fm4) {
        static const char* const kAlgo[6] = {"A0", "A1", "A2",
                                             "A3", "A4", "A5"};
        s = kAlgo[std::clamp(idx, 0, 5)];
    } else if (p == 5 && m == Machine::Physical) {
        static const char* const kMat[4] = {"STR", "MEM", "MET", "WOD"};
        s = kMat[std::clamp(idx, 0, 3)];
    } else if (p == 0 && m == Machine::Boreas) {
        static const char* const kWave[6] = {"SIN", "TRI", "SAW",
                                             "SQR", "MET", "GLS"};
        s = kWave[std::clamp(idx, 0, 5)];
    } else if (p == 0 && m == Machine::Drum) {
        static const char* const kDrum[6] = {"KCK", "SNR", "HAT",
                                             "TOM", "CLP", "MTL"};
        s = kDrum[std::clamp(idx, 0, 5)];
    } else if (p == 54) {
        static const char* const kFx[4] = {"OFF", "CHR", "PHS", "FLG"};
        s = kFx[std::clamp(idx, 0, 3)];
    } else if (p == 64 || p == 65) {
        s = idx == 1 ? "PRE" : "PST";
    } else if (p == 72) {
        static const char* const kRev[10] = {
            "ROM", "HAL", "PLT", "CHM", "CAT",
            "SPR", "SHM", "GAT", "REV", "CLD"};
        s = kRev[std::clamp(idx, 0, 9)];
    } else if (p == 78) {
        static const char* const kDly[10] = {
            "DIG", "TAP", "BBD", "PNG", "MLT",
            "REV", "DIF", "PIT", "DUB", "SYN"};
        s = kDly[std::clamp(idx, 0, 9)];
    } else if (p == 20) {
        static const char* const kDst[6] = {"CUT", "PIT", "PD",
                                            "AMP", "PAN", "RAT"};
        s = kDst[std::clamp(idx, 0, 5)];
    } else if (p == 23) {
        s = idx == 1 ? "TRG" : "FRE";
    } else if (info.kind == Kind::Enum) {
        s = info.labels[idx];
    } else {
        char tmp[24];
        std::snprintf(tmp, sizeof(tmp), "%s", full ? full : "");
        size_t len = std::strlen(tmp);
        if (len > 2 && std::strcmp(tmp + len - 2, "MS") == 0) {
            tmp[len - 2] = 0;
        } else if (len > 2 && std::strcmp(tmp + len - 2, "DB") == 0) {
            tmp[len - 2] = 0;
        } else if (maxChars < 4 && len > 1 && tmp[len - 1] == 'S') {
            tmp[len - 1] = 0;
        }
        std::snprintf(out, size_t(n), "%.*s", maxChars, tmp);
        return;
    }
    std::snprintf(out, size_t(n), "%.*s", maxChars, s ? s : "-");
}

void drawKnob(Canvas& c, int x, int y, int size, float v, uint8_t col) {
    const int cx = x + size / 2;
    const int cy = y + size / 2;
    const int r = std::max(2, size / 2 - 1);
    for (int a = 0; a < 360; a += 12) {
        const float rad = float(a) * kPi / 180.0f;
        c.plot(cx + int(std::cos(rad) * float(r)),
               cy + int(std::sin(rad) * float(r)), col);
    }
    const float ang = (-135.0f + 270.0f * cl01(v)) * kPi / 180.0f;
    c.line(cx + int(std::cos(ang) * float(r) / 3.0f),
           cy + int(std::sin(ang) * float(r) / 3.0f),
           cx + int(std::cos(ang) * float(r)),
           cy + int(std::sin(ang) * float(r)), col);
    c.plot(cx, cy, col);
}

void drawParamIcon(Canvas& c, int x, int y, int size, Machine m, int p,
                   float v, uint8_t col) {
    if (p == pid::Pan) {
        const int mid = y + size / 2;
        c.hline(x + 1, mid, size - 2, kDark);
        c.vline(x + size / 2, mid - 2, 5, kDark);
        const int px = x + 1 + int(cl01(v) * float(size - 3));
        c.fill(px, mid - 1, 2, 2, col);
        return;
    }
    if (p == pid::Level ||
        (m == Machine::Sampler && p == spid::SLevel) ||
        (m == Machine::Drum && p == dpid::Level)) {
        const int w = std::max(3, size / 2);
        const int h = size;
        c.frame(x + (size - w) / 2, y, w, h, kDark);
        const int fh = int(float(h - 2) * cl01(v));
        if (fh > 0)
            c.fill(x + (size - w) / 2 + 1, y + h - 1 - fh,
                   std::max(1, w - 2), fh, col);
        return;
    }
    if (p == 84) {
        // Limiter curve.
        c.hline(x, y + size - 1, size, kDark);
        c.line(x, y + size - 1, x + size - 3, y + 3, col);
        c.hline(x + size / 2, y + 3, size / 2, col);
        return;
    }
    if (p == 85) {
        // Stereo width.
        const int cx = x + size / 2;
        c.vline(cx, y + 1, size - 2, kDark);
        c.vline(x + 2, y + 2, size - 4, col);
        c.vline(x + size - 3, y + 2, size - 4, col);
        return;
    }
    drawKnob(c, x, y, size, v, col);
}

float shapeValue(int shape, float ph) {
    ph -= std::floor(ph);
    switch (shape) {
        case 0: return std::sin(2.0f * kPi * ph);
        case 1: return 1.0f - 4.0f * std::fabs(ph - 0.5f);
        case 2: return 2.0f * ph - 1.0f;
        case 3: return ph < 0.5f ? 1.0f : -1.0f;
        case 4: return hash01(int(ph * 8.0f)) * 2.0f - 1.0f;
        default: {
            const float a = hash01(int(ph * 8.0f)) * 2.0f - 1.0f;
            const float b = hash01(int(ph * 8.0f) + 1) * 2.0f - 1.0f;
            const float f = ph * 8.0f - std::floor(ph * 8.0f);
            return a + (b - a) * f;
        }
    }
}

float waveValue(int wave, float ph) {
    const float frac = ph / (2.0f * kPi);
    const float f = frac - std::floor(frac);
    switch (wave) {
        case 0: return std::sin(ph);
        case 1: return 1.0f - 4.0f * std::fabs(f - 0.5f);
        case 2: return 2.0f * f - 1.0f;
        case 3: return f < 0.5f ? 1.0f : -1.0f;
        case 4:
            return 0.55f * std::sin(ph * 1.41f) +
                   0.30f * std::sin(ph * 2.73f) +
                   0.15f * std::sin(ph * 4.13f);
        default:
            return std::sin(ph + 2.2f * std::sin(ph * 3.0f)) * 0.8f;
    }
}

const char* graphTitle(int page, Machine machine) {
    switch (Page(page)) {
        case Page::Src:
            switch (machine) {
                case Machine::Sampler: return "SAMPLE";
                case Machine::Drum: return "DRUM";
                case Machine::Granular: return "GRANULAR";
                case Machine::Physical: return "PHYSICAL";
                case Machine::Fm4: return "FM4";
                default: return "WAVE";
            }
        case Page::Flt: return "FILTER";
        case Page::Amp: return "ADSR";
        case Page::Lfo: return "LFO";
        case Page::Lofi: return "LOFI";
        case Page::Fx: return "INSERT FX";
        case Page::Send: return "SENDS";
        case Page::Rev: return "REVERB";
        case Page::Dly: return "DELAY";
        case Page::Mstr: return "MASTER";
        case Page::Trig: return "TRIGGERS";
        case Page::Mod: return "MOTION";
        case Page::MidiFx: return "MIDI FX";
        default: return "";
    }
}

void drawAdsrShape(Canvas& c, int x, int y, int w, int h,
                   float atk, float dec, float sus, float rel,
                   float lvl, int stage, uint8_t lineCol = kGreen,
                   uint8_t stageCol = kYellow) {
    const int base = y + h - 1;
    const int top = y;
    const int x0 = x + 1;
    const float aw = 6.0f + atk * 30.0f;
    const float dw = 6.0f + dec * 26.0f;
    const float sw = 20.0f;
    const float rw = 6.0f + rel * 30.0f;
    const float scale = float(w - 4) / (aw + dw + sw + rw);
    const int xa = x0 + int(aw * scale);
    const int xd = xa + int(dw * scale);
    const int xs = xd + int(sw * scale);
    const int xr = std::min(x + w - 2, xs + int(rw * scale));
    const int susY = base - int(sus * float(base - top));
    auto fillSegment = [&](int ax, int ay, int bx, int by) {
        for (int xx = ax; xx <= bx; ++xx) {
            const int yy = bx > ax
                               ? ay + (by - ay) * (xx - ax) / (bx - ax)
                               : ay;
            c.vline(xx, yy, base - yy + 1, kDark);
        }
    };
    fillSegment(x0, base, xa, top);
    fillSegment(xa, top, xd, susY);
    c.fill(xd, susY, std::max(1, xs - xd), base - susY + 1, kDark);
    fillSegment(xs, susY, xr, base);
    c.line(x0, base, xa, top, lineCol);
    c.line(xa, top, xd, susY, lineCol);
    c.line(xd, susY, xs, susY, lineCol);
    c.line(xs, susY, xr, base, lineCol);

    if (stage <= 0) return;
    const float l = cl01(lvl);
    int px = x0, py = base;
    if (stage == 1) {
        px = x0 + int(float(xa - x0) * l);
        py = base - int(float(base - top) * l);
    } else if (stage == 2) {
        const float d = sus < 0.999f ? (1.0f - l) / (1.0f - sus) : 1.0f;
        px = xa + int(float(xd - xa) * cl01(d));
        py = base - int(float(base - top) * l);
    } else if (stage == 3) {
        px = (xd + xs) / 2;
        py = susY;
    } else if (stage == 4) {
        const float d = sus > 0.001f ? 1.0f - l / sus : 1.0f;
        px = xs + int(float(xr - xs) * cl01(d));
        py = base - int(float(base - top) * l);
    }
    c.fill(px, py - 1, 2, 2, stageCol);
}

void graphAmp(Canvas& c, const Engine& e, int tr, int lock,
              int x, int y, int w, int h) {
    drawAdsrShape(c, x, y, w, h,
                  cl01(e.paramValue(tr, lock, pid::Atk)),
                  cl01(e.paramValue(tr, lock, pid::Dec)),
                  cl01(e.paramValue(tr, lock, pid::Sus)),
                  cl01(e.paramValue(tr, lock, pid::Rel)),
                  e.envLevel(tr), e.envStage(tr));
}

void graphFilter(Canvas& c, const Engine& e, int tr, int lock,
                 int x, int y, int w, int h) {
    const float cut = cl01(e.paramValue(tr, lock, pid::Cut));
    const float res = cl01(e.paramValue(tr, lock, pid::Res));
    const float env = cl01(e.paramValue(tr, lock, pid::EnvAmt));
    const int type = int(std::lround(
        cl01(e.paramValue(tr, lock, pid::Type)) * 3.0f));
    const float cn = cl01(cut + env * cl01(e.envLevel(tr)));
    const float fc = std::clamp(40.0f * std::pow(2.0f, cn * 8.8f),
                                20.0f, 20000.0f);
    static const uint8_t kCurve[4] = {kCyan, kGreen, kOrange, kMagenta};
    const int base = y + h - 1;
    int prev = -1;
    for (int i = 0; i < w; ++i) {
        const float f = 20.0f * std::pow(1000.0f,
                                         float(i) / float(std::max(1, w - 1)));
        const float r = f / fc;
        float mag = 0.0f;
        if (type == 0) {
            const float r2 = r * r;
            mag = 1.0f / std::sqrt(1.0f + r2 * r2);
        } else if (type == 1) {
            mag = 1.0f / std::sqrt(1.0f + r * r);
        } else if (type == 2) {
            mag = r / std::sqrt(1.0f + r * r);
        } else {
            mag = r * r / std::sqrt(1.0f + r * r * r * r);
        }
        const float lr = std::log2(std::max(r, 1.0e-4f));
        mag *= 1.0f + res * 3.5f * std::exp(-lr * lr * 1.6f);
        const float db = 20.0f * std::log10(mag + 1.0e-6f);
        const float norm = cl01((db + 42.0f) / 54.0f);
        const int yy = base - int(norm * float(h - 1));
        c.vline(x + i, yy, base - yy + 1, kDark);
        if (prev >= 0) c.line(x + i - 1, prev, x + i, yy, kCurve[type]);
        prev = yy;
    }
    const int cxp = x + int(std::log(fc / 20.0f) / std::log(1000.0f) *
                            float(w - 1));
    for (int yy = y; yy <= base; yy += 2) c.plot(cxp, yy, kGold);
}

void graphLfo(Canvas& c, const Engine& e, int tr, int lock,
              int x, int y, int w, int h) {
    const int shape = int(std::lround(
        cl01(e.paramValue(tr, lock, pid::LfoWave)) * 5.0f));
    const float depth = cl01(e.paramValue(tr, lock, pid::LfoDepth));
    const float phase = e.lfoPhase(tr);
    const int mid = y + h / 2;
    c.hline(x, mid, w, kDark);
    int prevDim = -1, prev = -1;
    for (int i = 0; i < w; ++i) {
        const float ph = float(i) / float(std::max(1, w - 1)) * 2.0f;
        const float s = shapeValue(shape, ph);
        const int yd = mapY(s, y, h);
        const int yw = mapY(s * depth, y, h);
        c.vline(x + i, std::min(yd, mid), std::abs(yd - mid) + 1, kDark);
        if (prevDim >= 0) c.line(x + i - 1, prevDim, x + i, yd, kBlue);
        if (prev >= 0) c.line(x + i - 1, prev, x + i, yw, kMagenta);
        prevDim = yd;
        prev = yw;
    }
    const int px = x + int(phase * float(w - 1));
    const int py = mapY(shapeValue(shape, phase * 2.0f) * depth, y, h);
    c.fill(px, py - 1, 2, 2, kGold);
}

void graphScope(Canvas& c, const Engine& e, int tr, int lock,
                int x, int y, int w, int h) {
    const int wave = int(std::lround(
        cl01(e.paramValue(tr, lock, pid::Wave)) * 5.0f));
    const float pd = cl01(e.paramValue(tr, lock, pid::Pd));
    const float fm = cl01(e.paramValue(tr, lock, pid::Fm));
    const float ring = cl01(e.paramValue(tr, lock, pid::Ring));
    const float noise = cl01(e.paramValue(tr, lock, pid::Noise));
    static const uint8_t kColors[6] = {
        kCyan, kGreen, kYellow, kOrange, kMagenta, kBlue};
    int prev = -1;
    for (int i = 0; i < w; ++i) {
        const float t = float(i) / float(std::max(1, w - 1));
        float ph = t * 4.0f * kPi;
        ph += pd * std::sin(ph);
        float s = waveValue(wave, ph);
        s += std::sin(ph * 2.0f) * fm * 0.5f;
        s *= (1.0f - ring) + ring * std::sin(ph * 3.0f);
        s += (hash01(i) * 2.0f - 1.0f) * noise * 0.5f;
        const int yy = mapY(std::clamp(s, -1.2f, 1.2f) / 1.2f, y, h);
        if (prev >= 0)
            c.line(x + i - 1, prev, x + i, yy, kColors[wave]);
        prev = yy;
    }
}

void graphSampler(Canvas& c, const Engine& e, int tr, int lock,
                  int x, int y, int w, int h) {
    int count = 0;
    const float* data = e.sampleData(count);
    if (!data || count <= 0) {
        c.textAligned(Align::Center, x, w, y + h / 2 - 3, "NO SAMPLE", kGrey);
        return;
    }
    const float start = e.paramValue(tr, lock, spid::Start);
    const float end = e.paramValue(tr, lock, spid::End);
    c.waveform(x, y, w, h, data, count, start, end, e.samplePosition(tr));
}

void graphDrum(Canvas& c, const Engine& e, int tr, int lock,
               int x, int y, int w, int h) {
    const int type = int(std::lround(
        cl01(e.paramValue(tr, lock, dpid::Type)) * 5.0f));
    const float tune = cl01(e.paramValue(tr, lock, dpid::Tune));
    const float punch = cl01(e.paramValue(tr, lock, dpid::Punch));
    const float noise = cl01(e.paramValue(tr, lock, dpid::Noise));
    const float tone = cl01(e.paramValue(tr, lock, dpid::Tone));
    const int base = y + h - 1;
    const float rate = type == 0 ? 4.0f
                     : type == 1 ? 5.0f
                     : type == 2 ? 14.0f
                     : type == 3 ? 4.5f
                     : type == 4 ? 6.0f : 3.5f;
    int prevAmp = -1;
    int prevPitch = -1;
    for (int i = 0; i < w; ++i) {
        const float t = float(i) / float(std::max(1, w - 1));
        const float env = std::exp(-t * rate);
        const int yAmp = base - int(env * float(h - 1));
        c.vline(x + i, yAmp, base - yAmp + 1, kDark);
        if (prevAmp >= 0) c.line(x + i - 1, prevAmp, x + i, yAmp, kOrange);
        prevAmp = yAmp;

        if (type == 0 || type == 3) {
            const float p = 1.0f + punch * 3.5f * std::exp(-t * 18.0f);
            const int yp = y + int((1.0f - (p - 1.0f) / 3.5f) *
                                   float(h / 2));
            if (prevPitch >= 0)
                c.line(x + i - 1, prevPitch, x + i, yp, kPink);
            prevPitch = yp;
        }
    }
    for (int i = 0; i < 7; ++i) {
        const int hh = 1 + int(hash01(i * 3 + type) * 4.0f);
        c.vline(x + i, base - hh, hh, kGold);
    }
    c.vline(x + 1, y, std::min(3, h), kWhite);
    (void)tune;
    (void)noise;
    (void)tone;
}

void graphGranular(Canvas& c, const Engine& e, int tr, int lock,
                   int x, int y, int w, int h, uint64_t nowMs) {
    int count = 0;
    const float* data = e.sampleData(count);
    if (!data || count <= 0) {
        c.textAligned(Align::Center, x, w, y + h / 2 - 3, "NO SAMPLE", kGrey);
        return;
    }
    const int mid = y + h / 2;
    for (int col = 0; col < w; ++col) {
        const int i0 = int(int64_t(col) * count / w);
        int i1 = int(int64_t(col + 1) * count / w);
        if (i1 <= i0) i1 = i0 + 1;
        if (i1 > count) i1 = count;
        float mn = 0.0f, mx = 0.0f;
        for (int i = i0; i < i1; ++i) {
            mn = std::min(mn, data[i]);
            mx = std::max(mx, data[i]);
        }
        int top = mid - int(mx * float(h / 2 - 1));
        int bot = mid - int(mn * float(h / 2 - 1));
        if (top > bot) std::swap(top, bot);
        c.vline(x + col, top, bot - top + 1, kDark);
    }

    const float pos = cl01(e.paramValue(tr, lock, 0));
    const float size = cl01(e.paramValue(tr, lock, 1));
    const float dens = cl01(e.paramValue(tr, lock, 2));
    const float spray = cl01(e.paramValue(tr, lock, 3));
    const int cx = x + int(pos * float(w - 1));
    const int band = std::max(2, int(spray * float(w - 1)));
    const int bx0 = std::max(x, cx - band / 2);
    const int bx1 = std::min(x + w - 1, cx + band / 2);
    for (int yy = y; yy <= y + h - 1; yy += 2) {
        c.plot(bx0, yy, kPurple);
        c.plot(bx1, yy, kPurple);
    }
    c.vline(cx, y, h, kRed);
    const float time = e.grainActivity(tr) > 0.001f
                           ? float(nowMs % 60000u) / 1000.0f
                           : 0.0f;
    const int hatchShift = int(time * 7.0f) % 3;
    for (int yy = y + 1; yy < y + h; yy += 2) {
        for (int xx = bx0 + ((yy >> 1) + hatchShift) % 3; xx <= bx1; xx += 3)
            c.plot(xx, yy, kPurple);
    }

    static const uint8_t kGrainColors[6] = {
        kMagenta, kCyan, kYellow, kGreen, kPink, kLime};
    const int dots = 4 + int(dens * 12.0f);
    const int span = std::max(1, bx1 - bx0);
    for (int i = 0; i < dots; ++i) {
        const float seed = hash01(i * 7 + 3);
        const float speed = 0.10f + seed * 0.34f;
        float phase = time * speed + seed * 5.0f;
        phase -= std::floor(phase);
        const float norm = 0.5f + (seed * 2.0f - 1.0f) * 0.38f +
                           (phase * 2.0f - 1.0f) * 0.42f;
        const int gx = bx0 + std::clamp(int(norm * float(span + 1)), 0,
                                        span);
        const float wobble = std::sin(time * (1.2f + seed * 2.6f) +
                                      seed * 11.0f);
        const int gy = y + 2 + std::clamp(
            int((0.5f + 0.42f * wobble) * float(h - 4)), 0, h - 5);
        const int size = (hash01(i * 19 + 7) > 0.7f ||
                          phase < 0.25f) ? 2 : 1;
        c.fill(gx, gy, size, size,
               kGrainColors[(i + int(time * 3.0f)) % 6]);
    }
    const int gw = 4 + int(size * 22.0f);
    const int gx0 = std::max(x, cx - gw / 2);
    const int gx1 = std::min(x + w - 1, cx + gw / 2);
    c.hline(gx0, y, gx1 - gx0, kTeal);
    c.hline(gx0, y + h - 1, gx1 - gx0, kTeal);
    c.vline(gx0, y, h, kTeal);
    c.vline(gx1, y, h, kTeal);
}

void graphPhysical(Canvas& c, const Engine& e, int tr, int lock,
                   int x, int y, int w, int h) {
    const float decay = cl01(e.paramValue(tr, lock, 1));
    const float bright = cl01(e.paramValue(tr, lock, 2));
    const float exc = cl01(e.paramValue(tr, lock, 3));
    const int material = int(std::lround(
        cl01(e.paramValue(tr, lock, 5)) * 3.0f));
    const float pos = cl01(e.paramValue(tr, lock, 30));
    const float level = cl01(e.paramValue(tr, lock, 31));
    const int base = y + h - 1;
    const float rate = 0.8f + (1.0f - decay) * 5.0f;
    const int cycles = 5 + material * 2;
    c.vline(x + int(pos * float(w - 1)), y, h, kOrange);
    int prev = -1;
    for (int i = 0; i < w; ++i) {
        const float t = float(i) / float(std::max(1, w - 1));
        const float env = std::exp(-t * rate);
        float s = std::sin(2.0f * kPi * float(cycles) * t);
        if (material == 1)
            s = 0.7f * s + 0.3f * std::sin(2.0f * kPi * 3.1f * t);
        else if (material == 2)
            s = 0.65f * s + 0.35f * std::sin(2.0f * kPi * 1.414f * t * 3.0f);
        else if (material == 3)
            s *= 0.7f;
        s *= env * (0.35f + 0.65f * bright) * (0.4f + 0.6f * level);
        s *= 1.0f - 0.35f * pos * std::cos(2.0f * kPi * 2.0f * t);
        const int yy = base - int((s * 0.5f + 0.5f) * float(h - 1));
        if (prev >= 0) c.line(x + i - 1, prev, x + i, yy, kLime);
        prev = yy;
    }
    c.vline(x + 1, y, std::max(2, int(2.0f + 5.0f * exc)), kWhite);
}

void fmArrow(Canvas& c, int x0, int y0, int x1, int y1) {
    c.line(x0, y0, x1, y1, kGrey);
    const int dx = x1 == x0 ? 0 : (x1 > x0 ? -2 : 2);
    c.plot(x1, y1, kGrey);
    c.plot(x1 + dx, y1 - 1, kGrey);
    c.plot(x1 + dx, y1 + 1, kGrey);
}

void fmBus(Canvas& c, const int bx[4], int yBus, int srcA, int srcB,
           int dest) {
    int x0 = bx[dest] + 10;
    int x1 = bx[srcA] + 10;
    int x2 = bx[srcB] + 10;
    const int lo = std::min({x0, x1, x2});
    const int hi = std::max({x0, x1, x2});
    c.hline(lo, yBus, hi - lo + 1, kGrey);
    for (int i = srcA; i <= srcB; ++i)
        c.vline(bx[i] + 10, yBus - 2, 3, kGrey);
    c.vline(bx[dest] + 10, yBus - 3, 3, kGrey);
    c.plot(bx[dest] + 10 - 1, yBus - 3, kGrey);
    c.plot(bx[dest] + 10 + 1, yBus - 3, kGrey);
}

void graphFm4(Canvas& c, const Engine& e, int tr, int lock,
              int x, int y, int w, int h) {
    const int sp = e.sourcePage();
    const int base = 30 + (std::max(0, sp - 1)) * 6;
    if (sp > 0) {
        drawAdsrShape(c, x, y, w, h,
                      cl01(e.paramValue(tr, lock, base + 2)),
                      cl01(e.paramValue(tr, lock, base + 3)),
                      cl01(e.paramValue(tr, lock, base + 4)),
                      cl01(e.paramValue(tr, lock, base + 5)),
                      0.0f, -1, opAccent(sp - 1), kGold);
        return;
    }

    const int algo = std::clamp(int(std::lround(
        cl01(e.paramValue(tr, lock, 0)) * 5.0f)), 0, 5);
    bool carrier[4] = {};
    switch (algo) {
        case 0: carrier[0] = true; break;
        case 1: carrier[0] = carrier[2] = true; break;
        case 2: carrier[0] = true; break;
        case 3: carrier[0] = true; break;
        case 4: carrier[0] = true; break;
        default: carrier[0] = carrier[1] = carrier[2] = carrier[3] = true;
    }
    const int bx[4] = {x + 4, x + 34, x + 64, x + 94};
    const int by = y + 1;
    const int bw = 20, bh = std::min(9, h - 2);
    for (int i = 0; i < 4; ++i) {
        const uint8_t col = opAccent(i);
        if (carrier[i]) {
            c.fill(bx[i], by, bw, bh, col);
            char n[2] = {char('1' + i), 0};
            c.textAligned(Align::Center, bx[i], bw, by + 1, n, kBlack);
        } else {
            c.frame(bx[i], by, bw, bh, col);
            char n[2] = {char('1' + i), 0};
            c.textAligned(Align::Center, bx[i], bw, by + 1, n, col);
        }
    }
    const int ay = by + 4;
    auto left = [&](int i) { return bx[i]; };
    auto right = [&](int i) { return bx[i] + bw - 1; };
    switch (algo) {
        case 0:
            fmArrow(c, left(3), ay, right(2), ay);
            fmArrow(c, left(2), ay, right(1), ay);
            fmArrow(c, left(1), ay, right(0), ay);
            break;
        case 1:
            fmArrow(c, left(1), ay, right(0), ay);
            fmArrow(c, left(3), ay, right(2), ay);
            break;
        case 2:
            fmArrow(c, left(3), ay, right(2), ay);
            fmArrow(c, left(2), ay, right(1), ay);
            fmBus(c, bx, y + 10, 3, 3, 0);
            break;
        case 3:
            fmArrow(c, left(1), ay, right(0), ay);
            fmBus(c, bx, y + 10, 2, 3, 1);
            break;
        case 4:
            fmBus(c, bx, y + 10, 1, 3, 0);
            break;
        default:
            break;
    }
    c.hline(bx[3] + 3, y, 14, kDark);
    c.vline(bx[3] + 3, y, 2, kDark);
    c.vline(bx[3] + 16, y, 2, kDark);
}

void graphLofi(Canvas& c, const Engine& e, int tr, int lock,
               int x, int y, int w, int h) {
    const int bitsIdx = std::clamp(int(std::lround(
        cl01(e.paramValue(tr, lock, pid::Bits)) * 5.0f)), 0, 5);
    const int srIdx = std::clamp(int(std::lround(
        cl01(e.paramValue(tr, lock, pid::Sr)) * 5.0f)), 0, 5);
    const float fold = cl01(e.paramValue(tr, lock, pid::Fold));
    const float drive = cl01(e.paramValue(tr, lock, pid::Drive));
    static const int kBits[6] = {16, 12, 10, 8, 6, 4};
    static const int kDec[6] = {1, 2, 3, 4, 6, 8};
    const float q = std::pow(2.0f, float(kBits[bitsIdx] - 1));
    const int decim = kDec[srIdx];
    float hold = 0.0f;
    int prev = -1;
    for (int i = 0; i < w; ++i) {
        const float t = float(i) / float(std::max(1, w - 1));
        float s = std::sin(2.0f * kPi * 2.0f * t);
        if (fold > 0.01f) s = std::sin(s * (1.0f + fold * 9.0f));
        if (drive > 0.001f)
            s = std::tanh(s * (1.0f + drive * 10.0f)) /
                (1.0f + drive * 1.2f);
        s = std::round(s * q) / q;
        if (i % decim == 0) hold = s;
        const int yy = mapY(std::clamp(hold, -1.0f, 1.0f), y, h);
        if (prev >= 0) c.line(x + i - 1, prev, x + i, yy, kOrange);
        prev = yy;
    }
}

void graphFx(Canvas& c, const Engine& e, int tr, int lock,
             int x, int y, int w, int h) {
    const int fx = std::clamp(int(std::lround(
        cl01(e.paramValue(tr, lock, 54)) * 3.0f)), 0, 3);
    const float rate = cl01(e.paramValue(tr, lock, 55));
    const float depth = cl01(e.paramValue(tr, lock, 56));
    const float mix = cl01(e.paramValue(tr, lock, 58));
    const int mid = y + h / 2;
    if (fx == 0) {
        for (int i = 0; i < w; i += 2) c.plot(x + i, mid, kGrey);
        c.textAligned(Align::Center, x, w, mid - 3, "OFF", kGrey);
        return;
    }
    const float cycles = 1.0f + rate * 4.0f;
    const float amp = (0.35f + 0.65f * depth) * (0.5f + 0.5f * mix);
    if (fx == 2) {
        for (int k = 0; k < 4; ++k) {
            int prev = -1;
            for (int i = 0; i < w; ++i) {
                const float ph = float(i) / float(std::max(1, w - 1)) *
                                 cycles * 2.0f * kPi + float(k) * 0.9f;
                const float s = std::sin(ph) * amp;
                const int yy = mapY(s, y, h);
                if (prev >= 0)
                    c.line(x + i - 1, prev, x + i, yy,
                           k == 0 ? kCyan : kGreen);
                prev = yy;
            }
        }
        return;
    }
    for (int i = 0; i < w; ++i) {
        const float ph = float(i) / float(std::max(1, w - 1)) *
                         cycles * 2.0f * kPi;
        if (fx == 1) {
            const int y1 = mid - int(std::sin(ph) * amp *
                                     float(h / 2 - 1));
            const int y2 = mid - int(std::sin(ph + 1.57f) * amp *
                                     float(h / 2 - 1));
            c.plot(x + i, y1, kCyan);
            c.plot(x + i, y2, kYellow);
        } else {
            const float comb = std::sin(ph * 3.0f) *
                               (0.35f + 0.65f * std::cos(ph * 0.5f));
            c.plot(x + i, mid - int(comb * amp * float(h / 2 - 1)),
                   kMagenta);
        }
    }
}

void graphSend(Canvas& c, const Engine& e, int tr, int lock,
               int x, int y, int w, int h) {
    const float dly = cl01(e.paramValue(tr, lock, 60));
    const float rev = cl01(e.paramValue(tr, lock, 61));
    const int preD = e.paramValue(tr, lock, 64) > 0.5f ? 1 : 0;
    const int preR = e.paramValue(tr, lock, 65) > 0.5f ? 1 : 0;
    c.text(x + 1, y + 2, "DLY", kBlue);
    c.text(x + 62, y + 2, "REV", kGreen);
    const int by = y + 3;
    c.hline(x + 21, by + 2, 34, kDark);
    c.hline(x + 82, by + 2, 38, kDark);
    const int fwD = int(34.0f * dly);
    const int fwR = int(38.0f * rev);
    if (fwD > 0) c.fill(x + 21, by, fwD, 5, preD ? kGold : kBlue);
    if (fwR > 0) c.fill(x + 82, by, fwR, 5, preR ? kGold : kGreen);
}

void graphReverb(Canvas& c, const Engine& e, int tr, int lock,
                 int x, int y, int w, int h) {
    const int type = std::clamp(int(std::lround(
        cl01(e.paramValue(tr, lock, 72)) * 9.0f)), 0, 9);
    const float size = cl01(e.paramValue(tr, lock, 73));
    const float decay = cl01(e.paramValue(tr, lock, 74));
    const float damp = cl01(e.paramValue(tr, lock, 75));
    const float pre = cl01(e.paramValue(tr, lock, 76));
    const int base = y + h - 1;
    const int start = x + 2 + int(pre * float(w) * 0.25f);
    c.vline(start, y, h, kGold);
    (void)size;
    if (type == 9) {
        for (int i = start; i < x + w - 1; i += 3) {
            const float r = hash01(i * 7 + 3);
            if (r > 0.55f) {
                const int yy = base - int(r * float(h - 1));
                c.fill(i, yy, 1, 2, r > 0.8f ? kMagenta : kPurple);
            }
        }
        return;
    }
    int prev = -1;
    for (int i = start; i < x + w; ++i) {
        const float t = float(i - start) /
                        float(std::max(1, x + w - 1 - start));
        float env = 0.0f;
        switch (type) {
            case 0: env = std::exp(-t * (5.5f - decay * 2.0f)) *
                          (0.8f + 0.2f * std::sin(t * 45.0f)); break;
            case 1: env = std::exp(-t * (3.5f - decay * 1.5f)); break;
            case 2: env = std::exp(-t * (4.5f - decay * 2.0f)) *
                          (0.85f + 0.15f * std::sin(t * 70.0f)); break;
            case 3: env = std::exp(-t * (4.0f - decay * 2.0f)); break;
            case 4: env = std::exp(-t * (2.2f - decay * 0.8f)); break;
            case 5: env = std::exp(-t * 3.5f) *
                          (0.75f + 0.25f * std::sin(t * 60.0f)); break;
            case 6: env = std::exp(-t * 3.0f) *
                          (0.8f + 0.2f * std::sin(t * 25.0f)); break;
            case 7: env = t < 0.65f ? 1.0f : 0.0f; break;
            default: env = std::sin(kPi * std::min(1.0f, t * 1.2f)); break;
        }
        env *= (1.0f - 0.25f * damp);
        const int yy = base - int(cl01(env) * float(h - 1));
        c.vline(i, yy, base - yy + 1, kDark);
        if (prev >= 0) c.line(i - 1, prev, i, yy, kPurple);
        prev = yy;
    }
}

void graphDelay(Canvas& c, const Engine& e, int tr, int lock,
                int x, int y, int w, int h) {
    const int type = std::clamp(int(std::lround(
        cl01(e.paramValue(tr, lock, 78)) * 9.0f)), 0, 9);
    const float time = cl01(e.paramValue(tr, lock, 79));
    const float fb = cl01(e.paramValue(tr, lock, 80));
    const float tone = cl01(e.paramValue(tr, lock, 81));
    const float mod = cl01(e.paramValue(tr, lock, 82));
    const int base = y + h - 1;
    c.hline(x, base, w, kDark);
    const int start = x + 7;
    const int interval = 6 + int(time * float(w) * 0.16f);
    const int count = type == 4 ? 4 : 6;
    c.vline(x + 2, base - 4, 5, kYellow);
    for (int k = 0; k < count; ++k) {
        const int tx = start + k * interval;
        if (tx >= x + w - 2) break;
        const float amp = std::pow(std::max(0.05f, fb), float(k));
        const int hh = std::max(2, int(amp * float(h - 2)));
        if (type == 3 && (k & 1)) {
            c.vline(tx, y + 1, hh, kBlue);
        } else if (type == 5) {
            c.line(tx, base, tx + 4, base - hh, kRed);
        } else if (type == 4) {
            for (int j = 0; j < 4; ++j) {
                const int sx = tx + j * std::max(1, interval / 5);
                if (sx < x + w - 1)
                    c.vline(sx, base - hh / (j + 1), hh / (j + 1),
                            j == 0 ? kOrange : kGold);
            }
        } else {
            c.vline(tx, base - hh, hh, k == 0 ? kYellow : kOrange);
        }
        c.fill(tx - 1, base - hh, 2, 2,
               k == 0 ? kYellow : kOrange);
    }
    (void)tone;
    (void)mod;
}

void graphMaster(Canvas& c, const Engine& e, int tr, int lock,
                 int x, int y, int w, int h) {
    const float limit = 0.5f + 0.5f * cl01(e.paramValue(tr, lock, 84));
    const float width = cl01(e.paramValue(tr, lock, 85));
    const float level = cl01(e.paramValue(tr, lock, 86));
    const int base = y + h - 1;
    int prev = -1;
    for (int i = 0; i < w; ++i) {
        const float in = float(i) / float(std::max(1, w - 1));
        const float out = std::min(in, limit);
        const int yy = base - int(out * float(h - 1));
        if (prev >= 0) c.line(x + i - 1, prev, x + i, yy, kRed);
        prev = yy;
    }
    const int cx = x + w / 2;
    c.vline(cx, y + 1, h - 2, kDark);
    const int spread = int(width * float(w) * 0.22f);
    c.vline(cx - spread, y + 3, h - 5, kCyan);
    c.vline(cx + spread, y + 3, h - 5, kCyan);
    (void)level;
}

void graphMidiFx(Canvas& c, const Engine& e, int tr, int lock,
                 int x, int y, int w, int h) {
    const int arp = std::clamp(int(std::lround(
        e.paramValue(tr, lock, mfx::Arp) * 4.0f)), 0, 4);
    const int rateIdx = std::clamp(int(std::lround(
        e.paramValue(tr, lock, mfx::Rate) * 5.0f)), 0, 5);
    const int chord = std::clamp(int(std::lround(
        e.paramValue(tr, lock, mfx::Chord) * 7.0f)), 0, 7);
    const int oct = 1 + std::clamp(int(std::lround(
        e.paramValue(tr, lock, mfx::Oct) * 3.0f)), 0, 3);
    static const int kHits[6] = {1, 2, 3, 4, 6, 8};
    const int hits = kHits[rateIdx];
    const int base = y + h - 1;
    c.hline(x, base, w, kDark);
    if (arp == 0 && chord == 0) {
        c.textAligned(Align::Center, x, w, y + h / 2 - 3, "NO MIDI FX",
                      kTeal);
        return;
    }
    if (arp == 0) {
        static const int kIntervals[8][4] = {
            {0, 0, 0, 0}, {0, 4, 7, 0}, {0, 3, 7, 0},
            {0, 7, 12, 0}, {0, 4, 7, 11}, {0, 12, 24, 0},
            {0, 5, 7, 0}, {0, 3, 6, 0}};
        const int n = chord == 0 ? 1 : (chord == 4 ? 4 : 3);
        for (int i = 0; i < n; ++i) {
            const int bx = x + 8 + i * 16;
            const int bh = 3 + (kIntervals[chord][i] % 12) * (h - 4) / 14;
            c.vline(bx, base - bh, bh, i == 0 ? kTeal : kCyan);
        }
        return;
    }
    const int slot = std::max(2, w / std::max(1, hits));
    for (int i = 0; i < hits; ++i) {
        int step = i;
        if (arp == 2) step = hits - 1 - i;
        else if (arp == 3) step = i < hits / 2 ? i : hits - 1 - i;
        else if (arp == 4) step = int(hash01(i * 17 + 3) * float(hits));
        const int bh = 2 + (step + chord * 2 + (oct - 1) * 3) %
                       std::max(1, h - 2);
        const int bx = x + i * slot + 1;
        c.vline(bx, base - bh, bh, i == 0 ? kTeal : kCyan);
    }
}

void graphMotion(Canvas& c, const Engine& e, int x, int y, int w, int h) {
    static const char* const kNames[6] = {"AX", "AY", "AZ",
                                          "GX", "GY", "GZ"};
    static const uint8_t kColors[6] = {kRed, kOrange, kYellow,
                                       kGreen, kCyan, kMagenta};
    const int slot = std::max(1, w / 6);
    const int barTop = y + 7;
    const int base = y + h - 1;
    c.hline(x, base, w, kDark);
    for (int i = 0; i < 6; ++i) {
        const int bx = x + i * slot + 2;
        const float v = std::clamp(e.motionSource(i + 1), -1.0f, 1.0f);
        c.text(bx, y, kNames[i], kColors[i]);
        const int bh = int(std::fabs(v) * float(base - barTop + 1));
        if (bh > 0)
            c.fill(bx, base - bh + 1, slot - 3, bh, kColors[i]);
    }
}

void graphTrig(Canvas& c, const Engine& e, int track, int x, int y,
               int w, int h) {
    const int page = e.stepPage();
    const int selected = e.selectedStep();
    const int len = e.patternLength();
    const int base = y + h - 1;
    const int slot = std::max(1, w / Engine::kStepsPerPage);
    c.hline(x, base, w, kDark);
    for (int i = 0; i < Engine::kStepsPerPage; ++i) {
        const int step = page * Engine::kStepsPerPage + i;
        if (step >= len) break;
        const int bx = x + i * slot;
        const int bw = std::max(1, slot - 1);
        const bool active = e.stepActive(track, step);
        const bool sel = step == selected;
        if (sel) c.fill(bx, y, bw, h, kDark);
        if (!active) {
            c.plot(bx, base - 1, kDark);
            continue;
        }
        const int prob = e.stepProbability(track, step);
        const int hh = std::clamp(prob * (h - 2) / 100, 1, h - 2);
        c.fill(bx, base - hh, bw, hh, trackAccent(track));
        const int ratchet = e.stepRatchet(track, step);
        for (int k = 1; k < ratchet; ++k)
            c.hline(bx, base - hh * k / ratchet, bw, kBlack);
        if (sel) {
            c.frame(bx, y, bw, h, kGold);
        }
    }
}

void drawGraph(Canvas& c, const Engine& e, int track, Machine machine,
               int page, int lock, int x, int y, int w, int h,
               uint64_t nowMs) {
    switch (Page(page)) {
        case Page::Src:
            if (machine == Machine::Sampler)
                graphSampler(c, e, track, lock, x, y, w, h);
            else if (machine == Machine::Drum)
                graphDrum(c, e, track, lock, x, y, w, h);
            else if (machine == Machine::Granular)
                graphGranular(c, e, track, lock, x, y, w, h, nowMs);
            else if (machine == Machine::Physical)
                graphPhysical(c, e, track, lock, x, y, w, h);
            else if (machine == Machine::Fm4)
                graphFm4(c, e, track, lock, x, y, w, h);
            else
                graphScope(c, e, track, lock, x, y, w, h);
            break;
        case Page::Flt: graphFilter(c, e, track, lock, x, y, w, h); break;
        case Page::Amp: graphAmp(c, e, track, lock, x, y, w, h); break;
        case Page::Lfo: graphLfo(c, e, track, lock, x, y, w, h); break;
        case Page::Lofi: graphLofi(c, e, track, lock, x, y, w, h); break;
        case Page::Fx: graphFx(c, e, track, lock, x, y, w, h); break;
        case Page::Send: graphSend(c, e, track, lock, x, y, w, h); break;
        case Page::Rev: graphReverb(c, e, track, lock, x, y, w, h); break;
        case Page::Dly: graphDelay(c, e, track, lock, x, y, w, h); break;
        case Page::Mstr: graphMaster(c, e, track, lock, x, y, w, h); break;
        case Page::Trig: graphTrig(c, e, track, x, y, w, h); break;
        case Page::Mod: graphMotion(c, e, x, y, w, h); break;
        case Page::MidiFx: graphMidiFx(c, e, track, lock, x, y, w, h); break;
        default: break;
    }
}

void drawFocusCell(Canvas& c, const Engine& e, int track, Machine machine,
                   int page, int slot, int p, int lock, bool sel) {
    const int x = 1 + slot * kCellStep;
    const int y = kFocusY;
    const uint8_t accent = pageAccent(page);
    if (sel) c.fill(x, y, kCellW, kFocusH, accent);
    const uint8_t nameCol = sel ? kBlack : kGrey;
    const uint8_t valCol = sel ? kBlack : kWhite;
    if (p < 0) {
        dashedFrame(c, x + 1, y + 1, kCellW - 2, kFocusH - 2, kDark);
        c.textAligned(Align::Center, x, kCellW, y + 1, "-", kDark);
        return;
    }
    const float v = cl01(e.paramValue(track, lock, p));
    const ParamInfo& info = paramInfo(machine, p);
    c.text(x + 2, y + 1, focusName(machine, p), nameCol);
    if (info.kind == Kind::Enum) {
        char full[24];
        const char* val = e.uiText(track, p, full, sizeof(full));
        char compact[12];
        shortValue(e, track, machine, p, v, val, compact, sizeof(compact), 3);
        c.textAligned(Align::Right, x, kCellW - 2, y + 1, compact, valCol);
    } else {
        c.bar(x + 17, y + 3, kCellW - 19, v,
              sel ? kBlack : accent, kDark);
    }
    if (lock >= 0 && e.stepLocked(track, lock, p))
        c.hline(x + 2, y + kFocusH - 1, kCellW - 4, kGold);
}

void drawSecCell(Canvas& c, const Engine& e, int track, Machine machine,
                 int page, int slot, int p, int lock, bool sel) {
    const int x = 1 + (slot - 4) * kCellStep;
    const int y = kSecY;
    const uint8_t accent = pageAccent(page);
    if (sel) c.fill(x, y, kCellW, kSecH, accent);
    const uint8_t iconCol = sel ? kBlack : accent;
    const uint8_t nameCol = sel ? kBlack : kGrey;
    const uint8_t valCol = sel ? kBlack : kWhite;
    if (p < 0) {
        dashedFrame(c, x + 1, y + 1, kCellW - 2, kSecH - 2, kDark);
        const char* label = "-";
        if (page == int(Page::Mstr) && slot >= 4 && slot <= 6) {
            static const char* const kSpare[3] = {"S1", "S2", "S3"};
            label = kSpare[slot - 4];
        }
        c.textAligned(Align::Center, x, kCellW, y + 6, label, kDark);
        return;
    }
    const float v = cl01(e.paramValue(track, lock, p));
    char full[24];
    const char* val = e.uiText(track, p, full, sizeof(full));
    char compact[12];
    shortValue(e, track, machine, p, v, val, compact, sizeof(compact), 4);
    drawParamIcon(c, x + 1, y + 3, 12, machine, p, v, iconCol);
    c.text(x + 15, y + 2, shortName(machine, p), nameCol);
    c.text(x + 15, y + 10, compact, valCol);
    if (lock >= 0 && e.stepLocked(track, lock, p))
        c.hline(x + 2, y + kSecH - 1, kCellW - 4, kGold);
}

void drawGridPage(Canvas& c, const Engine& e, int track, Machine machine,
                  int page, int selRow, int lock, uint64_t nowMs) {
    char title[32];
    const char* base = graphTitle(page, machine);
    const int count = page == int(Page::Src)
                          ? Engine::sourcePageCount(machine) : 1;
    const int sp = e.sourcePage();
    if (page == int(Page::Src) && count > 1) {
        if (machine == Machine::Fm4 && sp > 0)
            std::snprintf(title, sizeof(title), "%s OP%d %d/%d",
                          base, sp, sp + 1, count);
        else
            std::snprintf(title, sizeof(title), "%s %d/%d",
                          base, sp + 1, count);
    } else {
        std::snprintf(title, sizeof(title), "%s", base);
    }
    c.text(kGraphX + 2, kGraphY + 1, title, pageAccent(page));

    const int selP = e.pageSlotParam(selRow);
    if (selP >= 0) {
        char full[24];
        const char* val = e.uiText(track, selP, full, sizeof(full));
        char label[40];
        std::snprintf(label, sizeof(label), "%s %s",
                      shortName(machine, selP), val);
        c.textAligned(Align::Right, kGraphX, kGraphW - 2, kGraphY + 1,
                      label, kYellow);
    }

    drawGraph(c, e, track, machine, page, lock, kGraphX + 1, kGraphY + 8,
              kGraphW - 2, kGraphH - 9, nowMs);

    c.hline(0, kGraphY + kGraphH - 1, kWidth, kDark);
    c.hline(0, kSecY - 1, kWidth, kDark);
    for (int i = 1; i < 4; ++i) {
        c.vline(i * kCellStep, kFocusY, kFocusH + kSecH, kDark);
    }

    for (int slot = 0; slot < 8; ++slot) {
        const int p = e.pageSlotParam(slot);
        const bool sel = slot == selRow;
        if (slot < 4)
            drawFocusCell(c, e, track, machine, page, slot, p, lock, sel);
        else
            drawSecCell(c, e, track, machine, page, slot, p, lock, sel);
    }
}

}  // namespace

void Screen::notifyEdit(int param, uint64_t nowMs) {
    m_popupParam = param;
    m_popupUntil = nowMs + kPopupMs;
}

void Screen::notifyStatus(const char* text, uint64_t nowMs) {
    std::snprintf(m_status, sizeof(m_status), "%s", text ? text : "");
    m_statusUntil = nowMs + 1800;
}

Hit Screen::hitTest(int x, int y, Machine machine, int page, bool gridView) {
    const int bank = std::clamp(page / kBankPages, 0, kBankCount - 1);

    if (pageHasGrid(page) && y < 9 && x >= 46 && x < 77)
        return {Hit::Action, 10};  // LIST / GRID toggle
    if (y < 9 && x >= 80) return {Hit::Tempo, 0};  // tempo readout / focus

    // Footer: 6 page tabs plus MOR.
    if (y >= 56 && y < 64) {
        for (int i = 0; i <= kBankPages; ++i) {
            const int l = tabLeft(i);
            if (x >= l && x < l + kTabWidth) {
                if (i == kBankPages) return {Hit::Bank, 0};
                return {Hit::Page, bank * kBankPages + i};
            }
        }
        return {};
    }

    if (page == int(Page::Ui)) {
        if (y >= 17 && y < 49 && x >= 2 && x < 124)
            return {Hit::Param, std::clamp((y - 17) / 8, 0, 3)};
        return {};
    }
    if (page >= int(Page::Spare5)) return {};

    // Pattern and song grids.
    if (page == int(Page::Pattern) || page == int(Page::Song)) {
        if (page == int(Page::Song) && y >= 9 && y < 17 && x >= 88)
            return {Hit::Action, 1};  // song mode
        if (y >= 18 && y < 50 && x >= 4 && x < 124) {
            const int col = (x - 4) / 30;
            const int row = (y - 18) / 8;
            const int cell = row * 4 + col;
            if (cell >= 0 && cell < 16) return {Hit::Cell, cell};
        }
        return {};
    }

    // Settings rows. Row 0/1 are parameters; rows 2/3 carry the export
    // buttons.
    if (page == int(Page::Set)) {
        if (y >= 17 && y < 33 && x >= 2 && x < 124)
            return {Hit::Param, std::clamp((y - 17) / 8, 0, 1)};
        if (y >= 33 && y < 49 && x >= 50 && x < 124) {
            const bool song = y >= 41;
            if (x >= 92) return {Hit::Action, song ? 7 : 6};  // OGG
            return {Hit::Action, song ? 5 : 4};               // WAV
        }
        return {};
    }

    // Project browser.
    if (page == int(Page::Project)) {
        if (y >= 9 && y < 17) {
            if (x >= 82 && x < 94) return {Hit::Action, 1};   // page -
            if (x >= 114 && x < 126) return {Hit::Action, 2}; // page +
            return {};
        }
        if (y >= 17 && y < 49 && x >= 2 && x < 126) {
            const int row = std::clamp((y - 17) / 8, 0, 3);
            return {Hit::Cell, row};  // page offset added by the caller
        }
        if (y >= 49 && y < 56) {
            if (x < 34) return {Hit::Action, 3};   // NEW
            if (x < 68) return {Hit::Action, 4};   // SAVE
            if (x < 102) return {Hit::Action, 5};  // RENAME
            return {Hit::Action, 6};               // DEL
        }
        return {};
    }

    // Mixer: two columns of four tracks.
    if (page == int(Page::Mix)) {
        if (y >= 9 && y < 53 && x >= 2 && x < 124) {
            const int col = std::clamp((x - 2) / 62, 0, 1);
            const int row = std::clamp((y - 9) / 11, 0, 3);
            return {Hit::Param, col * 4 + row};
        }
        return {};
    }

    // Machine browser: two columns of three, below the title.
    if (page == int(Page::Mach)) {
        if (y >= 18 && y < 54 && x >= 2 && x < 124) {
            const int col = std::clamp((x - 2) / 62, 0, 1);
            const int row = std::clamp((y - 18) / 12, 0, 2);
            return {Hit::Param, row * 2 + col};
        }
        return {};
    }

    // Visual grid pages.
    if (pageHasGrid(page) && gridView) {
        if (y >= kFocusY && y < kSecY) {
            const int rel = x - 1;
            if (rel >= 0 && rel < 124) {
                const int slot = rel / kCellStep;
                if (rel % kCellStep < kCellW) return {Hit::Param, slot};
            }
            return {};
        }
        if (y >= kSecY && y < 56) {
            const int rel = x - 1;
            if (rel >= 0 && rel < 124) {
                const int slot = 4 + rel / kCellStep;
                if (rel % kCellStep < kCellW) return {Hit::Param, slot};
            }
            return {};
        }
        return {};
    }

    // List rows.
    if (y >= 9 && y < 9 + kRows * 8) return {Hit::Param, (y - 9) / 8};
    return {};
}

void Screen::draw(Canvas& c, const Engine& e, uint64_t nowMs) {
    c.clear(kBlack);

    const int track = e.track();
    const Machine mach = e.machine(track);
    const int page = e.page();
    const int bank = std::clamp(page / kBankPages, 0, kBankCount - 1);
    const int selRow = e.row();
    const int lockStepValue = e.lockStep();
    const bool playing = e.playing();
    const int head = e.playhead();
    const int displayLock = lockStepValue >= 0
                                ? lockStepValue
                                : (playing && head >= 0 ? head : -1);
    const int midiIn = e.midiInputCount();
    if (midiIn != m_midiInSeen) {
        m_midiInSeen = midiIn;
        m_midiInUntil = nowMs + 250;
    }

    // ---- header (9px) ----
    char tag[3] = {'T', char('1' + track), 0};
    const int tagW = Canvas::textWidth(tag);
    c.fill(2, 1, tagW + 4, 7, trackAccent(track));
    c.text(4, 1, tag, kBlack);

    char noteBuf[8];
    Engine::formatNote(e.lastNote(track), noteBuf, sizeof(noteBuf));
    c.text(4 + tagW + 6, 1, noteBuf, kGrey);

    if (pageHasGrid(page)) {
        c.frame(46, 0, 30, 8, kDark);
        c.textAligned(Align::Center, 46, 30, 1,
                      e.gridView() ? "LIST" : "GRID", kGrey);
    }

    char right[24];
    if (lockStepValue >= 0)
        std::snprintf(right, sizeof(right), "LCK%02d", lockStepValue + 1);
    else if (playing && head >= 0)
        std::snprintf(right, sizeof(right), "%d %.1f", head + 1,
                      double(e.tempo()));
    else if (e.recording())
        std::snprintf(right, sizeof(right), "S%02d %.1f",
                      e.selectedStep() + 1, double(e.tempo()));
    else
        std::snprintf(right, sizeof(right), "-- %.1f", double(e.tempo()));
    const bool tempoFocus = e.tempoFocus();
    if (tempoFocus) c.fill(86, 0, 40, 8, kWhite);
    c.textAligned(Align::Right, 2, 124, 1, right,
                  tempoFocus ? kBlack : kWhite);

    // ---- body ----
    if (pageHasGrid(page) && e.gridView()) {
        drawGridPage(c, e, track, mach, page, selRow, displayLock, nowMs);
    } else if (page == int(Page::Pattern)) {
        c.text(4, 9, "PATTERN", pageAccent(page));
        char len[12];
        std::snprintf(len, sizeof(len), "LEN %d", e.patternLength());
        c.textAligned(Align::Right, 2, 122, 9, len, kWhite);

        const int current = e.currentPattern();
        for (int i = 0; i < Engine::kPatternCount; ++i) {
            const int col = i & 3;
            const int row = i >> 2;
            const int x = 4 + col * 30;
            const int y = 18 + row * 8;
            const bool sel = i == current;
            if (sel) c.fill(x, y, 30, 8, pageAccent(page));
            char num[4];
            std::snprintf(num, sizeof(num), "%02d", i + 1);
            c.textAligned(Align::Center, x, 30, y, num,
                          sel ? kBlack : kGrey);
        }
    } else if (page == int(Page::Song)) {
        c.text(4, 9, "SONG", pageAccent(page));
        c.textAligned(Align::Right, 2, 122, 9, e.songMode() ? "ON" : "OFF",
                      e.songMode() ? kWhite : kGrey);

        const int pos = e.songPosition();
        for (int i = 0; i < Engine::kSongSlots; ++i) {
            const int col = i & 3;
            const int row = i >> 2;
            const int x = 4 + col * 30;
            const int y = 18 + row * 8;
            const bool sel = i == pos;
            if (sel) c.fill(x, y, 30, 8, pageAccent(page));
            char num[4];
            std::snprintf(num, sizeof(num), "%02d", e.songSlot(i) + 1);
            c.textAligned(Align::Center, x, 30, y, num,
                          sel ? kBlack : kGrey);
        }
    } else if (page == int(Page::Project)) {
        c.text(4, 9, "PROJECTS", pageAccent(page));
        const int count = e.projectCount();
        const int pages = std::max(1, (count + 3) / 4);
        const int pageIndex = std::clamp(e.projectPage(), 0, pages - 1);
        char pageText[12];
        std::snprintf(pageText, sizeof(pageText), "%d/%d", pageIndex + 1,
                      pages);
        c.text(96, 9, pageText, kGrey);
        c.text(84, 9, "<", kGrey);
        c.text(118, 9, ">", kGrey);

        for (int r = 0; r < 4; ++r) {
            const int index = pageIndex * 4 + r;
            const int y = 17 + r * 8;
            if (index >= count) {
                if (count == 0 && r == 0) {
                    c.text(4, y, "NO PROJECTS", kGrey);
                    c.text(4, y + 9, "TAP NEW", kGreen);
                }
                continue;
            }
            const bool current = index == e.projectIndex();
            if (current) c.fill(2, y, 122, 8, kGreen);
            char num[8];
            std::snprintf(num, sizeof(num), "%02d", index + 1);
            c.text(4, y, num, current ? kBlack : kDark);
            char name[32];
            std::snprintf(name, sizeof(name), "%.18s",
                          e.projectNameAt(index).c_str());
            c.text(20, y, name, current ? kBlack : kWhite);
            if (current) c.text(116, y, "*", kBlack);
        }

        static const char* const kActions[4] = {"NEW", "SAVE", "RENAME",
                                                "DEL"};
        static const int kActionX[4] = {4, 36, 68, 104};
        static const uint8_t kActionCol[4] = {kGreen, kCyan, kGold, kRed};
        for (int i = 0; i < 4; ++i)
            c.text(kActionX[i], 49, kActions[i], kActionCol[i]);
    } else if (page == int(Page::Mach)) {
        c.text(4, 9, "MACHINE", pageAccent(page));

        const int current = int(e.machine(track));
        static const char* const kNames[Engine::kMachineCount] = {
            "BOREAS", "SAMPLER", "DRUM", "GRANULAR", "PHYSICAL", "FM4"};

        for (int i = 0; i < Engine::kMachineCount; ++i) {
            const int col = i & 1;
            const int row = i >> 1;
            const int x = 2 + col * 62;
            const int y = 18 + row * 12;
            const bool sel = i == current;
            const uint8_t accent = machineAccent(Machine(i));
            if (sel) {
                c.fill(x, y, 60, 11, accent);
            } else {
                c.frame(x, y, 60, 11, kDark);
            }
            c.fill(x + 3, y + 3, 4, 4, sel ? kBlack : accent);
            c.text(x + 10, y + 2, kNames[i], sel ? kBlack : accent);
        }
    } else if (page == int(Page::Mix)) {
        // Eight compact channel strips: level, pan and a selection frame.
        for (int t = 0; t < Engine::kTracks; ++t) {
            const int col = t / 4;
            const int row = t % 4;
            const int x = 2 + col * 62;
            const int y = 9 + row * 11;
            const bool sel = t == track;

            if (sel) c.fill(x, y, 60, 10, kDark);

            char name[4];
            std::snprintf(name, sizeof(name), "T%d", t + 1);
            c.text(x + 2, y + 1, name,
                   sel ? kWhite : trackAccent(t));

            const float level = e.param(t, pid::Level);
            c.bar(x + 17, y + 3, 33, level, trackAccent(t), kDark);

            const float pan = e.param(t, pid::Pan);
            const char* panText = pan < 0.42f ? "L" : (pan > 0.58f ? "R" : "C");
            c.text(x + 53, y + 1, panText, sel ? kWhite : kGrey);
        }
    } else if (page == int(Page::Ui)) {
        c.text(4, 9, "UI", pageAccent(page));
        static const char* const kNames[4] = {
            "MIDI IN", "POPUP", "PROJECT", "VERSION"};
        static const char* const kPopups[3] = {"FULL", "SMALL", "OFF"};
        char project[24] = {};
        std::snprintf(project, sizeof(project), "%.16s",
                      e.projectName().c_str());
        const char* values[4] = {
            e.midiFocus() ? "FOCUS" : "CHAN",
            kPopups[std::clamp(e.popupMode(), 0, 2)],
            project, MICH_VERSION};
        for (int r = 0; r < 4; ++r) {
            const int y = 17 + r * 8;
            const bool sel = r == e.row();
            const int nw = Canvas::textWidth(kNames[r]);
            const int vw = Canvas::textWidth(values[r]);
            if (sel) {
                c.fill(2, y, nw + 4, 8, pageAccent(page));
                c.fill(124 - vw - 2, y, vw + 4, 8, pageAccent(page));
            }
            c.text(4, y, kNames[r], sel ? kBlack : kGrey);
            c.textAligned(Align::Right, 2, 122, y, values[r],
                          sel ? kBlack : kWhite);
        }
    } else if (page >= int(Page::Spare5)) {
        c.text(4, 9, "BANK D", kGrey);
        c.text(4, 24, "SPARE", kDark);
        c.text(4, 34, pageLabel(mach, page), kGrey);
    } else if (page == int(Page::Set)) {
        c.text(4, 9, "SETTINGS", pageAccent(page));
        static const char* const kThemeNames[4] = {
            "WHITE", "RED", "GREEN", "COLOR"};
        char theme[16] = {};
        std::snprintf(theme, sizeof(theme), "%s",
                      kThemeNames[std::clamp(e.theme(), 0, 3)]);
        static const char* const kScopes[2] = {"LCD", "PANEL"};
        const char* names[2] = {"THEME", "SCOPE"};
        const char* values[2] = {theme, kScopes[e.themeScope() ? 1 : 0]};
        for (int r = 0; r < 2; ++r) {
            const int y = 17 + r * 8;
            const bool sel = r == e.row();
            const int nw = Canvas::textWidth(names[r]);
            const int vw = Canvas::textWidth(values[r]);
            if (sel) {
                c.fill(2, y, nw + 4, 8, pageAccent(page));
                c.fill(124 - vw - 2, y, vw + 4, 8, pageAccent(page));
            }
            static const uint8_t kRowCol[2] = {kMagenta, kCyan};
            c.text(4, y, names[r], sel ? kBlack : kRowCol[r]);
            c.textAligned(Align::Right, 2, 122, y, values[r],
                          sel ? kBlack : kWhite);
        }
        const char* exports[2] = {"PATTERN", "SONG"};
        for (int r = 0; r < 2; ++r) {
            const int y = 33 + r * 8;
            c.text(4, y, exports[r], r == 0 ? kGreen : kOrange);
            c.fill(52, y, 32, 7, kGreen);
            c.text(58, y, "WAV", kBlack);
            c.fill(92, y, 30, 7, kOrange);
            c.text(98, y, "OGG", kBlack);
        }
    } else {
        for (int r = 0; r < kRows; ++r) {
            const int p = page * kRows + r;
            const int y = 9 + r * 8;
            const bool sel = r == selRow;

            if ((page == int(Page::Trig) || page == int(Page::Mod)) && r >= 4)
                continue;
            const ParamInfo& info = paramInfo(mach, p);
            if (info.name[0] == '\0') continue;
            char buf[16];
            const char* val = e.uiText(track, p, buf, sizeof(buf));
            const float pv = displayLock >= 0
                                 ? e.paramValue(track, displayLock, p)
                                 : e.param(track, p);
            const bool locked = displayLock >= 0 &&
                                e.stepLocked(track, displayLock, p);
            char nameBuf[8];
            std::snprintf(nameBuf, sizeof(nameBuf), locked ? "%s*" : "%s",
                          info.name);

            const int nameW = Canvas::textWidth(nameBuf);
            const int valW = Canvas::textWidth(val);
            if (sel) {
                c.fill(2, y, nameW + 4, 8, kWhite);
                c.fill(124 - valW - 2, y, valW + 4, 8, kWhite);
            }

            c.text(4, y, nameBuf, sel ? kBlack : kGrey);
            c.textAligned(Align::Right, 2, 122, y, val, sel ? kBlack : kWhite);

            const int barX = 34;
            const int barW = std::clamp(124 - valW - 2 - barX - 3, 18, 62);
            if (info.kind == Kind::Enum) {
                const int idx = int(std::lround(pv * float(info.labelCount - 1)));
                c.segments(barX, y + 2, barW, info.labelCount, idx, kWhite, kDark);
            } else {
                c.bar(barX, y + 2, barW, pv, kWhite, kDark);
            }
        }
    }

    // ---- footer: 6 page tabs + MOR ----
    for (int i = 0; i < kBankPages; ++i) {
        const int abs = bank * kBankPages + i;
        const int l = tabLeft(i);
        const char* label = pageLabel(mach, abs);
        if (page == abs) {
            c.fill(l, 56, kTabWidth - 1, 8, pageAccent(abs));
            c.text(l + 1, 57, label, kBlack);
        } else {
            c.text(l + 1, 57, label, kGrey);
        }
    }
    {
        const int l = tabLeft(kBankPages);
        c.text(l + 1, 57, "MOR", kGrey);
    }
    // ---- sample load status ----
    if (nowMs < m_statusUntil) {
        const int by = 9, bh = 47;
        c.fill(0, by, kWidth, bh, kBlack);
        c.hline(0, by, kWidth, kCyan);
        c.hline(0, by + bh - 1, kWidth, kCyan);
        c.textAligned(Align::Center, 0, kWidth, by + 4, "SAMPLE", kGrey);
        c.textAligned(Align::Center, 0, kWidth, by + 13, "LOADED", kWhite, 2);
        char name[24];
        std::snprintf(name, sizeof(name), "%.20s", m_status);
        c.textAligned(Align::Center, 0, kWidth, by + 34, name, kGrey);
        return;
    }

    if (page == int(Page::Mach) || page == int(Page::Pattern) ||
        page == int(Page::Song) || page == int(Page::Project) ||
        page == int(Page::Mix) || page == int(Page::Set) ||
        page == int(Page::Ui) || page >= int(Page::Spare5))
        return;
    if (m_popupParam < 0 || nowMs >= m_popupUntil) return;
    if (e.popupMode() == 2) return;

    // ---- value popup ----
    const int p = m_popupParam;
    const ParamInfo& info = paramInfo(mach, p);
    const float pv = displayLock >= 0
                         ? e.paramValue(track, displayLock, p)
                         : e.param(track, p);
    if (e.popupMode() == 1) {
        char buf[16];
        const char* val = e.uiText(track, p, buf, sizeof(buf));
        char line[32];
        std::snprintf(line, sizeof(line), "%s %s",
                      shortName(mach, p), val);
        const int tw = Canvas::textWidth(line);
        const int w = std::clamp(tw + 8, 34, 126);
        const int x = 124 - w;
        c.fill(x, 0, w, 8, kBlack);
        c.frame(x, 0, w, 8, kWhite);
        c.text(x + 3, 1, line, kWhite);
        return;
    }
    const int by = 9, bh = 47;

    c.fill(0, by, kWidth, bh, kBlack);
    c.hline(0, by, kWidth, pageAccent(page));
    c.hline(0, by + bh - 1, kWidth, pageAccent(page));

    char buf[16];
    const char* val = e.uiText(track, p, buf, sizeof(buf));

    const bool waveView =
        mach == Machine::Sampler && (p == spid::Start || p == spid::End);
    if (waveView) {
        const char* label = p == spid::Start ? "START" : "END";
        c.text(4, by + 3, label, pageAccent(page));
        c.textAligned(Align::Right, 2, 122, by + 2, val, kWhite, 2);

        int count = 0;
        const float* data = e.sampleData(count);
        if (data && count > 0) {
            const float startN = lockStepValue >= 0
                                     ? e.paramValue(track, lockStepValue, spid::Start)
                                     : e.param(track, spid::Start);
            const float endN = lockStepValue >= 0
                                   ? e.paramValue(track, lockStepValue, spid::End)
                                   : e.param(track, spid::End);
            c.waveform(4, by + 19, kWidth - 8, 23, data, count, startN, endN,
                       e.samplePosition(track));
        }
        return;
    }

    const int nameW = Canvas::textWidth(info.longName);
    c.text((kWidth - nameW) / 2, by + 4, info.longName, kGrey);
    c.textAligned(Align::Center, 0, kWidth, by + 12, val, kWhite, 3);

    if (info.kind == Kind::Enum) {
        const int idx = int(std::lround(pv * float(info.labelCount - 1)));
        c.segments(10, by + 37, kWidth - 20, info.labelCount, idx,
                   pageAccent(page), kDark);
    } else {
        c.bar(10, by + 37, kWidth - 20, pv, pageAccent(page), kDark);
    }
}

}  // namespace mich::ui
