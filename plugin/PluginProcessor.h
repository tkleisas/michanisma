#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "mich/engine.hpp"
#include "mich/ui/screen.hpp"

class MichanismaAudioProcessor final : public juce::AudioProcessor {
public:
    MichanismaAudioProcessor();
    ~MichanismaAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& buffer,
                      juce::MidiBuffer& midi) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Michanisma"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    mich::Engine& engine() noexcept { return engine_; }
    const mich::Engine& engine() const noexcept { return engine_; }
    mich::ui::Screen& screen() noexcept { return screen_; }

    // ---- editor callbacks (message thread) ------------------------------
    juce::AudioProcessorParameter* parameterFor(int track, int param) const;
    void beginUiGesture(int track, int param);
    void endUiGesture(int track, int param);
    void notifyUiParamChanged(int track, int param);
    bool loadSampleFile(const juce::File& file, juce::String& error);
    void toggleTransport();
    bool hostTransportSeen() const {
        return hostSeen_.load(std::memory_order_relaxed);
    }
    bool hostPlaying() const {
        return hostPlaying_.load(std::memory_order_relaxed);
    }
    bool freeRun() const { return freeRun_.load(std::memory_order_relaxed); }

private:
    class EngineParameter;

    void createParameters();
    void applyHostTransport(int numSamples);
    void handleMidi(const juce::MidiBuffer& midi);

    mich::Engine engine_;
    mich::ui::Screen screen_;

    // Keep the host-facing surface compact: four macros per track plus five
    // global macros. Deep editing stays in the shared LCD/editor.
    std::array<std::array<juce::AudioProcessorParameter*, 4>, 8>
        trackParams_{};
    std::array<juce::AudioProcessorParameter*, 5> globalParams_{};

    std::vector<float> interleaved_;
    int scratchFrames_ = 0;

    std::atomic<bool> hostSeen_{false};
    std::atomic<bool> hostPlaying_{false};
    std::atomic<bool> freeRun_{false};
    bool hostWasPlaying_ = false;
    double lastHostPpq_ = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MichanismaAudioProcessor)
};
