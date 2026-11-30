#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "PluginProcessor.h"
#include "mich/ui/canvas.hpp"
#include "mich/ui/screen.hpp"

class MichanismaAudioEditor final : public juce::AudioProcessorEditor,
                                    private juce::Timer {
public:
    explicit MichanismaAudioEditor(MichanismaAudioProcessor& processor);
    ~MichanismaAudioEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e,
                        const juce::MouseWheelDetails& wheel) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    struct Layout {
        juce::Rectangle<int> display;
        juce::Rectangle<int> track[8];
        juce::Rectangle<int> play, rec, load, theme;
        juce::Rectangle<int> knob[4];
        juce::Rectangle<int> steps;
        juce::Rectangle<int> step[16];
        juce::Rectangle<int> stepPrev, stepNext;
        juce::Rectangle<int> footer;
    };

    void timerCallback() override;
    void rebuildLayout();
    void updateDisplayImage();
    void drawPanelButton(juce::Graphics& g, const juce::Rectangle<int>& r,
                         const juce::String& text, bool active,
                         juce::Colour accent, juce::Colour ink,
                         juce::Colour fill, juce::Colour line) const;
    void drawKnob(juce::Graphics& g, int slot, juce::Colour ink,
                  juce::Colour dim, juce::Colour accent,
                  juce::Colour line) const;
    void drawSteps(juce::Graphics& g, juce::Colour ink, juce::Colour dim,
                   juce::Colour accent, juce::Colour line,
                   juce::Colour fill) const;
    void handleDisplayTap(int x, int y);
    void handleDisplayJog(int x, int y, int detents, bool fine);
    void handleStep(int index, bool shift);
    void chooseSample();
    void notifyParam(int param);
    int focusParamForSlot(int slot) const;
    int hitSlot(int hitIndex) const;
    bool isParamPage(int page) const;

    juce::Point<int> logicalDisplayPoint(juce::Point<int> p) const;

    MichanismaAudioProcessor& processor_;
    juce::Image displayImage_;
    Layout layout_;

    int dragKnob_ = -1;
    int dragStartY_ = 0;
    float dragStartValue_ = 0.0f;
    int dragParam_ = -1;
    int pressX_ = 0;
    int pressY_ = 0;
    int pressParam_ = -1;
    int pressSlot_ = -1;
    bool pressOnDisplay_ = false;
    bool displayDragged_ = false;
    int lastDragStep_ = 0;
    std::unique_ptr<juce::FileChooser> fileChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MichanismaAudioEditor)
};
