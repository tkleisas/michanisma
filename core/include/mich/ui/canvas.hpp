#pragma once

// 128x64, four-level instrument display.
//
// This is the *only* renderer. JUCE and Android both blit the same
// framebuffer, so pixel parity is structural rather than aspirational.
// Authored at 1x; the host must scale by an integer factor and must not
// filter.

#include <cstdint>

namespace mich::ui {

constexpr int kWidth = 128;
constexpr int kHeight = 64;

// Sixteen semantic colour slots. The four legacy levels keep their
// contrast meaning; the remaining roles give the UI meaningful accents.
enum Level : uint8_t {
    kBlack = 0,
    kWhite = 1,   // primary text
    kGrey = 2,    // secondary text
    kDark = 3,    // rules, bar tracks
    kRed = 4,
    kGreen = 5,
    kYellow = 6,
    kBlue = 7,
    kMagenta = 8,
    kCyan = 9,
    kOrange = 10,
    kPurple = 11,
    kPink = 12,
    kLime = 13,
    kTeal = 14,
    kGold = 15,
};

enum class Align { Left, Right, Center };

struct Rgba {
    uint8_t r, g, b;
};

// 0 white, 1 red, 2 green, 3 colour.
Rgba themeColor(int theme, int level);

class Canvas {
public:
    Canvas() { clear(); }

    void clear(uint8_t c = kBlack);
    void plot(int x, int y, uint8_t c);
    void fill(int x, int y, int w, int h, uint8_t c);
    void invert(int x, int y, int w, int h);
    void hline(int x, int y, int w, uint8_t c = kWhite);
    void vline(int x, int y, int h, uint8_t c = kWhite);
    void frame(int x, int y, int w, int h, uint8_t c = kWhite);
    void line(int x0, int y0, int x1, int y1, uint8_t c = kWhite);

    // Draws UTF-8 text with the top-left of the 7px cap box at (x,y).
    // Returns the x after the last glyph.
    int text(int x, int y, const char* s, uint8_t c = kWhite, int scale = 1);
    int textAligned(Align a, int boxX, int boxW, int y, const char* s,
                    uint8_t c = kWhite, int scale = 1);

    // Horizontal value bar: 1px track, 3px fill.
    void bar(int x, int y, int w, float norm, uint8_t fillCol = kWhite,
             uint8_t trackCol = kDark);
    // Discrete indicator: one cell per enum value.
    void segments(int x, int y, int w, int count, int active,
                  uint8_t fillCol = kWhite, uint8_t trackCol = kDark);
    // Min/max waveform. The [startN,endN] region is white, the rest grey.
    // startN/endN/playN are 0..1; playN < 0 hides the playhead.
    void waveform(int x, int y, int w, int h, const float* data, int count,
                  float startN, float endN, float playN = -1.0f,
                  uint8_t activeCol = kCyan, uint8_t inactiveCol = kDark,
                  uint8_t markerCol = kYellow, uint8_t playCol = kRed);

    static int textWidth(const char* s, int scale = 1);

    const uint8_t* data() const { return m_px; }
    uint8_t at(int x, int y) const { return m_px[y * kWidth + x]; }

    // Android Bitmap.Config.ARGB_8888: bytes in memory are R,G,B,A.
    void copyToRgba8888(uint32_t* dst, int stride, int theme = 0) const;
    // JUCE Image PixelFormat::ARGB: native 0xAARRGGBB.
    void copyToArgb(uint32_t* dst, int stride, int theme = 0) const;
    // Straight RGB bytes, for PPM/PNG tooling.
    void copyToRgb(uint8_t* dst, int theme = 0) const;

private:
    uint8_t m_px[kWidth * kHeight];
};

uint32_t utf8Next(const char*& p);

}  // namespace mich::ui
