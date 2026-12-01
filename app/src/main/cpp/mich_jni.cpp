// JNI surface. Deliberately small: create/destroy, transport, jog,
// touch, and a framebuffer blit. All musical and UI logic stays in core.

#include <android/bitmap.h>
#include <jni.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "AudioOut.h"
#include "mich/engine.hpp"
#include "mich/io/audio_file.hpp"
#include "mich/ui/canvas.hpp"
#include "mich/ui/screen.hpp"

namespace {

struct NativeState {
    mich::Engine engine;
    mich::ui::Screen screen;
    mich::ui::Canvas canvas;
    mich::AudioOut audio;
    std::string projectPath;
    bool started = false;
};

uint64_t nowMs() {
    using namespace std::chrono;
    return uint64_t(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
            .count());
}

NativeState* state(jlong h) { return reinterpret_cast<NativeState*>(h); }

void notifyCurrent(NativeState* s) {
    const int page = s->engine.page();
    if (page == int(mich::Page::Mix) || page == int(mich::Page::Set) ||
        page == int(mich::Page::Ui) || page >= int(mich::Page::Spare5))
        return;
    int p = page * mich::kRows + s->engine.row();
    if (s->engine.gridView() && mich::pageHasGrid(page))
        p = s->engine.pageSlotParam(s->engine.row());
    if (p < 0) return;
    if (page == int(mich::Page::Mstr) && p >= mich::kMstrBase + 3) return;
    s->screen.notifyEdit(p, nowMs());
}

}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_tkleisas_michanisma_Native_nativeCreate(JNIEnv*, jobject) {
    auto* s = new NativeState();
    s->engine.prepare(48000.0);
    return reinterpret_cast<jlong>(s);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeDestroy(JNIEnv*, jobject, jlong h) {
    if (!h) return;
    auto* s = state(h);
    s->audio.stop();
    delete s;
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeStart(JNIEnv*, jobject, jlong h) {
    auto* s = state(h);
    if (!s || s->started) return;
    const auto r = s->audio.start(&s->engine);
    s->started = (r == oboe::Result::OK);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeStop(JNIEnv*, jobject, jlong h) {
    auto* s = state(h);
    if (!s) return;
    s->audio.stop();
    s->started = false;
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeDraw(JNIEnv* env, jobject, jlong h,
                                               jobject bitmap) {
    auto* s = state(h);
    if (!s || !bitmap) return;

    AndroidBitmapInfo info;
    if (AndroidBitmap_getInfo(env, bitmap, &info) != 0) return;
    if (info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        info.width != mich::ui::kWidth || info.height != mich::ui::kHeight)
        return;

    s->screen.draw(s->canvas, s->engine, nowMs());

    void* pixels = nullptr;
    if (AndroidBitmap_lockPixels(env, bitmap, &pixels) != 0) return;
    s->canvas.copyToRgba8888(static_cast<uint32_t*>(pixels),
                             int(info.stride / 4), s->engine.theme());
    AndroidBitmap_unlockPixels(env, bitmap);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeJog(JNIEnv*, jobject, jlong h,
                                              jint detents, jfloat speed,
                                              jboolean fine) {
    auto* s = state(h);
    if (!s || detents == 0) return;
    s->engine.jog(detents, fine == JNI_TRUE, speed);
    notifyCurrent(s);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeCycleParam(JNIEnv*, jobject, jlong h,
                                                     jint delta) {
    auto* s = state(h);
    if (!s) return;
    s->engine.cycleParam(delta);
    notifyCurrent(s);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeResetParam(JNIEnv*, jobject, jlong h) {
    auto* s = state(h);
    if (!s) return;
    s->engine.resetParam();
    notifyCurrent(s);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeJogCell(JNIEnv*, jobject, jlong h,
                                                  jint slot, jint detents,
                                                  jfloat speed, jboolean fine) {
    auto* s = state(h);
    if (!s || detents == 0) return;
    if (!s->engine.gridView()) return;
    if (s->engine.pageSlotParam(slot) < 0) return;
    s->engine.jogCell(slot, detents, fine == JNI_TRUE, speed);
    notifyCurrent(s);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeResetCell(JNIEnv*, jobject, jlong h,
                                                    jint slot) {
    auto* s = state(h);
    if (!s) return;
    if (!s->engine.gridView()) return;
    if (s->engine.pageSlotParam(slot) < 0) return;
    s->engine.resetCell(slot);
    notifyCurrent(s);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetMasterVolume(JNIEnv*, jobject,
                                                          jlong h, jfloat v) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setMasterVolume(v);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeMidiNoteOn(JNIEnv*, jobject, jlong h,
                                                     jint channel, jint note,
                                                     jint velocity) {
    auto* s = state(h);
    if (!s) return;
    s->engine.midiNoteOn(channel, note, velocity);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeMidiNoteOff(JNIEnv*, jobject, jlong h,
                                                      jint channel, jint note) {
    auto* s = state(h);
    if (!s) return;
    s->engine.midiNoteOff(channel, note);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetMotion(JNIEnv*, jobject, jlong h,
                                                    jint source, jfloat value) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setMotionSource(source, value);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeMidiSetOut(JNIEnv*, jobject, jlong h,
                                                     jboolean on) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setMidiOut(on == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetTempo(JNIEnv*, jobject, jlong h,
                                                   jfloat bpm) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setTempo(bpm);
}

JNIEXPORT jint JNICALL
Java_com_tkleisas_michanisma_Native_nativeMidiDrain(JNIEnv* env, jobject,
                                                    jlong h, jintArray out) {
    auto* s = state(h);
    if (!s || !out) return 0;
    jint events[128];
    int count = 0;
    mich::Engine::MidiEvent e;
    while (count < 128 && s->engine.popMidiEvent(e)) {
        events[count++] = (jint(e.status) << 16) |
                          (jint(e.data1) << 8) | jint(e.data2);
    }
    const jsize n = std::min<jsize>(env->GetArrayLength(out), count);
    if (n > 0) env->SetIntArrayRegion(out, 0, n, events);
    return n;
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeToggleView(JNIEnv*, jobject,
                                                      jlong h) {
    auto* s = state(h);
    if (!s) return;
    s->engine.toggleView();
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeTouch(JNIEnv*, jobject, jlong h,
                                                jint x, jint y) {
    auto* s = state(h);
    if (!s) return;
    const int page = s->engine.page();
    const mich::ui::Hit hit = mich::ui::Screen::hitTest(
        x, y, s->engine.machine(s->engine.track()), page,
        s->engine.gridView());

    if (hit.type == mich::ui::Hit::Tempo) {
        s->engine.setTempoFocus(!s->engine.tempoFocus());
        return;
    }
    s->engine.setTempoFocus(false);

    if (hit.type == mich::ui::Hit::Page) {
        if (hit.index == 0 && page == 0)
            s->engine.nextSourcePage();
        else
            s->engine.setPage(hit.index);
    } else if (hit.type == mich::ui::Hit::Bank) {
        s->engine.setPage(((page / mich::kBankPages) + 1) % mich::kBankCount *
                          mich::kBankPages);
    } else if (hit.type == mich::ui::Hit::Cell) {
        if (page == int(mich::Page::Pattern)) {
            s->engine.selectPattern(hit.index);
        } else if (page == int(mich::Page::Song)) {
            s->engine.setSongSlot(hit.index, s->engine.currentPattern());
        } else if (page == int(mich::Page::Project)) {
            const int index = s->engine.projectPage() * 4 + hit.index;
            std::string error;
            if (s->engine.loadProjectAt(index, error))
                s->screen.notifyStatus("PROJECT LOADED", nowMs());
        }
    } else if (hit.type == mich::ui::Hit::Action) {
        if (hit.index == 10) {
            s->engine.toggleView();
        } else if (page == int(mich::Page::Song) && hit.index == 1) {
            s->engine.setSongMode(!s->engine.songMode());
        } else if (page == int(mich::Page::Set)) {
            if (hit.index >= 4 && hit.index <= 7)
                s->engine.requestUiAction(hit.index);
        } else if (page == int(mich::Page::Project)) {
            if (hit.index == 1) {
                s->engine.setProjectPage(s->engine.projectPage() - 1);
            } else if (hit.index == 2) {
                s->engine.setProjectPage(s->engine.projectPage() + 1);
            } else if (hit.index == 3) {
                s->engine.requestUiAction(1);
            } else if (hit.index == 4) {
                std::string error;
                if (s->engine.saveProjectCurrent(error))
                    s->screen.notifyStatus("PROJECT SAVED", nowMs());
                else
                    s->screen.notifyStatus("SAVE FAILED", nowMs());
            } else if (hit.index == 5) {
                s->engine.requestUiAction(2);
            } else if (hit.index == 6) {
                s->engine.requestUiAction(3);
            }
        }
    } else if (hit.type == mich::ui::Hit::Param) {
        if (page == int(mich::Page::Set)) {
            s->engine.setRow(hit.index);
            if (hit.index == 0)
                s->engine.setTheme((s->engine.theme() + 1) % 4);
            else if (hit.index == 1)
                s->engine.setThemeScope((s->engine.themeScope() + 1) % 2);
            return;
        }
        if (page == int(mich::Page::Ui)) {
            s->engine.setRow(hit.index);
            if (hit.index == 0)
                s->engine.setMidiFocus(!s->engine.midiFocus());
            else if (hit.index == 1)
                s->engine.setPopupMode((s->engine.popupMode() + 1) % 3);
            return;
        }
        if (page == int(mich::Page::Mach)) {
            if (hit.index >= 0 && hit.index < mich::Engine::kMachineCount)
                s->engine.setMachine(s->engine.track(),
                                     mich::Machine(hit.index));
            return;
        }
        if (page == int(mich::Page::Mix)) {
            s->engine.setTrack(hit.index);
        } else {
            if (mich::pageHasGrid(page) && s->engine.gridView() &&
                s->engine.pageSlotParam(hit.index) < 0)
                return;
            s->engine.setRow(hit.index);
        }
    }
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeToggleStep(JNIEnv*, jobject, jlong h,
                                                     jint step) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setSelectedStep(step);
    // Recording is a step-entry mode: the pads choose the target and notes
    // fill it. Turn REC off to toggle steps on and off.
    if (s->engine.page() == int(mich::Page::Trig) || s->engine.recording())
        return;
    s->engine.toggleStep(s->engine.track(), step);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetTrack(JNIEnv*, jobject, jlong h,
                                                   jint track) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setTrack(track);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetPlaying(JNIEnv*, jobject, jlong h,
                                                     jboolean playing) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setPlaying(playing);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeNoteOn(JNIEnv*, jobject, jlong h,
                                                 jint track, jint note,
                                                 jint velocity) {
    auto* s = state(h);
    if (!s) return;
    s->engine.noteOn(track, note, velocity);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeNoteOff(JNIEnv*, jobject, jlong h,
                                                  jint track, jint note) {
    auto* s = state(h);
    if (!s) return;
    s->engine.noteOff(track, note);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetRecording(JNIEnv*, jobject, jlong h,
                                                       jboolean on) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setRecording(on == JNI_TRUE);
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeLoadSample(JNIEnv* env, jobject,
                                                     jlong h, jstring path) {
    auto* s = state(h);
    if (!s || !path) return env->NewStringUTF("!no engine");

    const char* raw = env->GetStringUTFChars(path, nullptr);
    std::string p = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(path, raw);

    std::vector<float> data;
    int rate = 0;
    std::string error;
    if (!mich::loadAudioFile(p, data, rate, error))
        return env->NewStringUTF(("!" + (error.empty() ? "load failed" : error)).c_str());

    std::string name = "SAMPLE";
    try {
        const std::string file = std::filesystem::path(p).filename().string();
        if (!file.empty()) name = file;
    } catch (...) {
    }
    if (name.size() > 28) name = name.substr(0, 28);

    s->engine.loadSample(std::move(data), rate, name);
    s->engine.setSamplePath(p);
    return env->NewStringUTF(name.c_str());
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeShowStatus(JNIEnv* env, jobject,
                                                     jlong h, jstring text) {
    auto* s = state(h);
    if (!s || !text) return;
    const char* raw = env->GetStringUTFChars(text, nullptr);
    s->screen.notifyStatus(raw ? raw : "", nowMs());
    if (raw) env->ReleaseStringUTFChars(text, raw);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetLockStep(JNIEnv*, jobject, jlong h,
                                                      jint step) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setLockStep(step);
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetStepPage(JNIEnv*, jobject, jlong h,
                                                      jint page) {
    auto* s = state(h);
    if (!s) return;
    s->engine.setStepPage(page);
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeExportWav(JNIEnv* env, jobject,
                                                    jlong h, jstring path,
                                                    jboolean song) {
    auto* s = state(h);
    if (!s || !path) return env->NewStringUTF("!no engine");
    const char* raw = env->GetStringUTFChars(path, nullptr);
    std::string p = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(path, raw);
    std::string error;
    if (!s->engine.exportWav(p, song == JNI_TRUE, error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeExportOgg(JNIEnv* env, jobject,
                                                    jlong h, jstring path,
                                                    jboolean song) {
    auto* s = state(h);
    if (!s || !path) return env->NewStringUTF("!no engine");
    const char* raw = env->GetStringUTFChars(path, nullptr);
    std::string p = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(path, raw);
    std::string error;
    if (!s->engine.exportOgg(p, song == JNI_TRUE, error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeOpenProjectLibrary(
    JNIEnv* env, jobject, jlong h, jstring dir) {
    auto* s = state(h);
    if (!s || !dir) return env->NewStringUTF("!no engine");
    const char* raw = env->GetStringUTFChars(dir, nullptr);
    std::string path = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(dir, raw);
    s->engine.setProjectDirectory(path);
    std::string error;
    if (!s->engine.openLastProject(error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeRefreshProjects(JNIEnv*, jobject,
                                                          jlong h) {
    auto* s = state(h);
    if (!s) return;
    s->engine.refreshProjects();
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeNewProject(JNIEnv* env, jobject,
                                                     jlong h, jstring name) {
    auto* s = state(h);
    if (!s || !name) return env->NewStringUTF("!no engine");
    const char* raw = env->GetStringUTFChars(name, nullptr);
    std::string n = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(name, raw);
    std::string error;
    if (!s->engine.newProjectNamed(n, error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeRenameProject(JNIEnv* env, jobject,
                                                        jlong h,
                                                        jstring name) {
    auto* s = state(h);
    if (!s || !name) return env->NewStringUTF("!no engine");
    const char* raw = env->GetStringUTFChars(name, nullptr);
    std::string n = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(name, raw);
    std::string error;
    if (!s->engine.renameProject(n, error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeDeleteProject(JNIEnv* env, jobject,
                                                        jlong h) {
    auto* s = state(h);
    if (!s) return env->NewStringUTF("!no engine");
    std::string error;
    if (!s->engine.deleteCurrentProject(error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeCurrentProjectName(JNIEnv* env,
                                                             jobject,
                                                             jlong h) {
    auto* s = state(h);
    if (!s) return env->NewStringUTF("");
    return env->NewStringUTF(s->engine.projectName().c_str());
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSetProjectPath(JNIEnv* env, jobject,
                                                         jlong h, jstring path) {
    auto* s = state(h);
    if (!s || !path) return;
    const char* raw = env->GetStringUTFChars(path, nullptr);
    s->projectPath = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(path, raw);
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeSaveProject(JNIEnv* env, jobject,
                                                      jlong h) {
    auto* s = state(h);
    if (!s) return env->NewStringUTF("!no engine");
    std::string error;
    if (!s->engine.saveProjectCurrent(error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT jstring JNICALL
Java_com_tkleisas_michanisma_Native_nativeLoadProject(JNIEnv* env, jobject,
                                                      jlong h, jstring path) {
    auto* s = state(h);
    if (!s || !path) return env->NewStringUTF("!no engine");
    const char* raw = env->GetStringUTFChars(path, nullptr);
    std::string p = raw ? raw : "";
    if (raw) env->ReleaseStringUTFChars(path, raw);
    s->projectPath = p;

    std::string error;
    if (!s->engine.loadProject(p, error))
        return env->NewStringUTF(("!" + error).c_str());
    return env->NewStringUTF("");
}

JNIEXPORT void JNICALL
Java_com_tkleisas_michanisma_Native_nativeSnapshot(JNIEnv* env, jobject,
                                                   jlong h, jintArray out) {
    auto* s = state(h);
    if (!s || !out) return;
    int machines = 0;
    for (int t = 0; t < mich::Engine::kTracks; ++t)
        machines |= (int(s->engine.machine(t)) & 7) << (t * 3);
    const jint v[21] = {
        s->engine.playhead(),
        s->engine.track(),
        jint(s->engine.stepMask(s->engine.track())),
        s->engine.playing() ? 1 : 0,
        s->engine.page(),
        s->engine.row(),
        s->engine.recording() ? 1 : 0,
        machines,
        jint(s->engine.lockedSteps(s->engine.track(), s->engine.stepPage())),
        s->engine.stepPage(),
        s->engine.patternLength(),
        s->engine.gridView() ? 1 : 0,
        int(std::lround(s->engine.masterVolume() * 127.0f)),
        s->engine.selectedStep(),
        int(std::lround(s->engine.tempo() * 10.0f)),
        s->engine.theme(),
        s->engine.themeScope(),
        s->engine.projectIndex(),
        s->engine.projectCount(),
        s->engine.takeUiAction(),
        jint(s->engine.pageChordMask(s->engine.track(),
                                     s->engine.stepPage())),
    };
    env->SetIntArrayRegion(out, 0, 21, v);
}

}  // extern "C"
