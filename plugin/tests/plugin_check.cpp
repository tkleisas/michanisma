// Headless VST3 processor check: audio, MIDI, host sync and host state.

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <cstdio>
#include <memory>

#include "../PluginProcessor.h"

namespace {

class FakePlayHead final : public juce::AudioPlayHead {
public:
    bool playing = false;
    double ppq = 0.0;
    double bpm = 120.0;

    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setIsPlaying(playing);
        p.setPpqPosition(ppq);
        p.setBpm(bpm);
        return p;
    }
};

int fail(const char* what) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    return 1;
}

float peak(const juce::AudioBuffer<float>& b) {
    float p = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch) {
        const auto* d = b.getReadPointer(ch);
        for (int i = 0; i < b.getNumSamples(); ++i)
            p = std::max(p, std::fabs(d[i]));
    }
    return p;
}

bool finite(const juce::AudioBuffer<float>& b) {
    for (int ch = 0; ch < b.getNumChannels(); ++ch) {
        const auto* d = b.getReadPointer(ch);
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (!std::isfinite(d[i])) return false;
    }
    return true;
}

}  // namespace

int main() {
    auto processor = std::make_unique<MichanismaAudioProcessor>();
    if (int(processor->getParameters().size()) != 8 * 4 + 5)
        return fail("parameter count");
    if (!processor->hasEditor()) return fail("no editor");
    if (!processor->acceptsMidi()) return fail("no MIDI input");

    processor->setRateAndBufferSizeDetails(48000.0, 512);
    processor->prepareToPlay(48000.0, 512);

    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
    processor->processBlock(buffer, midi);
    if (!finite(buffer)) return fail("non-finite output");
    if (peak(buffer) < 0.0001f)
        return fail("MIDI note produced silence");

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    buffer.clear();
    processor->processBlock(buffer, midi);
    if (!finite(buffer)) return fail("non-finite output after note off");

    FakePlayHead playHead;
    processor->setPlayHead(&playHead);
    playHead.playing = true;
    playHead.ppq = 1.0;
    buffer.clear();
    processor->processBlock(buffer, midi);
    if (processor->engine().playhead() != 4)
        return fail("host PPQ did not sync to step 4");

    playHead.ppq = 8.0;
    buffer.clear();
    processor->processBlock(buffer, midi);
    if (processor->engine().playhead() != 0)
        return fail("host bar seek did not wrap to step 0");
    playHead.playing = false;
    buffer.clear();
    processor->processBlock(buffer, midi);
    if (processor->engine().playing())
        return fail("host stop did not stop the sequencer");

    processor->setPlayHead(nullptr);
    if (auto* p0 = processor->getParameters()[0]) {
        p0->setValueNotifyingHost(0.77f);
        if (std::fabs(processor->engine().param(0, mich::pid::Level) - 0.77f) >
            0.002f)
            return fail("host parameter did not reach the engine");
    }
    processor->engine().setParamBase(0, mich::pid::Cut, 0.321f);
    processor->engine().setTrack(4);
    processor->engine().setPage(9);
    processor->engine().setGridView(false);
    juce::MemoryBlock state;
    processor->getStateInformation(state);
    if (state.getSize() == 0) return fail("empty host state");
    std::printf("host state size: %zu\n", state.getSize());
    if (state.getSize() > 100000)
        return fail("host state is too large; gzip may be missing");
    const auto* stateBytes = static_cast<const uint8_t*>(state.getData());
    if (state.getSize() < 2 || stateBytes[0] != 0x1f || stateBytes[1] != 0x8b)
        return fail("host state is not gzip-framed");

    auto restored = std::make_unique<MichanismaAudioProcessor>();
    restored->setRateAndBufferSizeDetails(48000.0, 512);
    restored->prepareToPlay(48000.0, 512);
    restored->setStateInformation(state.getData(), int(state.getSize()));
    std::printf("restored cut: %.4f\n",
                double(restored->engine().param(0, mich::pid::Cut)));
    if (std::fabs(restored->engine().param(0, mich::pid::Cut) - 0.321f) >
        0.002f)
        return fail("host state did not restore parameters");
    if (restored->engine().track() != 4 || restored->engine().page() != 9 ||
        restored->engine().gridView())
        return fail("host state did not restore UI position");

    auto stepRec = std::make_unique<MichanismaAudioProcessor>();
    stepRec->setRateAndBufferSizeDetails(48000.0, 512);
    stepRec->prepareToPlay(48000.0, 512);
    stepRec->engine().setPatternLength(4);
    stepRec->engine().setRecording(true);
    stepRec->engine().setSelectedStep(1);
    juce::MidiBuffer stepMidi;
    stepMidi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)99), 0);
    buffer.clear();
    stepRec->processBlock(buffer, stepMidi);
    if (stepRec->engine().stepNote(0, 1) != 60 ||
        !stepRec->engine().stepActive(0, 1))
        return fail("VST3 step note was not recorded");
    stepMidi.clear();
    stepMidi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    buffer.clear();
    stepRec->processBlock(buffer, stepMidi);
    if (stepRec->engine().selectedStep() != 2)
        return fail("VST3 step recording did not advance");

    std::printf("OK: VST3 processor audio, MIDI, step record, host sync and state\n");
    return 0;
}
