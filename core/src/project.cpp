#include "mich/engine.hpp"

#include "mich/io/audio_file.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace mich {
namespace {

using json = nlohmann::json;

float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

std::string baseName(const std::string& path) {
    try {
        const std::string f = std::filesystem::path(path).filename().string();
        if (!f.empty()) return f;
    } catch (...) {
    }
    return "SAMPLE";
}

}  // namespace

bool Engine::saveProject(const std::string& path, std::string& error) {
    std::string data;
    if (!saveState(data)) {
        error = "cannot serialize project";
        return false;
    }

    std::ofstream f(path, std::ios::binary);
    if (!f) {
        error = "cannot write project";
        return false;
    }
    f.write(data.data(), std::streamsize(data.size()));
    if (!f.good()) {
        error = "project write failed";
        return false;
    }
    rememberProject(path);
    return true;
}

bool Engine::saveState(std::string& out) {
    capturePattern(m_currentPattern.load(std::memory_order_relaxed));

    json j;
    j["version"] = 10;
    j["name"] = m_projectName;
    j["tempo"] = m_tempo.load(std::memory_order_relaxed);
    j["pattern"] = m_currentPattern.load(std::memory_order_relaxed);
    j["sample"] = m_samplePath;
    j["theme"] = m_theme.load(std::memory_order_relaxed);
    j["themeScope"] = m_themeScope.load(std::memory_order_relaxed);
    j["midiFocus"] = m_midiFocus.load(std::memory_order_relaxed);
    j["popupMode"] = m_popupMode.load(std::memory_order_relaxed);

    json mods = json::array();
    for (int t = 0; t < kTracks; ++t) {
        json row = json::array();
        for (int slot = 0; slot < 4; ++slot) {
            json m = json::array();
            m.push_back(int(m_modSource[t][slot].load(
                std::memory_order_relaxed)));
            m.push_back(int(m_modDest[t][slot].load(
                std::memory_order_relaxed)));
            m.push_back(m_modAmount[t][slot].load(
                std::memory_order_relaxed));
            row.push_back(m);
        }
        mods.push_back(row);
    }
    j["mods"] = mods;

    json machines = json::array();
    json params = json::array();
    for (int t = 0; t < kTracks; ++t) {
        machines.push_back(int(m_machine[t].load(std::memory_order_relaxed)));
        json row = json::array();
        for (int p = 0; p < kParamCount; ++p)
            row.push_back(m_params[t][p].load(std::memory_order_relaxed));
        params.push_back(row);
    }
    j["machines"] = machines;
    j["params"] = params;

    j["globals"] = json::array();
    for (int i = 0; i < kGlobalCount; ++i)
        j["globals"].push_back(m_global[i].load(std::memory_order_relaxed));

    json patterns = json::array();
    for (int pi = 0; pi < kPatternCount; ++pi) {
        const Pattern& p = m_patterns[pi];
        json pj;
        pj["length"] = p.length;
        pj["swing"] = p.swing;

        json steps = json::array();
        json notes = json::array();
        json vels = json::array();
        json probs = json::array();
        json rats = json::array();
        json chords = json::array();
        json locks = json::array();

        for (int t = 0; t < kTracks; ++t) {
            json words = json::array();
            for (int w = 0; w < kWords; ++w) words.push_back(p.steps[t][w]);
            steps.push_back(words);

            json nr = json::array();
            json vr = json::array();
            json pr = json::array();
            json rr = json::array();
            for (int s = 0; s < kSteps; ++s) {
                nr.push_back(p.note[t][s]);
                vr.push_back(p.velocity[t][s]);
                pr.push_back(p.probability[t][s]);
                rr.push_back(p.ratchet[t][s]);
            }
            notes.push_back(nr);
            vels.push_back(vr);
            probs.push_back(pr);
            rats.push_back(rr);
            for (int step = 0; step < kSteps; ++step) {
                for (int c = 0; c < kChordNotes - 1; ++c) {
                    if (p.chordNote[t][step][c] == 0) continue;
                    json note = json::array();
                    note.push_back(t);
                    note.push_back(step);
                    note.push_back(c);
                    note.push_back(p.chordNote[t][step][c]);
                    note.push_back(p.chordVelocity[t][step][c]);
                    chords.push_back(note);
                }
            }

            for (int s = 0; s < kSteps; ++s) {
                const uint64_t mask = p.lockMask[t][s];
                for (int q = 0; q < kLockParams; ++q) {
                    if (((mask >> q) & 1u) == 0u) continue;
                    json l = json::array();
                    l.push_back(t);
                    l.push_back(s);
                    l.push_back(q);
                    l.push_back(p.lockValue[t][s][q]);
                    locks.push_back(l);
                }
            }
        }

        pj["steps"] = steps;
        pj["notes"] = notes;
        pj["vels"] = vels;
        pj["probability"] = probs;
        pj["ratchet"] = rats;
        pj["chords"] = chords;
        pj["locks"] = locks;
        patterns.push_back(pj);
    }
    j["patterns"] = patterns;

    json song;
    song["mode"] = m_songMode.load(std::memory_order_relaxed);
    json slots = json::array();
    for (int i = 0; i < kSongSlots; ++i) slots.push_back(int(m_song[i]));
    song["slots"] = slots;
    j["song"] = song;

    out = j.dump(1);
    out.push_back('\n');
    return true;
}

bool Engine::loadProject(const std::string& path, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        error = "cannot open project";
        return false;
    }
    std::string data((std::istreambuf_iterator<char>(f)),
                     std::istreambuf_iterator<char>());
    if (!loadState(data, error)) return false;
    rememberProject(path);
    return true;
}

bool Engine::loadState(const std::string& data, std::string& error) {
    json j;
    try {
        j = json::parse(data);
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
    if (!j.is_object()) {
        error = "project is not an object";
        return false;
    }

    m_projectName = j.value("name", std::string("PROJECT 01"));
    setTempo(j.value("tempo", 120.0f));
    m_tempoFocus.store(false, std::memory_order_relaxed);

    if (j.contains("machines") && j["machines"].is_array()) {
        for (int t = 0; t < kTracks && t < int(j["machines"].size()); ++t) {
            const int mi = j["machines"][t].get<int>();
            setMachine(t, Machine(std::clamp(mi, 0, kMachineCount - 1)));
        }
    }
    const int version = j.value("version", 1);
    for (int t = 0; t < kTracks; ++t)
        for (int p = kMfxBase; p < kMfxBase + 6; ++p)
            m_params[t][p].store(paramInfo(machine(t), p).def,
                                 std::memory_order_relaxed);
    if (j.contains("params") && j["params"].is_array()) {
        for (int t = 0; t < kTracks && t < int(j["params"].size()); ++t) {
            const auto& row = j["params"][t];
            if (!row.is_array()) continue;
            for (int p = 0; p < kParamCount && p < int(row.size()); ++p)
                m_params[t][p].store(clamp01(row[p].get<float>()),
                                     std::memory_order_relaxed);
        }
    }
    if (version < 3) {
        // Version 2 used parameter 30 for the machine enum and left 31–53
        // unused. Restore the new machine-extra defaults instead.
        for (int t = 0; t < kTracks; ++t)
            for (int p = 30; p < 54; ++p)
                m_params[t][p].store(paramInfo(machine(t), p).def,
                                     std::memory_order_relaxed);
    }
    for (int i = 0; i < kGlobalCount; ++i)
        m_global[i].store(paramInfo(Machine::Boreas, kGlobalBase + i).def,
                          std::memory_order_relaxed);
    if (j.contains("globals") && j["globals"].is_array()) {
        for (int i = 0; i < kGlobalCount && i < int(j["globals"].size()); ++i)
            m_global[i].store(clamp01(j["globals"][i].get<float>()),
                              std::memory_order_relaxed);
    } else if (j.contains("master") && j["master"].is_array()) {
        // Version 1 had six master values: delay time/feedback/return and
        // reverb size/damp/return. Keep those settings on the new pages.
        const auto& old = j["master"];
        auto get = [&](int i) {
            return i < int(old.size()) ? clamp01(old[i].get<float>()) : 0.0f;
        };
        m_global[kDlyBase - kGlobalBase + 1].store(get(0),
                                                   std::memory_order_relaxed);
        m_global[kDlyBase - kGlobalBase + 2].store(get(1),
                                                   std::memory_order_relaxed);
        m_global[kDlyBase - kGlobalBase + 5].store(get(2),
                                                   std::memory_order_relaxed);
        m_global[1].store(get(3), std::memory_order_relaxed);
        m_global[3].store(get(4), std::memory_order_relaxed);
        m_global[5].store(get(5), std::memory_order_relaxed);
    }

    for (int pi = 0; pi < kPatternCount; ++pi) m_patterns[pi] = Pattern{};
    if (j.contains("patterns") && j["patterns"].is_array()) {
        const int n = std::min<int>(kPatternCount, int(j["patterns"].size()));
        for (int pi = 0; pi < n; ++pi) {
            const auto& pj = j["patterns"][pi];
            if (!pj.is_object()) continue;
            Pattern& p = m_patterns[pi];
            p.length = std::clamp(pj.value("length", 16), 1, kSteps);
            p.swing = std::clamp(pj.value("swing", 0.5f), 0.5f, 0.75f);
            for (int t = 0; t < kTracks; ++t) {
                for (int s = 0; s < kSteps; ++s) {
                    p.probability[t][s] = 100;
                    p.ratchet[t][s] = 1;
                }
            }

            if (pj.contains("steps") && pj["steps"].is_array()) {
                for (int t = 0; t < kTracks && t < int(pj["steps"].size()); ++t) {
                    const auto& words = pj["steps"][t];
                    if (!words.is_array()) continue;
                    for (int w = 0; w < kWords && w < int(words.size()); ++w)
                        p.steps[t][w] = words[w].get<uint32_t>();
                }
            }
            if (pj.contains("notes") && pj["notes"].is_array()) {
                for (int t = 0; t < kTracks && t < int(pj["notes"].size()); ++t) {
                    const auto& row = pj["notes"][t];
                    if (!row.is_array()) continue;
                    for (int s = 0; s < kSteps && s < int(row.size()); ++s)
                        p.note[t][s] = row[s].get<uint8_t>();
                }
            }
            if (pj.contains("vels") && pj["vels"].is_array()) {
                for (int t = 0; t < kTracks && t < int(pj["vels"].size()); ++t) {
                    const auto& row = pj["vels"][t];
                    if (!row.is_array()) continue;
                    for (int s = 0; s < kSteps && s < int(row.size()); ++s)
                        p.velocity[t][s] = row[s].get<uint8_t>();
                }
            }
            if (pj.contains("probability") &&
                pj["probability"].is_array()) {
                for (int t = 0;
                     t < kTracks && t < int(pj["probability"].size()); ++t) {
                    const auto& row = pj["probability"][t];
                    if (!row.is_array()) continue;
                    for (int s = 0; s < kSteps && s < int(row.size()); ++s)
                        p.probability[t][s] = uint8_t(std::clamp(
                            row[s].get<int>(), 0, 100));
                }
            }
            if (pj.contains("ratchet") && pj["ratchet"].is_array()) {
                for (int t = 0;
                     t < kTracks && t < int(pj["ratchet"].size()); ++t) {
                    const auto& row = pj["ratchet"][t];
                    if (!row.is_array()) continue;
                    for (int s = 0; s < kSteps && s < int(row.size()); ++s)
                        p.ratchet[t][s] = uint8_t(std::clamp(
                            row[s].get<int>(), 1, 8));
                }
            }
            if (pj.contains("chords") && pj["chords"].is_array()) {
                for (const auto& c : pj["chords"]) {
                    if (!c.is_array() || c.size() != 5) continue;
                    const int t = c[0].get<int>();
                    const int step = c[1].get<int>();
                    const int slot = c[2].get<int>();
                    if (t < 0 || t >= kTracks || step < 0 || step >= kSteps ||
                        slot < 0 || slot >= kChordNotes - 1)
                        continue;
                    p.chordNote[t][step][slot] =
                        uint8_t(std::clamp(c[3].get<int>(), 0, 128));
                    p.chordVelocity[t][step][slot] =
                        uint8_t(std::clamp(c[4].get<int>(), 0, 127));
                }
            }
            if (pj.contains("locks") && pj["locks"].is_array()) {
                for (const auto& l : pj["locks"]) {
                    if (!l.is_array() || l.size() != 4) continue;
                    const int t = l[0].get<int>();
                    const int s = l[1].get<int>();
                    const int q = l[2].get<int>();
                    if (t < 0 || t >= kTracks || s < 0 || s >= kSteps ||
                        q < 0 || q >= kLockParams)
                        continue;
                    p.lockMask[t][s] |= (uint64_t(1) << q);
                    p.lockValue[t][s][q] = l[3].get<float>();
                }
            }
        }
    }

    m_songMode.store(false, std::memory_order_relaxed);
    if (j.contains("song") && j["song"].is_object()) {
        const auto& sj = j["song"];
        if (sj.contains("slots") && sj["slots"].is_array()) {
            for (int i = 0; i < kSongSlots && i < int(sj["slots"].size()); ++i)
                m_song[i] = uint8_t(std::clamp(sj["slots"][i].get<int>(),
                                               0, kPatternCount - 1));
        }
        m_songMode.store(sj.value("mode", false), std::memory_order_relaxed);
    }
    m_songPos.store(0, std::memory_order_relaxed);

    const int current =
        std::clamp(j.value("pattern", 0), 0, kPatternCount - 1);
    m_currentPattern.store(current, std::memory_order_relaxed);
    m_pendingPattern.store(current, std::memory_order_relaxed);
    m_patternLoad.store(true, std::memory_order_release);
    m_step = -1;
    m_samplesToStep = 0;
    m_stepPage.store(0, std::memory_order_relaxed);

    resetFx();
    resetSends();
    m_samplePath = j.value("sample", std::string(""));
    if (!m_samplePath.empty()) {
        std::vector<float> data;
        int rate = 0;
        std::string err;
        if (loadAudioFile(m_samplePath, data, rate, err))
            loadSample(std::move(data), rate, baseName(m_samplePath));
        else
            m_samplePath.clear();
    }
    if (m_samplePath.empty()) {
        const int next = 1 - m_activeSample.load(std::memory_order_relaxed);
        buildSample(next);
        m_activeSample.store(next, std::memory_order_relaxed);
        m_sampleChanged.store(true, std::memory_order_relaxed);
    }

    m_theme.store(std::clamp(j.value("theme", 0), 0, 3),
                  std::memory_order_relaxed);
    m_themeScope.store(std::clamp(j.value("themeScope", 0), 0, 1),
                       std::memory_order_relaxed);
    m_midiFocus.store(j.value("midiFocus", true),
                      std::memory_order_relaxed);
    m_popupMode.store(std::clamp(j.value("popupMode", 0), 0, 2),
                      std::memory_order_relaxed);
    for (int t = 0; t < kTracks; ++t)
        for (int slot = 0; slot < 4; ++slot)
            setModSlot(t, slot, 0, 0, 0.5f);
    if (j.contains("mods") && j["mods"].is_array()) {
        for (int t = 0; t < kTracks && t < int(j["mods"].size()); ++t) {
            const auto& row = j["mods"][t];
            if (!row.is_array()) continue;
            for (int slot = 0; slot < 4 && slot < int(row.size()); ++slot) {
                const auto& m = row[slot];
                if (!m.is_array() || m.size() < 3) continue;
                setModSlot(t, slot, m[0].get<int>(), m[1].get<int>(),
                           m[2].get<float>());
            }
        }
    }
    setPage(0);
    m_row.store(0, std::memory_order_relaxed);
    m_lockStep.store(-1, std::memory_order_relaxed);
    m_recording.store(false, std::memory_order_relaxed);
    m_recordHeld.store(0, std::memory_order_relaxed);
    return true;
}

void Engine::newProject() {
    m_projectName = "PROJECT 01";
    m_projectPath.clear();
    setTempo(120.0f);
    m_tempoFocus.store(false, std::memory_order_relaxed);

    for (int t = 0; t < kTracks; ++t) {
        const Machine m = t == kTracks - 1 ? Machine::Sampler : Machine::Boreas;
        setMachine(t, m);
        for (int p = 0; p < 30; ++p)
            m_params[t][p].store(paramInfo(m, p).def,
                                 std::memory_order_relaxed);
        for (int p = 54; p < 66; ++p)
            m_params[t][p].store(paramInfo(m, p).def,
                                 std::memory_order_relaxed);
        for (int p = kMfxBase; p < kMfxBase + 6; ++p)
            m_params[t][p].store(paramInfo(m, p).def,
                                 std::memory_order_relaxed);
        for (int w = 0; w < kWords; ++w)
            m_steps[t][w].store(0, std::memory_order_relaxed);
        m_steps[t][0].store(defaultMask(t), std::memory_order_relaxed);
        for (int s = 0; s < kSteps; ++s) {
            m_stepNote[t][s].store(0, std::memory_order_relaxed);
            m_stepVel[t][s].store(0, std::memory_order_relaxed);
            m_lockMask[t][s].store(0, std::memory_order_relaxed);
            for (int q = 0; q < kLockParams; ++q)
                m_lockValue[t][s][q].store(0.0f, std::memory_order_relaxed);
        }
    }

    const float cut[kTracks] = {0.44f, 0.55f, 0.60f, 0.64f, 0.52f, 0.47f,
                                0.58f, 0.72f};
    for (int t = 0; t < kTracks; ++t)
        m_params[t][pid::Cut].store(cut[t], std::memory_order_relaxed);

    for (int pi = 0; pi < kPatternCount; ++pi) {
        m_patterns[pi] = Pattern{};
        m_patterns[pi].length = 16;
        for (int t = 0; t < kTracks; ++t) {
            m_patterns[pi].steps[t][0] = defaultMask(t);
            for (int s = 0; s < kSteps; ++s) {
                m_patterns[pi].probability[t][s] = 100;
                m_patterns[pi].ratchet[t][s] = 1;
            }
        }
    }

    for (int i = 0; i < kSongSlots; ++i) m_song[i] = uint8_t(i);
    m_songMode.store(false, std::memory_order_relaxed);
    m_songPos.store(0, std::memory_order_relaxed);
    m_currentPattern.store(0, std::memory_order_relaxed);
    m_pendingPattern.store(0, std::memory_order_relaxed);
    m_patternLoad.store(true, std::memory_order_relaxed);
    m_patternLength.store(16, std::memory_order_relaxed);
    m_swing.store(0.5f, std::memory_order_relaxed);
    m_stepPage.store(0, std::memory_order_relaxed);
    m_selectedStep.store(0, std::memory_order_relaxed);
    m_step = -1;
    m_samplesToStep = 0;

    m_samplePath.clear();
    const int next = 1 - m_activeSample.load(std::memory_order_relaxed);
    buildSample(next);
    m_activeSample.store(next, std::memory_order_relaxed);
    m_sampleChanged.store(true, std::memory_order_relaxed);

    for (int i = 0; i < kGlobalCount; ++i)
        m_global[i].store(paramInfo(Machine::Boreas, kGlobalBase + i).def,
                          std::memory_order_relaxed);
    resetFx();
    resetSends();
    m_recording.store(false, std::memory_order_relaxed);
    m_recordHeld.store(0, std::memory_order_relaxed);
    m_lockStep.store(-1, std::memory_order_relaxed);
    m_modSlot.store(0, std::memory_order_relaxed);
    for (int t = 0; t < kTracks; ++t)
        for (int slot = 0; slot < 4; ++slot)
            setModSlot(t, slot, 0, 0, 0.5f);
    setPage(0);
    m_row.store(0, std::memory_order_relaxed);
}

}  // namespace mich
