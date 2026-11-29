#include "mich/ui/canvas.hpp"

#include "mich/ui/font_data.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mich::ui {
namespace {

constexpr Rgba kMono[4] = {
    {0, 0, 0},
    {235, 238, 240},
    {112, 117, 124},
    {54, 57, 62},
};
constexpr Rgba kRedTheme[4] = {
    {0, 0, 0},
    {255, 42, 42},
    {176, 24, 24},
    {86, 12, 12},
};
constexpr Rgba kGreenTheme[4] = {
    {0, 0, 0},
    {85, 255, 85},
    {45, 190, 58},
    {18, 95, 31},
};
constexpr Rgba kColor16[16] = {
    {8, 8, 15},        // black / background
    {244, 241, 232},   // primary
    {142, 150, 170},   // secondary
    {51, 58, 76},      // rules
    {255, 77, 90},     // red
    {93, 255, 122},    // green
    {255, 228, 90},    // yellow
    {92, 141, 255},    // blue
    {255, 100, 216},   // magenta
    {87, 232, 255},    // cyan
    {255, 166, 77},    // orange
    {181, 123, 255},   // purple
    {255, 143, 192},   // pink
    {182, 240, 90},    // lime
    {77, 255, 196},    // teal
    {255, 201, 77},    // gold
};

// How semantic roles collapse in the monochrome themes. Most accents are
// bright; purple and teal sit one level down so dense graphs stay readable.
constexpr uint8_t kRoleLevel[16] = {
    0, 1, 2, 3,
    1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 2, 1,
};

}  // namespace

Rgba themeColor(int theme, int level) {
    level &= 0x0F;
    if (theme == 3) return kColor16[level];
    const int mono = kRoleLevel[level];
    if (theme == 1) return kRedTheme[mono];
    if (theme == 2) return kGreenTheme[mono];
    return kMono[mono];
}


uint32_t utf8Next(const char*& p) {
    const auto* s = reinterpret_cast<const unsigned char*>(p);
    uint32_t cp;
    int len;
    if (s[0] < 0x80) {
        cp = s[0];
        len = 1;
    } else if ((s[0] & 0xE0) == 0xC0) {
        cp = (uint32_t(s[0] & 0x1F) << 6) | uint32_t(s[1] & 0x3F);
        len = 2;
    } else if ((s[0] & 0xF0) == 0xE0) {
        cp = (uint32_t(s[0] & 0x0F) << 12) | (uint32_t(s[1] & 0x3F) << 6) |
             uint32_t(s[2] & 0x3F);
        len = 3;
    } else {
        cp = (uint32_t(s[0] & 0x07) << 18) | (uint32_t(s[1] & 0x3F) << 12) |
             (uint32_t(s[2] & 0x3F) << 6) | uint32_t(s[3] & 0x3F);
        len = 4;
    }
    p += len;
    return cp;
}

void Canvas::clear(uint8_t c) {
    std::memset(m_px, c, sizeof(m_px));
}

void Canvas::plot(int x, int y, uint8_t c) {
    if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return;
    m_px[y * kWidth + x] = c;
}

void Canvas::fill(int x, int y, int w, int h, uint8_t c) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(kWidth, x + w);
    const int y1 = std::min(kHeight, y + h);
    for (int yy = y0; yy < y1; ++yy)
        std::memset(m_px + yy * kWidth + x0, c, size_t(x1 - x0));
}

void Canvas::invert(int x, int y, int w, int h) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(kWidth, x + w);
    const int y1 = std::min(kHeight, y + h);
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx) {
            uint8_t& v = m_px[yy * kWidth + xx];
            v = v == kBlack ? kWhite : kBlack;
        }
}

void Canvas::hline(int x, int y, int w, uint8_t c) { fill(x, y, w, 1, c); }
void Canvas::vline(int x, int y, int h, uint8_t c) { fill(x, y, 1, h, c); }

void Canvas::frame(int x, int y, int w, int h, uint8_t c) {
    hline(x, y, w, c);
    hline(x, y + h - 1, w, c);
    vline(x, y, h, c);
    vline(x + w - 1, y, h, c);
}

void Canvas::line(int x0, int y0, int x1, int y1, uint8_t c) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        plot(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int Canvas::textWidth(const char* s, int scale) {
    if (!s || !*s) return 0;
    const char* p = s;
    int w = 0;
    while (*p) w += advance(utf8Next(p));
    return (w - 1) * scale;
}

int Canvas::text(int x, int y, const char* s, uint8_t c, int scale) {
    if (!s) return x;
    const char* p = s;
    int cx = x;
    while (*p) {
        const uint32_t cp = utf8Next(p);
        const Glyph* g = glyph(cp);
        if (!g) continue;
        for (int gy = 0; gy < 7; ++gy) {
            const uint8_t row = g->rows[gy];
            for (int gx = 0; gx < g->w; ++gx) {
                if (!(row & (1u << gx))) continue;
                if (scale == 1) {
                    plot(cx + gx, y + gy, c);
                } else {
                    fill(cx + gx * scale, y + gy * scale, scale, scale, c);
                }
            }
        }
        cx += (g->w + 1) * scale;
    }
    return cx;
}

int Canvas::textAligned(Align a, int boxX, int boxW, int y, const char* s,
                        uint8_t c, int scale) {
    const int tw = textWidth(s, scale);
    int x = boxX;
    if (a == Align::Right) x = boxX + boxW - tw;
    if (a == Align::Center) x = boxX + (boxW - tw) / 2;
    text(x, y, s, c, scale);
    return x;
}

void Canvas::bar(int x, int y, int w, float norm, uint8_t fillCol,
                 uint8_t trackCol) {
    norm = std::clamp(norm, 0.0f, 1.0f);
    hline(x, y + 1, w, trackCol);
    const int fw = int(float(w) * norm + 0.5f);
    if (fw > 0) fill(x, y, fw, 3, fillCol);
}

void Canvas::segments(int x, int y, int w, int count, int active,
                      uint8_t fillCol, uint8_t trackCol) {
    if (count <= 0) return;
    const int gap = 1;
    const int cw = std::max(1, (w - (count - 1) * gap) / count);
    for (int i = 0; i < count; ++i)
        fill(x + i * (cw + gap), y, cw, 3, i <= active ? fillCol : trackCol);
}

void Canvas::waveform(int x, int y, int w, int h, const float* data, int count,
                      float startN, float endN, float playN,
                      uint8_t activeCol, uint8_t inactiveCol,
                      uint8_t markerCol, uint8_t playCol) {
    if (!data || count <= 0 || w <= 0 || h <= 0) return;

    const int mid = y + h / 2;
    const float half = std::max(1.0f, float(h) / 2.0f - 1.0f);
    const int markS = x + int(std::clamp(startN, 0.0f, 1.0f) * float(w - 1));
    const int markE = x + int(std::clamp(endN, 0.0f, 1.0f) * float(w - 1));

    hline(x, mid, w, kDark);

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

        int top = mid - int(mx * half);
        int bot = mid - int(mn * half);
        if (top > bot) std::swap(top, bot);
        if (top == bot) ++bot;

        const bool active = (x + col) >= markS && (x + col) <= markE;
        vline(x + col, top, bot - top + 1, active ? activeCol : inactiveCol);
    }

    vline(markS, y, h, markerCol);
    vline(markE, y, h, markerCol);
    if (playN >= 0.0f)
        vline(x + int(std::clamp(playN, 0.0f, 1.0f) * float(w - 1)),
              y, h, playCol);
}

void Canvas::copyToRgba8888(uint32_t* dst, int stride, int theme) const {
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const Rgba c = themeColor(theme, m_px[y * kWidth + x]);
            dst[y * stride + x] = 0xFF000000u | (uint32_t(c.b) << 16) |
                                  (uint32_t(c.g) << 8) | uint32_t(c.r);
        }
    }
}

void Canvas::copyToArgb(uint32_t* dst, int stride, int theme) const {
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const Rgba c = themeColor(theme, m_px[y * kWidth + x]);
            dst[y * stride + x] =
                0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) |
                uint32_t(c.b);
        }
    }
}

void Canvas::copyToRgb(uint8_t* dst, int theme) const {
    for (int i = 0; i < kWidth * kHeight; ++i) {
        const Rgba c = themeColor(theme, m_px[i]);
        dst[i * 3 + 0] = c.r;
        dst[i * 3 + 1] = c.g;
        dst[i * 3 + 2] = c.b;
    }
}

}  // namespace mich::ui
