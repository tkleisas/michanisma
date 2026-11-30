#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr int kRailWidth = 60;
constexpr int kMargin = 14;

juce::Colour colour(const mich::ui::Rgba& c) {
    return juce::Colour(c.r, c.g, c.b);
}

juce::Colour rgb(int r, int g, int b) {
    return juce::Colour(uint8_t(r), uint8_t(g), uint8_t(b));
}

juce::Font font(float size, bool bold = false) {
    return juce::Font("Sans", size,
                      bold ? juce::Font::bold : juce::Font::plain);
}

const uint8_t kTrackLevels[8] = {
    mich::ui::kRed, mich::ui::kGreen, mich::ui::kYellow, mich::ui::kBlue,
    mich::ui::kMagenta, mich::ui::kCyan, mich::ui::kOrange,
    mich::ui::kPurple};

}  // namespace

MichanismaAudioEditor::MichanismaAudioEditor(MichanismaAudioProcessor& processor)
    : AudioProcessorEditor(&processor),
      processor_(processor),
      displayImage_(juce::Image::ARGB, mich::ui::kWidth, mich::ui::kHeight,
                    true) {
    setOpaque(true);
    setResizable(true, true);
    setResizeLimits(800, 620, 1400, 1000);
    setWantsKeyboardFocus(true);
    setSize(920, 680);
    rebuildLayout();
    updateDisplayImage();
    startTimerHz(30);
}

MichanismaAudioEditor::~MichanismaAudioEditor() {
    stopTimer();
}

void MichanismaAudioEditor::rebuildLayout() {
    layout_ = {};
    const int railX = kMargin;
    const int contentX = railX + kRailWidth + 12;
    int scale = (getWidth() - contentX - kMargin) / mich::ui::kWidth;
    const int maxByHeight =
        (getHeight() - 34 - 10 - 96 - 8 - 34 - 42) / mich::ui::kHeight;
    scale = juce::jlimit(4, 8, std::min(scale, maxByHeight));
    const int displayW = scale * mich::ui::kWidth;
    const int displayH = scale * mich::ui::kHeight;

    layout_.display = {contentX, 34, displayW, displayH};

    const int trackGap = 3;
    const int trackH =
        std::min(40, (displayH - trackGap * 7) / 8);
    int y = 34;
    for (int i = 0; i < 8; ++i) {
        layout_.track[i] = {railX, y, kRailWidth, trackH};
        y += trackH + trackGap;
    }

    const int knobY = layout_.display.getBottom() + 10;
    const int knobH = 96;
    const int knobW = displayW / 4;
    for (int i = 0; i < 4; ++i)
        layout_.knob[i] = {contentX + i * knobW, knobY, knobW, knobH};

    const int buttonY = knobY;
    layout_.play = {railX, buttonY, kRailWidth, 28};
    layout_.rec = {railX, buttonY + 32, kRailWidth, 28};
    layout_.load = {railX, buttonY + 64, kRailWidth, 26};
    layout_.theme = {railX, buttonY + 94, kRailWidth, 26};

    const int stepsY = knobY + knobH + 8;
    layout_.steps = {contentX, stepsY, displayW, 34};
    layout_.stepPrev = {contentX, stepsY, 20, 34};
    layout_.stepNext = {contentX + displayW - 20, stepsY, 20, 34};
    const int padW = (displayW - 40 - 15 * 2) / 16;
    for (int i = 0; i < 16; ++i) {
        layout_.step[i] = {
            contentX + 20 + 2 + i * (padW + 2), stepsY, padW, 34};
    }

    layout_.footer = {contentX, stepsY + 42, displayW, 28};
}

void MichanismaAudioEditor::resized() {
    rebuildLayout();
    updateDisplayImage();
}

void MichanismaAudioEditor::updateDisplayImage() {
    mich::ui::Canvas canvas;
    processor_.screen().draw(canvas, processor_.engine(),
                             juce::Time::currentTimeMillis());
    juce::Image::BitmapData data(displayImage_,
                                 juce::Image::BitmapData::writeOnly);
    canvas.copyToArgb(reinterpret_cast<uint32_t*>(data.getPixelPointer(0, 0)),
                      data.lineStride / 4, processor_.engine().theme());
}

void MichanismaAudioEditor::timerCallback() {
    updateDisplayImage();
    repaint();
}

void MichanismaAudioEditor::paint(juce::Graphics& g) {
    const auto& engine = processor_.engine();
    const int theme = engine.theme();
    const auto ink = colour(mich::ui::themeColor(theme, mich::ui::kWhite));
    const auto dim = colour(mich::ui::themeColor(theme, mich::ui::kGrey));
    const auto accent = colour(mich::ui::themeColor(theme, mich::ui::kGreen));
    const auto base = rgb(8, 8, 9);
    const auto panel = rgb(20, 20, 22);
    const auto pad = rgb(15, 16, 18);
    const auto line = rgb(42, 45, 49);
    const bool colourful = theme == 3 && engine.themeScope() == 1;
    const int track = engine.track();
    const auto trackColour = colourful
                                 ? colour(mich::ui::themeColor(
                                       3, kTrackLevels[track]))
                                 : ink;

    g.fillAll(base);

    g.setColour(accent);
    g.setFont(font(18.0f, true));
    g.drawText("MICHANISMA", 14, 8, 240, 22, juce::Justification::centredLeft);
    g.setColour(dim);
    g.setFont(font(9.0f));
    g.drawText("8-TRACK GROOVEBOX / VST3", 148, 12, 260, 16,
               juce::Justification::centredLeft);

    const juce::String host =
        processor_.freeRun()
            ? "FREE PLAY"
            : (processor_.hostTransportSeen()
                   ? (processor_.hostPlaying() ? "HOST PLAY" : "HOST STOP")
                   : "FREE");
    g.setColour(processor_.hostPlaying() || processor_.freeRun() ? accent
                                                                 : dim);
    g.setFont(font(9.0f, true));
    g.drawText(host, getWidth() - 180, 12, 166, 16,
               juce::Justification::centredRight);

    g.setColour(line);
    g.fillRect(layout_.display.expanded(3));
    g.setColour(juce::Colours::black);
    g.fillRect(layout_.display);
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    g.drawImage(displayImage_, layout_.display.toFloat(), false);

    for (int i = 0; i < 8; ++i) {
        const bool active = i == track;
        const auto hue = colourful
                             ? colour(mich::ui::themeColor(
                                   3, kTrackLevels[i]))
                             : ink;
        const auto fill = active ? hue : pad;
        const auto border = active ? hue : line;
        g.setColour(fill);
        g.fillRect(layout_.track[i]);
        g.setColour(border);
        g.drawRect(layout_.track[i], 1);
        g.setColour(active ? base : dim);
        g.setFont(font(12.0f, true));
        g.drawText("T" + juce::String(i + 1), layout_.track[i].reduced(6, 0),
                   juce::Justification::centredLeft, false);
        static const char* const badges[6] = {"B", "S", "D", "G", "P", "F"};
        g.setFont(font(8.0f, true));
        g.setColour(active ? base : hue);
        g.drawText(badges[std::clamp(int(engine.machine(i)), 0, 5)],
                   layout_.track[i].reduced(4, 2),
                   juce::Justification::topRight, false);
    }

    drawPanelButton(g, layout_.play, engine.playing() ? "STOP" : "PLAY",
                    engine.playing(), accent, ink, pad, line);
    drawPanelButton(g, layout_.rec, "REC", engine.recording(), accent, dim,
                    pad, line);
    drawPanelButton(g, layout_.load, "LOAD", false, accent, dim, pad, line);
    drawPanelButton(g, layout_.theme, "THEME", false, accent, dim, pad, line);

    for (int i = 0; i < 4; ++i)
        drawKnob(g, i, ink, dim, accent, line);

    drawSteps(g, ink, dim, accent, line, pad);

    g.setColour(panel);
    g.fillRect(layout_.footer);
    g.setColour(line);
    g.drawRect(layout_.footer, 1);
    g.setFont(font(9.0f));
    g.setColour(dim);
    const juce::String left =
        "PAT " + juce::String(engine.currentPattern() + 1) + "   LEN " +
        juce::String(engine.patternLength()) + "   " +
        juce::String(engine.tempo(), 1) + " BPM";
    g.drawText(left, layout_.footer.reduced(7, 0),
               juce::Justification::centredLeft, false);
    g.setColour(dim.withAlpha(0.75f));
    g.drawText("SHIFT+STEP = LOCK   WHEEL = JOG",
               layout_.footer.reduced(7, 0),
               juce::Justification::centredRight, false);
}

void MichanismaAudioEditor::drawPanelButton(
    juce::Graphics& g, const juce::Rectangle<int>& r,
    const juce::String& text, bool active, juce::Colour accent,
    juce::Colour ink, juce::Colour fill, juce::Colour line) const {
    g.setColour(active ? accent : fill);
    g.fillRect(r);
    g.setColour(active ? accent : line);
    g.drawRect(r, 1);
    g.setColour(active ? rgb(8, 8, 9) : ink);
    g.setFont(font(9.0f, true));
    g.drawText(text, r, juce::Justification::centred, false);
}

void MichanismaAudioEditor::drawKnob(juce::Graphics& g, int slot,
                                     juce::Colour ink, juce::Colour dim,
                                     juce::Colour accent,
                                     juce::Colour line) const {
    const auto& engine = processor_.engine();
    auto r = layout_.knob[slot];
    const int param = focusParamForSlot(slot);
    const int track = engine.track();

    g.setFont(font(10.0f, true));
    g.setColour(param >= 0 ? ink : dim);
    if (param < 0) {
        g.drawText("-", r.removeFromTop(18), juce::Justification::centred,
                   false);
        g.setFont(font(8.0f));
        g.setColour(dim);
        g.drawText("NO FOCUS", r.removeFromTop(18),
                   juce::Justification::centred, false);
        return;
    }

    const auto info = mich::paramInfo(engine.machine(track), param);
    char value[24] = {};
    engine.uiText(track, param, value, sizeof(value));
    g.drawText(info.name, r.removeFromTop(18), juce::Justification::centred,
               false);

    const int diameter = std::min(r.getWidth() - 24, r.getHeight() - 26);
    const int cx = r.getCentreX();
    const int cy = r.getY() + diameter / 2 + 3;
    const float radius = float(std::max(10, diameter / 2 - 6));
    const auto valueNow = engine.param(track, param);

    g.setColour(line);
    g.fillEllipse(float(cx - radius - 4), float(cy - radius - 4),
                  float(radius * 2 + 8), float(radius * 2 + 8));
    g.setColour(rgb(12, 13, 15));
    g.fillEllipse(float(cx - radius), float(cy - radius),
                  float(radius * 2), float(radius * 2));

    constexpr float start = -2.35619449f;
    constexpr float end = 2.35619449f;
    juce::Path trackPath;
    trackPath.addCentredArc(float(cx), float(cy), radius + 3.0f,
                            radius + 3.0f, 0.0f, start, end, true);
    g.setColour(line);
    g.strokePath(trackPath, juce::PathStrokeType(2.0f));

    const float angle = start + valueNow * (end - start);
    juce::Path valuePath;
    valuePath.addCentredArc(float(cx), float(cy), radius + 3.0f,
                            radius + 3.0f, 0.0f, start, angle, true);
    g.setColour(accent);
    g.strokePath(valuePath, juce::PathStrokeType(3.0f));

    const float px = float(cx) + std::sin(angle) * (radius - 3.0f);
    const float py = float(cy) - std::cos(angle) * (radius - 3.0f);
    g.setColour(accent);
    g.drawLine(float(cx), float(cy), px, py, 2.0f);
    g.fillEllipse(float(cx - 3), float(cy - 3), 6.0f, 6.0f);

    g.setFont(font(9.0f, true));
    g.setColour(accent);
    g.drawText(value, r.withTrimmedTop(diameter + 2),
               juce::Justification::centredTop, false);
}

void MichanismaAudioEditor::drawSteps(juce::Graphics& g, juce::Colour ink,
                                      juce::Colour dim, juce::Colour accent,
                                      juce::Colour line,
                                      juce::Colour fill) const {
    const auto& engine = processor_.engine();
    const int track = engine.track();
    const int page = engine.stepPage();
    const int len = engine.patternLength();
    const int pages = std::max(1, (len + 15) / 16);
    const uint16_t mask = engine.stepMask(track);
    const uint16_t locks = engine.lockedSteps(track, page);
    const uint16_t chords = engine.pageChordMask(track, page);
    const int head = engine.playhead();
    const int selected = engine.selectedStep();
    const bool colourful = engine.theme() == 3 && engine.themeScope() == 1;
    const auto led = colourful
                         ? colour(mich::ui::themeColor(
                               3, kTrackLevels[std::clamp(track, 0, 7)]))
                         : ink;

    const auto drawChevron = [&](juce::Rectangle<int> r, bool forward,
                                 bool enabled) {
        juce::Path p;
        if (forward) {
            p.addTriangle(float(r.getX() + 7), float(r.getY() + 12),
                          float(r.getRight() - 7), float(r.getCentreY()),
                          float(r.getX() + 7), float(r.getBottom() - 12));
        } else {
            p.addTriangle(float(r.getRight() - 7), float(r.getY() + 12),
                          float(r.getX() + 7), float(r.getCentreY()),
                          float(r.getRight() - 7), float(r.getBottom() - 12));
        }
        g.setColour(enabled ? ink : dim.withAlpha(0.3f));
        g.fillPath(p);
    };
    drawChevron(layout_.stepPrev, false, page > 0);
    drawChevron(layout_.stepNext, true, page < pages - 1);

    for (int i = 0; i < 16; ++i) {
        const int absolute = page * 16 + i;
        const bool on = ((mask >> i) & 1u) != 0u;
        const bool locked = ((locks >> i) & 1u) != 0u;
        const bool chord = ((chords >> i) & 1u) != 0u;
        const bool isHead = head == absolute;
        const bool isSelected = selected == absolute;
        const auto& r = layout_.step[i];

        g.setColour(fill);
        g.fillRect(r);
        g.setColour(isHead ? accent : (isSelected ? ink : line));
        g.drawRect(r, (isHead || isSelected) ? 2 : 1);

        if (on) {
            g.setColour(led);
            g.fillRect(r.getX() + 5, r.getBottom() - 7, r.getWidth() - 10, 3);
        }
        if (chord) {
            g.setColour(led);
            g.fillRect(r.getX() + 9, r.getBottom() - 12, r.getWidth() - 18, 2);
        }
        if (locked) {
            g.setColour(colour(mich::ui::themeColor(3, mich::ui::kGold)));
            g.fillRect(r.getRight() - 7, r.getY() + 4, 4, 4);
        }
        if (i % 4 == 0) {
            g.setColour(on ? ink : dim);
            g.setFont(font(8.0f, true));
            g.drawText(juce::String(absolute + 1),
                       r.reduced(4, 2), juce::Justification::topLeft, false);
        }
    }
}

int MichanismaAudioEditor::focusParamForSlot(int slot) const {
    if (slot < 0 || slot > 3) return -1;
    const int page = processor_.engine().page();
    if (!isParamPage(page)) return -1;
    if (processor_.engine().gridView() && mich::pageHasGrid(page))
        return processor_.engine().focusParam(slot);
    return page * mich::kRows + slot;
}

bool MichanismaAudioEditor::isParamPage(int page) const {
    return (page >= 0 && page <= 5) || page == 9 || page == 10 ||
           (page >= 12 && page <= 15) || page == 17 || page == 18;
}

int MichanismaAudioEditor::hitSlot(int hitIndex) const {
    const int page = processor_.engine().page();
    if (processor_.engine().gridView() && mich::pageHasGrid(page))
        return hitIndex;
    return hitIndex;
}

juce::Point<int> MichanismaAudioEditor::logicalDisplayPoint(
    juce::Point<int> p) const {
    const auto& d = layout_.display;
    return {juce::jlimit(0, mich::ui::kWidth - 1,
                         (p.x - d.getX()) * mich::ui::kWidth / d.getWidth()),
            juce::jlimit(0, mich::ui::kHeight - 1,
                         (p.y - d.getY()) * mich::ui::kHeight / d.getHeight())};
}

void MichanismaAudioEditor::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    const auto p = e.getPosition();
    for (int i = 0; i < 8; ++i) {
        if (layout_.track[i].contains(p)) {
            processor_.engine().setTrack(i);
            repaint();
            return;
        }
    }
    if (layout_.play.contains(p)) {
        processor_.toggleTransport();
        repaint();
        return;
    }
    if (layout_.rec.contains(p)) {
        processor_.engine().setRecording(!processor_.engine().recording());
        repaint();
        return;
    }
    if (layout_.load.contains(p)) {
        chooseSample();
        return;
    }
    if (layout_.theme.contains(p)) {
        if (e.mods.isShiftDown())
            processor_.engine().setThemeScope(
                (processor_.engine().themeScope() + 1) % 2);
        else
            processor_.engine().setTheme((processor_.engine().theme() + 1) % 4);
        repaint();
        return;
    }

    if (layout_.display.contains(p)) {
        const auto lp = logicalDisplayPoint(p);
        pressOnDisplay_ = true;
        pressX_ = lp.x;
        pressY_ = lp.y;
        displayDragged_ = false;
        lastDragStep_ = 0;
        const auto hit = mich::ui::Screen::hitTest(
            lp.x, lp.y, processor_.engine().machine(processor_.engine().track()),
            processor_.engine().page(), processor_.engine().gridView());
        pressParam_ = hit.type == mich::ui::Hit::Param ? hit.index : -1;
        pressSlot_ = pressParam_;
        if (pressParam_ >= 0) processor_.engine().setRow(pressParam_);
        repaint();
        return;
    }

    if (layout_.stepPrev.contains(p)) {
        processor_.engine().setStepPage(processor_.engine().stepPage() - 1);
        repaint();
        return;
    }
    if (layout_.stepNext.contains(p)) {
        processor_.engine().setStepPage(processor_.engine().stepPage() + 1);
        repaint();
        return;
    }
    for (int i = 0; i < 16; ++i) {
        if (layout_.step[i].contains(p)) {
            handleStep(i, e.mods.isShiftDown());
            repaint();
            return;
        }
    }

    for (int i = 0; i < 4; ++i) {
        if (layout_.knob[i].contains(p) && focusParamForSlot(i) >= 0) {
            dragKnob_ = i;
            dragStartY_ = p.y;
            dragParam_ = focusParamForSlot(i);
            dragStartValue_ =
                processor_.engine().param(processor_.engine().track(),
                                          dragParam_);
            processor_.beginUiGesture(processor_.engine().track(), dragParam_);
            processor_.engine().setRow(i);
            repaint();
            return;
        }
    }
}

void MichanismaAudioEditor::mouseDrag(const juce::MouseEvent& e) {
    if (dragKnob_ >= 0 && dragParam_ >= 0) {
        const int track = processor_.engine().track();
        const auto info =
            mich::paramInfo(processor_.engine().machine(track), dragParam_);
        const float dy = float(dragStartY_ - e.getPosition().y);
        float next = dragStartValue_;
        if (info.kind == mich::Kind::Enum) {
            const float unit = info.labelCount > 1
                                   ? 1.0f / float(info.labelCount - 1)
                                   : 0.01f;
            next += std::round(dy / 14.0f) * unit;
        } else {
            next += dy / (e.mods.isShiftDown() ? 720.0f : 180.0f);
        }
        next = std::clamp(next, 0.0f, 1.0f);
        processor_.engine().setParam(track, dragParam_, next);
        processor_.notifyUiParamChanged(track, dragParam_);
        processor_.screen().notifyEdit(dragParam_,
                                       juce::Time::currentTimeMillis());
        repaint();
        return;
    }

    if (!pressOnDisplay_ || pressSlot_ < 0) return;
    const auto lp = logicalDisplayPoint(e.getPosition());
    const int dy = pressY_ - lp.y;
    if (!displayDragged_ && std::abs(dy) > 3) displayDragged_ = true;
    if (!displayDragged_) return;
    const int step = int(std::round(dy / 4.0f));
    const int delta = step - lastDragStep_;
    if (delta == 0) return;
    lastDragStep_ = step;
    const int page = processor_.engine().page();
    int param = -1;
    if (processor_.engine().gridView() && mich::pageHasGrid(page)) {
        param = processor_.engine().pageSlotParam(pressSlot_);
        if (param >= 0)
            processor_.engine().jogCell(pressSlot_, delta,
                                        e.mods.isShiftDown(), 20.0f);
    } else {
        param = page * mich::kRows + pressSlot_;
        processor_.engine().jog(delta, e.mods.isShiftDown(), 20.0f);
    }
    if (param >= 0) {
        processor_.notifyUiParamChanged(processor_.engine().track(), param);
        processor_.screen().notifyEdit(param,
                                       juce::Time::currentTimeMillis());
    }
    repaint();
}

void MichanismaAudioEditor::mouseUp(const juce::MouseEvent& e) {
    if (dragKnob_ >= 0 && dragParam_ >= 0) {
        processor_.endUiGesture(processor_.engine().track(), dragParam_);
        dragKnob_ = -1;
        dragParam_ = -1;
        repaint();
        return;
    }
    if (pressOnDisplay_) {
        if (!displayDragged_) {
            const auto lp = logicalDisplayPoint(e.getPosition());
            handleDisplayTap(lp.x, lp.y);
        }
        pressOnDisplay_ = false;
        pressParam_ = -1;
        pressSlot_ = -1;
        displayDragged_ = false;
        repaint();
    }
}

void MichanismaAudioEditor::mouseDoubleClick(const juce::MouseEvent& e) {
    const auto p = e.getPosition();
    if (layout_.display.contains(p)) {
        const auto lp = logicalDisplayPoint(p);
        const auto hit = mich::ui::Screen::hitTest(
            lp.x, lp.y, processor_.engine().machine(processor_.engine().track()),
            processor_.engine().page(), processor_.engine().gridView());
        if (hit.type != mich::ui::Hit::Param) return;
        processor_.engine().setRow(hit.index);
        const int page = processor_.engine().page();
        if (processor_.engine().gridView() && mich::pageHasGrid(page))
            processor_.engine().resetCell(hit.index);
        else
            processor_.engine().resetParam();
        if (const int param = processor_.engine().gridView() &&
                                      mich::pageHasGrid(page)
                                  ? processor_.engine().pageSlotParam(hit.index)
                                  : page * mich::kRows + hit.index;
            param >= 0) {
            processor_.notifyUiParamChanged(processor_.engine().track(),
                                            param);
            processor_.screen().notifyEdit(param,
                                           juce::Time::currentTimeMillis());
        }
        repaint();
        return;
    }
    for (int i = 0; i < 4; ++i) {
        if (layout_.knob[i].contains(p) && focusParamForSlot(i) >= 0) {
            const int param = focusParamForSlot(i);
            processor_.beginUiGesture(processor_.engine().track(), param);
            processor_.engine().resetCell(i);
            processor_.notifyUiParamChanged(processor_.engine().track(), param);
            processor_.endUiGesture(processor_.engine().track(), param);
            processor_.screen().notifyEdit(param,
                                           juce::Time::currentTimeMillis());
            repaint();
            return;
        }
    }
}

void MichanismaAudioEditor::mouseWheelMove(
    const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (layout_.display.contains(e.getPosition())) {
        const auto lp = logicalDisplayPoint(e.getPosition());
        int detents = int(std::round(wheel.deltaY * 8.0f));
        if (detents == 0 && wheel.deltaY != 0.0f)
            detents = wheel.deltaY > 0.0f ? 1 : -1;
        if (detents != 0)
            handleDisplayJog(lp.x, lp.y, detents, e.mods.isShiftDown());
        return;
    }
    AudioProcessorEditor::mouseWheelMove(e, wheel);
}

bool MichanismaAudioEditor::keyPressed(const juce::KeyPress&) {
    return false;
}

void MichanismaAudioEditor::handleDisplayJog(int x, int y, int detents,
                                             bool fine) {
    auto& engine = processor_.engine();
    const auto hit = mich::ui::Screen::hitTest(
        x, y, engine.machine(engine.track()), engine.page(), engine.gridView());
    if (hit.type != mich::ui::Hit::Param) return;
    const int page = engine.page();
    engine.setRow(hit.index);
    int param = -1;
    if (engine.gridView() && mich::pageHasGrid(page)) {
        param = engine.pageSlotParam(hit.index);
        if (param >= 0) engine.jogCell(hit.index, detents, fine, 20.0f);
    } else {
        param = page * mich::kRows + hit.index;
        engine.jog(detents, fine, 20.0f);
    }
    if (param >= 0) {
        processor_.notifyUiParamChanged(engine.track(), param);
        processor_.screen().notifyEdit(param,
                                       juce::Time::currentTimeMillis());
    }
    repaint();
}

void MichanismaAudioEditor::handleDisplayTap(int x, int y) {
    using namespace mich;
    auto& engine = processor_.engine();
    auto& screen = processor_.screen();
    const uint64_t now = juce::Time::currentTimeMillis();
    const int page = engine.page();
    const auto hit = ui::Screen::hitTest(
        x, y, engine.machine(engine.track()), page, engine.gridView());

    if (hit.type == ui::Hit::Page) {
        if (hit.index == 0 && page == 0)
            engine.nextSourcePage();
        else
            engine.setPage(hit.index);
    } else if (hit.type == ui::Hit::Bank) {
        engine.setPage(((page / kBankPages) + 1) % kBankCount * kBankPages);
    } else if (hit.type == ui::Hit::Cell) {
        if (page == int(Page::Pattern)) {
            engine.selectPattern(hit.index);
        } else if (page == int(Page::Song)) {
            engine.setSongSlot(hit.index, engine.currentPattern());
        } else if (page == int(Page::Project)) {
            screen.notifyStatus("HOST PRESETS USE THE DAW", now);
        }
    } else if (hit.type == ui::Hit::Action) {
        if (hit.index == 10) {
            engine.toggleView();
        } else if (page == int(Page::Song) && hit.index == 1) {
            engine.setSongMode(!engine.songMode());
        } else if (page == int(Page::Set) && hit.index >= 4 && hit.index <= 7) {
            screen.notifyStatus("EXPORT IN THE ANDROID BUILD", now);
        } else if (page == int(Page::Project)) {
            screen.notifyStatus("HOST PRESETS USE THE DAW", now);
        }
    } else if (hit.type == ui::Hit::Param) {
        if (page == int(Page::Set)) {
            engine.setRow(hit.index);
            if (hit.index == 0)
                engine.setTheme((engine.theme() + 1) % 4);
            else if (hit.index == 1)
                engine.setThemeScope((engine.themeScope() + 1) % 2);
        } else if (page == int(Page::Ui)) {
            engine.setRow(hit.index);
            if (hit.index == 0)
                engine.setMidiFocus(!engine.midiFocus());
            else if (hit.index == 1)
                engine.setPopupMode((engine.popupMode() + 1) % 3);
        } else if (page == int(Page::Mach)) {
            if (hit.index >= 0 && hit.index < Engine::kMachineCount) {
                engine.setMachine(engine.track(), Machine(hit.index));
                for (int p = 0; p < kLockParams; ++p)
                    processor_.notifyUiParamChanged(engine.track(), p);
            }
        } else if (page == int(Page::Mix)) {
            engine.setTrack(hit.index);
        } else {
            if (mich::pageHasGrid(page) && engine.gridView() &&
                engine.pageSlotParam(hit.index) < 0)
                return;
            engine.setRow(hit.index);
        }
    }
    repaint();
}

void MichanismaAudioEditor::handleStep(int index, bool shift) {
    auto& engine = processor_.engine();
    const int step = engine.stepPage() * 16 + index;
    engine.setSelectedStep(step);
    if (shift) {
        engine.setLockStep(engine.lockStep() == step ? -1 : step);
        return;
    }
    if (engine.page() == int(mich::Page::Trig) || engine.recording()) return;
    engine.toggleStep(engine.track(), step);
}

void MichanismaAudioEditor::chooseSample() {
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Load sample", juce::File(), "*.wav;*.aif;*.aiff");
    const auto flags = juce::FileBrowserComponent::openMode |
                       juce::FileBrowserComponent::canSelectFiles;
    fileChooser_->launchAsync(flags, [this](const juce::FileChooser& chooser) {
        const auto file = chooser.getResult();
        if (!file.existsAsFile()) return;
        juce::String error;
        if (processor_.loadSampleFile(file, error)) {
            processor_.screen().notifyStatus("SAMPLE LOADED",
                                             juce::Time::currentTimeMillis());
        } else {
            processor_.screen().notifyStatus(error.toRawUTF8(),
                                             juce::Time::currentTimeMillis());
        }
        repaint();
    });
}
