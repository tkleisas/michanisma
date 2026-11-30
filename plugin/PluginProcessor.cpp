#include "PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "PluginEditor.h"
#include "mich/io/audio_file.hpp"

namespace {

juce::String trackParameterName(mich::Machine machine, int track, int param) {
    return "T" + juce::String(track + 1) + " " +
           juce::String(mich::paramInfo(machine, param).name);
}

juce::String parameterId(int track, int param) {
    return "t" + juce::String(track + 1) + "p" +
           juce::String(param).paddedLeft('0', 2);
}

}  // namespace

class MichanismaAudioProcessor::EngineParameter
    : public juce::AudioProcessorParameterWithID {
public:
    EngineParameter(MichanismaAudioProcessor& owner, int track, int param,
                    juce::String paramName, juce::String id)
        : AudioProcessorParameterWithID(juce::ParameterID{id, 1}, paramName),
          owner_(owner),
          track_(track),
          param_(param),
          info_(mich::paramInfo(owner.engine().machine(track), param)) {}

    float getValue() const override { return owner_.engine().param(track_, param_); }

    void setValue(float newValue) override {
        owner_.engine().setParamBase(track_, param_, newValue);
    }

    float getDefaultValue() const override { return info_.def; }

    juce::String getText(float value, int) const override {
        if (info_.kind == mich::Kind::Enum && info_.labels != nullptr &&
            info_.labelCount > 0) {
            const int index = std::clamp(
                int(std::lround(value * float(info_.labelCount - 1))), 0,
                info_.labelCount - 1);
            return info_.labels[index];
        }
        const float d = info_.dispMin + value * (info_.dispMax - info_.dispMin);
        char buf[32];
        if (info_.decimals == 0) {
            const int v = int(std::lround(d));
            if (info_.signedDisp)
                std::snprintf(buf, sizeof(buf), "%+d", v);
            else
                std::snprintf(buf, sizeof(buf), "%d", v);
        } else {
            std::snprintf(buf, sizeof(buf), "%.*f", info_.decimals, double(d));
        }
        return buf;
    }

    float getValueForText(const juce::String& text) const override {
        if (info_.kind == mich::Kind::Enum && info_.labels != nullptr) {
            for (int i = 0; i < info_.labelCount; ++i) {
                if (text.equalsIgnoreCase(info_.labels[i]))
                    return info_.labelCount > 1
                               ? float(i) / float(info_.labelCount - 1)
                               : 0.0f;
            }
            return getDefaultValue();
        }
        const float physical = text.getFloatValue();
        if (info_.dispMax > info_.dispMin)
            return std::clamp((physical - info_.dispMin) /
                                  (info_.dispMax - info_.dispMin),
                              0.0f, 1.0f);
        return std::clamp(physical, 0.0f, 1.0f);
    }

    int getNumSteps() const override {
        return info_.kind == mich::Kind::Enum ? info_.labelCount : 0;
    }

    bool isDiscrete() const override { return info_.kind == mich::Kind::Enum; }

private:
    MichanismaAudioProcessor& owner_;
    int track_ = 0;
    int param_ = 0;
    mich::ParamInfo info_ {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EngineParameter)
};

MichanismaAudioProcessor::MichanismaAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput(
          "Output", juce::AudioChannelSet::stereo(), true)) {
    // Four knobs are always visible; keep the graph readable while editing.
    engine_.setPopupMode(1);
    createParameters();
}

MichanismaAudioProcessor::~MichanismaAudioProcessor() = default;

void MichanismaAudioProcessor::createParameters() {
    for (int track = 0; track < mich::Engine::kTracks; ++track) {
        const auto machine = engine_.machine(track);
        for (int param = 0; param < mich::kLockParams; ++param) {
            auto* p = new EngineParameter(
                *this, track, param,
                trackParameterName(machine, track, param),
                parameterId(track, param));
            addParameter(p);
            trackParams_[size_t(track)][size_t(param)] = p;
        }
    }
    for (int i = 0; i < mich::kGlobalCount; ++i) {
        const int param = mich::kGlobalBase + i;
        const auto info = mich::paramInfo(mich::Machine::Boreas, param);
        auto* p = new EngineParameter(
            *this, 0, param, juce::String(info.name),
            "g" + juce::String(i).paddedLeft('0', 2));
        addParameter(p);
        globalParams_[size_t(i)] = p;
    }
}

void MichanismaAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    engine_.prepare(sampleRate);
    scratchFrames_ = std::max(8192, samplesPerBlock);
    interleaved_.assign(size_t(scratchFrames_) * 2 + 2, 0.0f);
    hostWasPlaying_ = false;
    lastHostPpq_ = 0.0;
    hostSeen_.store(false, std::memory_order_relaxed);
    hostPlaying_.store(false, std::memory_order_relaxed);
    freeRun_.store(false, std::memory_order_relaxed);
    engine_.setPlaying(false);
}

void MichanismaAudioProcessor::releaseResources() {
    engine_.setPlaying(false);
}

void MichanismaAudioProcessor::reset() {
    engine_.setPlaying(false);
    freeRun_.store(false, std::memory_order_relaxed);
    hostWasPlaying_ = false;
    lastHostPpq_ = 0.0;
}

bool MichanismaAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const {
    if (!layouts.getMainInputChannelSet().isDisabled()) return false;
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() ||
           out == juce::AudioChannelSet::stereo();
}

void MichanismaAudioProcessor::applyHostTransport(int numSamples) {
    auto* hostPlayHead = getPlayHead();
    if (hostPlayHead == nullptr) {
        hostSeen_.store(false, std::memory_order_relaxed);
        return;
    }
    const auto position = hostPlayHead->getPosition();
    if (!position.hasValue()) {
        hostSeen_.store(false, std::memory_order_relaxed);
        return;
    }

    hostSeen_.store(true, std::memory_order_relaxed);
    const bool playing = position->getIsPlaying();
    hostPlaying_.store(playing, std::memory_order_relaxed);
    if (playing) {
        freeRun_.store(false, std::memory_order_relaxed);
    } else if (freeRun_.load(std::memory_order_relaxed)) {
        // Standalone hosts report a stopped playhead. Let the panel preview
        // run until the host actually starts.
        hostWasPlaying_ = false;
        return;
    }

    double bpm = 120.0;
    if (const auto hostBpm = position->getBpm(); hostBpm.hasValue())
        bpm = std::clamp(*hostBpm, 30.0, 300.0);
    engine_.setTempo(float(bpm));

    const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const double expected =
        lastHostPpq_ + double(numSamples) * bpm / (60.0 * sampleRate);

    if (playing) {
        if (const auto ppq = position->getPpqPosition(); ppq.hasValue()) {
            const bool jump = !hostWasPlaying_ || !engine_.playing() ||
                              std::fabs(*ppq - expected) > 0.125;
            if (jump) {
                engine_.setPlaying(true);
                engine_.syncToHostPosition(*ppq);
            }
            lastHostPpq_ = *ppq;
        } else if (!engine_.playing()) {
            engine_.setPlaying(true);
        }
        hostWasPlaying_ = true;
    } else {
        if (hostWasPlaying_ || engine_.playing()) engine_.setPlaying(false);
        hostWasPlaying_ = false;
        if (const auto ppq = position->getPpqPosition(); ppq.hasValue())
            lastHostPpq_ = *ppq;
    }
}

void MichanismaAudioProcessor::handleMidi(const juce::MidiBuffer& midi) {
    for (const auto metadata : midi) {
        const auto message = metadata.getMessage();
        if (message.isNoteOn()) {
            engine_.midiNoteOn(message.getChannel() - 1, message.getNoteNumber(),
                              message.getVelocity());
        } else if (message.isNoteOff()) {
            engine_.midiNoteOff(message.getChannel() - 1,
                               message.getNoteNumber());
        }
    }
}

void MichanismaAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, numSamples);

    applyHostTransport(numSamples);
    handleMidi(midi);

    if (scratchFrames_ <= 0 || interleaved_.empty()) {
        buffer.clear();
        return;
    }

    int done = 0;
    while (done < numSamples) {
        const int chunk = std::min(numSamples - done, scratchFrames_);
        engine_.render(interleaved_.data(), chunk, 2);

        const int outChannels = buffer.getNumChannels();
        if (outChannels >= 2) {
            for (int i = 0; i < chunk; ++i) {
                buffer.setSample(0, done + i, interleaved_[size_t(i) * 2]);
                buffer.setSample(1, done + i,
                                 interleaved_[size_t(i) * 2 + 1]);
            }
        } else if (outChannels == 1) {
            for (int i = 0; i < chunk; ++i) {
                const float l = interleaved_[size_t(i) * 2];
                const float r = interleaved_[size_t(i) * 2 + 1];
                buffer.setSample(0, done + i, (l + r) * 0.5f);
            }
        }
        done += chunk;
    }
}

juce::AudioProcessorEditor* MichanismaAudioProcessor::createEditor() {
    return new MichanismaAudioEditor(*this);
}

juce::AudioProcessorParameter* MichanismaAudioProcessor::parameterFor(
    int track, int param) const {
    if (track < 0 || track >= mich::Engine::kTracks) return nullptr;
    if (param >= 0 && param < mich::kLockParams)
        return trackParams_[size_t(track)][size_t(param)];
    if (param >= mich::kGlobalBase &&
        param < mich::kGlobalBase + mich::kGlobalCount)
        return globalParams_[size_t(param - mich::kGlobalBase)];
    return nullptr;
}

void MichanismaAudioProcessor::beginUiGesture(int track, int param) {
    if (auto* p = parameterFor(track, param)) p->beginChangeGesture();
}

void MichanismaAudioProcessor::endUiGesture(int track, int param) {
    if (auto* p = parameterFor(track, param)) p->endChangeGesture();
}

void MichanismaAudioProcessor::notifyUiParamChanged(int track, int param) {
    if (auto* p = parameterFor(track, param))
        p->sendValueChangedMessageToListeners(engine_.param(track, param));
}

bool MichanismaAudioProcessor::loadSampleFile(const juce::File& file,
                                               juce::String& error) {
    std::vector<float> data;
    int rate = 0;
    std::string message;
    if (!mich::loadAudioFile(file.getFullPathName().toStdString(), data, rate,
                             message)) {
        error = message.empty() ? "sample load failed" : juce::String(message);
        return false;
    }
    engine_.loadSample(std::move(data), rate,
                       file.getFileName().toStdString());
    engine_.setSamplePath(file.getFullPathName().toStdString());
    return true;
}

void MichanismaAudioProcessor::toggleTransport() {
    if (engine_.playing()) {
        freeRun_.store(false, std::memory_order_relaxed);
        engine_.setPlaying(false);
    } else {
        engine_.setPlaying(true);
        freeRun_.store(true, std::memory_order_relaxed);
    }
}

void MichanismaAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    std::string state;
    if (!engine_.saveState(state)) return;

    juce::ValueTree tree("MICHANISMA_STATE");
    tree.setProperty("format", 1, nullptr);
    tree.setProperty("engine", juce::String(state), nullptr);
    tree.setProperty("track", engine_.track(), nullptr);
    tree.setProperty("page", engine_.page(), nullptr);
    tree.setProperty("row", engine_.row(), nullptr);
    tree.setProperty("grid", engine_.gridView(), nullptr);
    tree.setProperty("sourcePage", engine_.sourcePage(), nullptr);

    juce::MemoryOutputStream out(destData, false);
    tree.writeToStream(out);
}

void MichanismaAudioProcessor::setStateInformation(const void* data,
                                                    int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) return;

    juce::ValueTree tree = juce::ValueTree::readFromData(data, size_t(sizeInBytes));
    std::string state;
    int track = 0;
    int page = 0;
    int row = 0;
    bool grid = true;
    int sourcePage = 0;

    if (tree.isValid() && tree.hasProperty("engine")) {
        state = tree.getProperty("engine").toString().toStdString();
        track = int(tree.getProperty("track", 0));
        page = int(tree.getProperty("page", 0));
        row = int(tree.getProperty("row", 0));
        grid = bool(tree.getProperty("grid", true));
        sourcePage = int(tree.getProperty("sourcePage", 0));
    } else {
        state.assign(static_cast<const char*>(data), size_t(sizeInBytes));
    }

    std::string error;
    if (!engine_.loadState(state, error)) return;

    engine_.setTrack(std::clamp(track, 0, mich::Engine::kTracks - 1));
    engine_.setPage(std::clamp(page, 0, mich::kPageCount - 1));
    engine_.setSourcePage(std::max(0, sourcePage));
    engine_.setRow(std::max(0, row));
    engine_.setGridView(grid);
    engine_.setPlaying(false);
    freeRun_.store(false, std::memory_order_relaxed);
    hostWasPlaying_ = false;
    lastHostPpq_ = 0.0;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new MichanismaAudioProcessor();
}
