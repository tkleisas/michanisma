#pragma once

// Michanisma engine.
//
// Six machines, eight monophonic tracks, sixteen patterns of 1..128
// steps, a sixteen-slot song and a project file. Pure C++: no JUCE, no
// Oboe, no JNI.
//
//   BOREAS  wavetable/PD + 2-op FM + noise + ring -> 24 dB SVF -> lo-fi
//   SAMPLER one-shot with start/end/loop, pitched, reversible
//   DRUM    kick / snare / hat / tom / clap / metal
//   GRANULAR eight-grain cloud over the loaded sample
//   PHYSICAL Karplus-Strong string
//   FM4     four-operator FM with per-operator envelopes
//
// Sound parameters and machine assignments are project-level (one kit).
// Patterns hold length, steps, notes, velocities and p-locks. The 16 step
// pads are a window into the current page of up to 128 steps.

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "mich/dsp/delay.hpp"
#include "mich/dsp/reverb.hpp"

namespace mich {

enum class Machine : int { Boreas = 0, Sampler, Drum, Granular, Physical, Fm4 };

enum class Page : int {
    Src = 0, Flt, Amp, Lfo, Lofi, Mach,
    Pattern, Song, Project, Fx, Send, Mix,
    Rev, Dly, Mstr, Trig, Set, Mod, MidiFx, Ui,
    Spare5, Spare6, Spare7, Spare8,
    Count
};
inline constexpr int kPageCount = int(Page::Count);   // 24
inline constexpr int kBankCount = 4;                  // A sound, B state, C space, D MIDI FX
inline constexpr int kBankPages = 6;                  // pages per footer bank
inline constexpr int kRows = 6;
inline constexpr int kParamCount = kPageCount * kRows;  // 108
inline constexpr int kLockParams = 54;                  // sound + machine params
inline constexpr int kTrigBase = int(Page::Trig) * kRows;  // 90
inline constexpr int kModBase = int(Page::Mod) * kRows;    // 102
inline constexpr int kMfxBase = int(Page::MidiFx) * kRows; // 108

// Global effects block: 0..5 reverb, 6..11 delay, 12..17 master.
inline constexpr int kRevBase = int(Page::Rev) * kRows;    // 72
inline constexpr int kDlyBase = int(Page::Dly) * kRows;    // 78
inline constexpr int kMstrBase = int(Page::Mstr) * kRows;  // 84
inline constexpr int kGlobalBase = kRevBase;               // 72
inline constexpr int kGlobalCount = 18;
inline constexpr int kGlobalEnd = kGlobalBase + kGlobalCount;  // 90

// Pages that use the visual 2x4 grid as their default view.
inline constexpr bool pageHasGrid(int page) {
    return page == int(Page::Src) || page == int(Page::Flt) ||
           page == int(Page::Amp) || page == int(Page::Lfo) ||
           page == int(Page::Lofi) || page == int(Page::Fx) ||
           page == int(Page::Send) || page == int(Page::Rev) ||
           page == int(Page::Dly) || page == int(Page::Mstr) ||
           page == int(Page::Trig) || page == int(Page::Mod) ||
           page == int(Page::MidiFx);
}

// BOREAS page 0. FLT/AMP/LFO/LOFI are shared by every machine.
namespace pid {
enum : int {
    Wave = 0, Pd, Ratio, Fm, Noise, Ring,
    Cut = 6, Res, Type, EnvAmt, KeyTrack, DriveIn,
    Atk = 12, Dec, Sus, Rel, Pan, Level,
    LfoRate = 18, LfoDepth, LfoDest, LfoWave, LfoPhase, LfoMode,
    Bits = 24, Sr, Fold, Drive, Tone, Mix,
};
}  // namespace pid

// SAMPLER page 0 (same flat indices, different meaning).
namespace spid {
enum : int { Start = 0, End, Loop, Pitch, Dir, SLevel };
}  // namespace spid

// DRUM page 0.
namespace dpid {
enum : int { Type = 0, Tune, Punch, Noise, Tone, Level };
}  // namespace dpid

// Per-step trigger page, addressed through the 2x4 grid.
namespace tpid {
enum : int { Step = kTrigBase, Prob, Ratch, Vel, Swing, Spare1 };
}  // namespace tpid

// Motion modulation page: selected slot and its routing.
namespace mpid {
enum : int { Slot = kModBase, Source, Dest, Amount, Spare0, Spare1 };
}  // namespace mpid

// Per-track MIDI FX page.
namespace mfx {
enum : int { Arp = kMfxBase, Rate, Oct, Gate, Chord, Pitch };
}  // namespace mfx

enum class Kind : uint8_t { Cont, Enum };

struct ParamInfo {
    const char* name;
    const char* longName;
    float def;
    Kind kind;
    const char* const* labels;
    int labelCount;
    float jogScale = 127.0f;
    int decimals = 0;
    float dispMin = 0.0f;
    float dispMax = 127.0f;
    bool signedDisp = false;
};

const ParamInfo& paramInfo(Machine machine, int index);
const char* pageLabel(Machine machine, int page);

inline int pageOf(int index) { return index / kRows; }

class Engine {
public:
    static constexpr int kTracks = 8;
    static constexpr int kVoices = 4;   // per track
    static constexpr int kChordNotes = 4;
    static constexpr int kSteps = 128;          // storage limit
    static constexpr int kStepsPerPage = 16;
    static constexpr int kStepPages = kSteps / kStepsPerPage;
    static constexpr int kMachineCount = 6;
    static constexpr int kPatternCount = 16;
    static constexpr int kSongSlots = 16;

    Engine();

    void prepare(double sampleRate);

    // Interleaved stereo float. Real-time safe: no allocation, no locks.
    void render(float* out, int frames, int channels);

    // ---- machines ----
    Machine machine(int track) const;
    void setMachine(int track, Machine machine);

    // ---- parameters ----
    void setParam(int track, int param, float normalized);
    // Host automation writes the base value without creating p-locks.
    void setParamBase(int track, int param, float normalized);
    float param(int track, int param) const;
    int uiValue(int track, int param) const;
    const char* uiText(int track, int param, char* buf, int n) const;

    // ---- sampler ----
    const float* sampleData(int& count) const;
    float samplePosition(int track) const;
    float grainActivity(int track) const;
    void loadSample(std::vector<float> data, int rate, std::string name);
    const std::string& sampleName() const;
    void setSamplePath(const std::string& path);
    const std::string& samplePath() const;

    // ---- live notes / recording ----
    void noteOn(int track, int note, int velocity);
    void noteOff(int track, int note);
    void setRecording(bool on);
    bool recording() const;
    int lastNote(int track) const;
    int activeVoiceCount(int track) const;
    static void formatNote(int note, char* buf, int n);
    void setStepNote(int track, int step, int note, int velocity);
    int stepNote(int track, int step) const;
    int stepVelocity(int track, int step) const;
    void setStepChord(int track, int step, const int* notes,
                      const int* velocities, int count);
    void addStepNote(int track, int step, int note, int velocity);
    int stepChordCount(int track, int step) const;
    int stepChordNote(int track, int step, int index) const;
    int stepChordVelocity(int track, int step, int index) const;
    uint16_t pageChordMask(int track, int page) const;

    // Per-step trigger controls.
    void setStepProbability(int track, int step, int percent);
    int stepProbability(int track, int step) const;
    void setStepRatchet(int track, int step, int count);
    int stepRatchet(int track, int step) const;
    void setSelectedStep(int step);
    int selectedStep() const;
    void setSwing(float amount);
    float swing() const;

    // ---- motion / modulation ----
    void setMotionSource(int source, float value);
    float motionSource(int source) const;
    void setModSlot(int track, int slot, int source, int dest, float amount);
    int modSource(int track, int slot) const;
    int modDest(int track, int slot) const;
    float modAmount(int track, int slot) const;

    // ---- p-locks ----
    void setLockStep(int step);
    int lockStep() const;
    float paramValue(int track, int step, int param) const;
    bool stepLocked(int track, int step, int param) const;
    uint16_t lockedSteps(int track, int page) const;

    // ---- sequencer ----
    void toggleStep(int track, int step);
    bool stepActive(int track, int step) const;
    uint16_t stepMask(int track) const;            // current page
    uint16_t pageMask(int track, int page) const;
    void clearTrack(int track);
    void setPatternLength(int steps);
    int patternLength() const;
    void setStepPage(int page);
    int stepPage() const;

    void setPlaying(bool playing);
    bool playing() const;
    void setTempo(float bpm);
    float tempo() const;
    // Audio-thread only: align the next step with a host PPQ position.
    void syncToHostPosition(double ppqPosition);

    // Master output level (MST LEVEL, 0..1).
    void setMasterVolume(float volume);
    float masterVolume() const;

    // ---- display theme ----
    void setTheme(int theme);
    int theme() const;
    void setThemeScope(int scope);
    int themeScope() const;

    // ---- MIDI ----
    // Sequencer notes and clock leave through a lock-free queue. The host
    // drains it on its MIDI thread; the audio thread never blocks.
    struct MidiEvent {
        uint8_t status = 0;
        uint8_t data1 = 0;
        uint8_t data2 = 0;
    };
    void setMidiOut(bool on);
    bool midiOut() const;
    bool popMidiEvent(MidiEvent& event);
    void setMidiFocus(bool on);
    bool midiFocus() const;
    void setPopupMode(int mode);
    int popupMode() const;
    void midiNoteOn(int channel, int note, int velocity);
    void midiNoteOff(int channel, int note);
    int midiInputCount() const;

    // ---- patterns / song ----
    int currentPattern() const;
    void selectPattern(int pattern);
    int songSlot(int slot) const;
    void setSongSlot(int slot, int pattern);
    void setSongMode(bool on);
    bool songMode() const;
    int songPosition() const;

    // ---- project ----
    const std::string& projectName() const;
    bool saveProject(const std::string& path, std::string& error);
    bool loadProject(const std::string& path, std::string& error);
    // Versioned project blob, used by the VST3 host state.
    bool saveState(std::string& out);
    bool loadState(const std::string& data, std::string& error);
    void newProject();

    // ---- project library ----
    void setProjectDirectory(const std::string& dir);
    const std::string& projectDirectory() const;
    void refreshProjects();
    bool openLastProject(std::string& error);
    int projectCount() const;
    const std::string& projectNameAt(int index) const;
    int projectIndex() const;
    int projectPage() const;
    void setProjectPage(int page);
    bool loadProjectAt(int index, std::string& error);
    bool saveProjectCurrent(std::string& error);
    bool newProjectNamed(const std::string& name, std::string& error);
    bool renameProject(const std::string& name, std::string& error);
    bool deleteCurrentProject(std::string& error);
    bool exportWav(const std::string& path, bool song, std::string& error);
    bool exportOgg(const std::string& path, bool song, std::string& error);
    const std::string& currentProjectPath() const;
    void requestUiAction(int action);
    int takeUiAction();

    // ---- UI state ----
    void setTrack(int track);
    int track() const;
    void setPage(int page);
    int page() const;

    // Machine source subpages (FM4 has global + one page per operator).
    static int sourcePageCount(Machine machine);
    void setSourcePage(int page);
    int sourcePage() const;
    void nextSourcePage();
    void setRow(int row);
    int row() const;
    void setTempoFocus(bool on);
    bool tempoFocus() const;
    void jog(int detents, bool fine = false, float speed = 0.0f);
    void jogCell(int slot, int detents, bool fine = false,
                 float speed = 0.0f);
    void resetCell(int slot);
    void cycleParam(int delta);
    void resetParam();
    int playhead() const;

    // Visual grid / list view. Sound pages default to the 2x4 cell grid.
    bool gridView() const;
    void setGridView(bool on);
    void toggleView();
    int pageSlotParam(int slot) const;   // 0..7 or -1
    int focusParam(int slot) const;      // 0..3 or -1

    // Live display state for graphs.
    float envLevel(int track) const;
    int envStage(int track) const;
    float lfoPhase(int track) const;

    static const char* trackNoteName(int track);

private:
    static constexpr int kEventQueue = 256;
    static constexpr int kWords = kSteps / 32;   // 4

    struct NoteEvent {
        uint8_t kind;
        uint8_t track;
        uint8_t note;
        uint8_t velocity;
    };

    struct Pattern {
        int length = 16;
        uint32_t steps[kTracks][kWords] = {};
        uint8_t note[kTracks][kSteps] = {};
        uint8_t velocity[kTracks][kSteps] = {};
        uint8_t chordNote[kTracks][kSteps][kChordNotes - 1] = {};
        uint8_t chordVelocity[kTracks][kSteps][kChordNotes - 1] = {};
        uint8_t probability[kTracks][kSteps] = {};
        uint8_t ratchet[kTracks][kSteps] = {};
        float swing = 0.5f;
        uint64_t lockMask[kTracks][kSteps] = {};
        float lockValue[kTracks][kSteps][kLockParams] = {};
    };

    static constexpr int kFxSize = 4096;
    static constexpr int kMaxFrames = 4096;

    struct Fx {
        float phase = 0.0f;
        float dl[kFxSize] = {};
        float dr[kFxSize] = {};
        int write = 0;
        float lastL = 0.0f, lastR = 0.0f;
        float toneL = 0.0f, toneR = 0.0f;
        float apL[4] = {};
        float apR[4] = {};
        float sndDL = 0.0f, sndDR = 0.0f;
        float sndVL = 0.0f, sndVR = 0.0f;
    };

    struct Voice {
        bool active = false;
        bool sampler = false;
        bool drum = false;
        bool granular = false;
        bool physical = false;
        bool fm4 = false;
        bool live = false;
        bool midiSent = false;
        int sourceNote = 60;
        int note = 60;
        float freq = 0.0f;
        float phase = 0.0f;
        float inc = 0.0f;
        float vel = 0.0f;
        float env = 0.0f;
        int envStage = 0;
        int gate = 0;
        float samplePos = 0.0f;
        float sampleInc = 1.0f;
        int drumType = 0;
        float pitchEnv = 0.0f;
        float noiseEnv = 0.0f;
        float drumZ = 0.0f;
        float ic1 = 0.0f, ic2 = 0.0f;
        float ic3 = 0.0f, ic4 = 0.0f;
        float hold = 0.0f;
        int holdCount = 0;
        int ratchetLeft = 0;
        int ratchetSpacing = 0;
        int ratchetCountdown = 0;
        int ratchetGate = 0;
        float toneZ = 0.0f;
        uint32_t rng = 0x9e3779b9u;

        // FM4: four operators with per-operator ADSR.
        float opPhase[4] = {};
        float opPrev[4] = {};
        float opEnv[4] = {};
        int opStage[4] = {};

        // Physical string.
        float stringDamp = 0.0f;
        int stringPos = 0;
        int stringLen = 0;
        float stringBuf[8192] = {};

        // Granular cloud.
        struct Grain {
            bool active = false;
            float pos = 0.0f;
            float inc = 1.0f;
            int age = 0;
            int len = 0;
            float panL = 0.707f;
            float panR = 0.707f;
        };
        Grain grains[8];
        int grainSpawn = 0;
        uint32_t grainRng = 0x2545f491u;
        float granBase = 0.0f;
        float granSide = 0.0f;
    };

    void advanceStep();
    int trigger(int track, int note, float velocity, int gateSamples, bool live);
    void startVoice(int track, Voice& v, int note, float velocity,
                    int gateSamples, bool live);
    float lfoValue(int track, int shape);
    void buildSample(int index);
    void resetFx();
    void resetSends();
    void processSends(int frames, float* out, int channels);
    static uint16_t defaultMask(int track);
    void pushEvent(const NoteEvent& e);
    void drainEvents();
    void handleEvent(const NoteEvent& e);
    float pval(int track, int param) const;

    void setParamInternal(int track, int param, float normalized,
                          bool lockable);
    void jogParam(int track, int param, int detents, bool fine, float speed);
    void capturePattern(int index);
    void loadPatternLive(int index);
    void pushMidi(uint8_t status, uint8_t data1, uint8_t data2);
    void rememberProject(const std::string& path);

    struct ArpRuntime {
        bool active = false;
        bool live = false;
        int notes[16] = {};
        int count = 0;
        int index = 0;
        int dir = 1;
        int ticksLeft = 0;
        int countdown = 0;
        int spacing = 1;
        int gate = 1;
        int voice = -1;
        int velocity = 100;
        int mode = 0;
        int octaves = 1;
        int rate = 3;
    };
    ArpRuntime m_arp[kTracks];
    uint64_t m_liveMask[kTracks][2] = {};
    int m_liveVel[kTracks] = {};
    void buildFxNotes(int track, const int* base, int count, int* out,
                      int& outCount) const;
    void buildArpNotes(int track, const int* base, int count, int* out,
                       int& outCount) const;
    void triggerLiveFx(int track, int note, int velocity);
    void armStepArp(int track, const int* base, int count, int velocity,
                    int gateSamples);
    void arpTick(int track);
    int paramEditStep() const;
    int paramDisplayStep() const;

    std::atomic<float> m_params[kTracks][kParamCount];
    std::atomic<float> m_global[kGlobalCount];
    std::atomic<uint32_t> m_steps[kTracks][kWords];
    std::atomic<int> m_machine[kTracks];
    std::atomic<bool> m_machineReset[kTracks];
    std::atomic<uint8_t> m_stepNote[kTracks][kSteps];
    std::atomic<uint8_t> m_stepVel[kTracks][kSteps];
    std::atomic<uint8_t> m_stepChordNote[kTracks][kSteps][kChordNotes - 1];
    std::atomic<uint8_t> m_stepChordVel[kTracks][kSteps][kChordNotes - 1];
    std::atomic<uint8_t> m_stepProb[kTracks][kSteps];
    std::atomic<uint8_t> m_stepRatchet[kTracks][kSteps];
    static constexpr int kMidiQueue = 4096;
    std::atomic<uint32_t> m_midiQueue[kMidiQueue];
    std::atomic<uint32_t> m_midiHead{0};
    std::atomic<uint32_t> m_midiTail{0};
    std::atomic<bool> m_midiOut{false};
    std::atomic<bool> m_midiFlush{false};
    std::atomic<bool> m_midiFocus{true};
    std::atomic<int> m_popupMode{0};
    std::atomic<uint32_t> m_midiInputCount{0};
    std::atomic<int> m_theme{0};
    std::atomic<int> m_themeScope{0};
    std::atomic<int> m_lastNote[kTracks];
    std::atomic<bool> m_recording{false};
    std::atomic<int> m_recordHeld{0};
    std::atomic<int> m_lockStep{-1};
    std::atomic<uint32_t> m_lockMask[kTracks][kSteps];
    std::atomic<float> m_lockValue[kTracks][kSteps][kLockParams];
    NoteEvent m_events[kEventQueue];
    std::atomic<uint32_t> m_evHead{0};
    std::atomic<uint32_t> m_evTail{0};
    int m_liveHeld[kTracks] = {};
    uint32_t m_lfoRng[kTracks] = {};
    std::atomic<float> m_samplePos[kTracks];
    std::atomic<float> m_grainActivity[kTracks];
    std::atomic<bool> m_playing{false};
    std::atomic<bool> m_restart{false};
    std::atomic<bool> m_allNotesOff{false};
    std::atomic<float> m_tempo{120.0f};
    std::atomic<int> m_playhead{-1};
    std::atomic<int> m_track{0};
    std::atomic<int> m_page{0};
    std::atomic<int> m_row{0};
    std::atomic<int> m_srcPage{0};
    std::atomic<int> m_selectedStep{0};
    std::atomic<float> m_swing{0.5f};
    std::atomic<int> m_modSlot{0};
    std::atomic<float> m_motion[7];
    std::atomic<uint8_t> m_modSource[kTracks][4];
    std::atomic<uint8_t> m_modDest[kTracks][4];
    std::atomic<float> m_modAmount[kTracks][4];
    std::atomic<bool> m_gridView{true};
    std::atomic<bool> m_tempoFocus{false};
    std::atomic<float> m_envLevelUi[kTracks];
    std::atomic<int> m_envStageUi[kTracks];
    std::atomic<float> m_lfoPhaseUi[kTracks];
    std::atomic<int> m_patternLength{16};
    std::atomic<int> m_stepPage{0};

    double m_sampleRate = 48000.0;
    int m_step = -1;
    int m_samplesToStep = 0;
    int m_samplesPerStep = 6000;

    struct Sample {
        std::vector<float> data;
        int rate = 48000;
        std::string name;
    };

    Pattern m_patterns[kPatternCount];
    std::atomic<int> m_currentPattern{0};
    std::atomic<int> m_pendingPattern{0};
    std::atomic<bool> m_patternLoad{false};
    uint8_t m_song[kSongSlots] = {};
    std::atomic<bool> m_songMode{false};
    std::atomic<int> m_songPos{0};

    std::string m_projectName = "PROJECT 01";
    std::string m_samplePath;

    struct ProjectEntry {
        std::string name;
        std::string path;
    };
    std::string m_projectDir;
    std::string m_projectPath;
    std::vector<ProjectEntry> m_projectEntries;
    int m_projectIndex = -1;
    int m_projectPage = 0;
    std::atomic<int> m_uiAction{0};

    float m_table[6][2048] = {};
    std::array<Sample, 2> m_samples;
    std::atomic<int> m_activeSample{0};
    std::atomic<bool> m_sampleChanged{false};
    Voice m_voices[kTracks][kVoices];
    std::atomic<int> m_activeVoicesUi[kTracks];
    Fx m_fx[kTracks];

    float m_sendDelayL[kMaxFrames] = {};
    float m_sendDelayR[kMaxFrames] = {};
    float m_sendVerbL[kMaxFrames] = {};
    float m_sendVerbR[kMaxFrames] = {};
    float m_dlyOutL[kMaxFrames] = {};
    float m_dlyOutR[kMaxFrames] = {};
    float m_revOutL[kMaxFrames] = {};
    float m_revOutR[kMaxFrames] = {};
    dsp::Reverb m_reverb;
    dsp::Delay m_delay;
    float m_limGain = 1.0f;
    float m_dcXL = 0.0f, m_dcYL = 0.0f;
    float m_dcXR = 0.0f, m_dcYR = 0.0f;

    uint32_t m_seqRng = 0x1234567u;
    float m_lfoPhase[kTracks] = {};
    float m_lfoPrevPhase[kTracks] = {};
    float m_lfoSH[kTracks] = {};
    float m_lfoSmooth[kTracks] = {};
};

}  // namespace mich
