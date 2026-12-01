#pragma once

// The Michanisma display. UI state and layout live here so both the
// VST3 editor and the Android view render identical frames.

#include <cstdint>

#include "mich/engine.hpp"
#include "mich/ui/canvas.hpp"

namespace mich::ui {

struct Hit {
    enum Type { None, Param, Page, Bank, Cell, Action, Tempo };
    Type type = None;
    int index = 0;
};

class Screen {
public:
    void notifyEdit(int param, uint64_t nowMs);
    void notifyStatus(const char* text, uint64_t nowMs);

    void draw(Canvas& c, const Engine& e, uint64_t nowMs);

    // Hit-test in logical 128x64 coordinates. The machine and page select
    // the footer bank and the body layout.
    static Hit hitTest(int x, int y, Machine machine, int page,
                       bool gridView = true);

private:
    uint64_t m_popupUntil = 0;
    int m_popupParam = -1;
    uint64_t m_statusUntil = 0;
    char m_status[40] = {};
    int m_midiInSeen = 0;
    uint64_t m_midiInUntil = 0;
};

}  // namespace mich::ui
