package com.tkleisas.michanisma

import android.graphics.Bitmap

/**
 * Thin bridge to the shared C++ core. No musical logic lives here —
 * this object only forwards gestures and blits the 128x64 framebuffer.
 */
class Native : AutoCloseable {
    private var handle: Long = nativeCreate()

    fun start() = nativeStart(handle)
    fun stop() = nativeStop(handle)

    fun draw(bitmap: Bitmap) = nativeDraw(handle, bitmap)
    fun jog(detents: Int, speed: Float, fine: Boolean) =
        nativeJog(handle, detents, speed, fine)
    fun jogCell(slot: Int, detents: Int, speed: Float, fine: Boolean) =
        nativeJogCell(handle, slot, detents, speed, fine)
    fun resetCell(slot: Int) = nativeResetCell(handle, slot)
    fun toggleView() = nativeToggleView(handle)
    fun setMasterVolume(volume: Float) = nativeSetMasterVolume(handle, volume)

    fun cycleParam(delta: Int) = nativeCycleParam(handle, delta)
    fun resetParam() = nativeResetParam(handle)
    fun touch(x: Int, y: Int) = nativeTouch(handle, x, y)
    fun toggleStep(step: Int) = nativeToggleStep(handle, step)
    fun setTrack(track: Int) = nativeSetTrack(handle, track)
    fun setPlaying(playing: Boolean) = nativeSetPlaying(handle, playing)
    fun setRecording(on: Boolean) = nativeSetRecording(handle, on)
    fun setLockStep(step: Int) = nativeSetLockStep(handle, step)
    fun setStepPage(page: Int) = nativeSetStepPage(handle, page)
    fun exportWav(path: String, song: Boolean): String =
        nativeExportWav(handle, path, song)
    fun exportOgg(path: String, song: Boolean): String =
        nativeExportOgg(handle, path, song)
    fun openProjectLibrary(dir: String): String = nativeOpenProjectLibrary(handle, dir)
    fun refreshProjects() = nativeRefreshProjects(handle)
    fun newProject(name: String): String = nativeNewProject(handle, name)
    fun renameProject(name: String): String = nativeRenameProject(handle, name)
    fun deleteProject(): String = nativeDeleteProject(handle)
    fun currentProjectName(): String = nativeCurrentProjectName(handle)
    fun setProjectPath(path: String) = nativeSetProjectPath(handle, path)
    fun saveProject(): String = nativeSaveProject(handle)
    fun loadProject(path: String): String = nativeLoadProject(handle, path)

    fun loadSample(path: String): String = nativeLoadSample(handle, path)
    fun showStatus(text: String) = nativeShowStatus(handle, text)

    fun noteOn(track: Int, note: Int, velocity: Int) =
        nativeNoteOn(handle, track, note, velocity)

    fun noteOff(track: Int, note: Int) = nativeNoteOff(handle, track, note)

    fun snapshot(out: IntArray) = nativeSnapshot(handle, out)

    fun setMotion(source: Int, value: Float) = nativeSetMotion(handle, source, value)

    fun midiNoteOn(channel: Int, note: Int, velocity: Int) =
        nativeMidiNoteOn(handle, channel, note, velocity)
    fun midiNoteOff(channel: Int, note: Int) = nativeMidiNoteOff(handle, channel, note)
    fun setMidiOut(on: Boolean) = nativeMidiSetOut(handle, on)
    fun setTempo(bpm: Float) = nativeSetTempo(handle, bpm)
    fun midiDrain(out: IntArray): Int = nativeMidiDrain(handle, out)

    override fun close() {
        if (handle != 0L) {
            nativeDestroy(handle)
            handle = 0L
        }
    }

    private external fun nativeCreate(): Long
    private external fun nativeDestroy(handle: Long)
    private external fun nativeStart(handle: Long)
    private external fun nativeStop(handle: Long)
    private external fun nativeDraw(handle: Long, bitmap: Bitmap)
    private external fun nativeJog(handle: Long, detents: Int, speed: Float, fine: Boolean)
    private external fun nativeJogCell(handle: Long, slot: Int, detents: Int, speed: Float, fine: Boolean)
    private external fun nativeResetCell(handle: Long, slot: Int)
    private external fun nativeToggleView(handle: Long)
    private external fun nativeSetMasterVolume(handle: Long, volume: Float)
    private external fun nativeCycleParam(handle: Long, delta: Int)
    private external fun nativeResetParam(handle: Long)
    private external fun nativeTouch(handle: Long, x: Int, y: Int)
    private external fun nativeToggleStep(handle: Long, step: Int)
    private external fun nativeSetTrack(handle: Long, track: Int)
    private external fun nativeSetPlaying(handle: Long, playing: Boolean)
    private external fun nativeSetRecording(handle: Long, on: Boolean)
    private external fun nativeSetLockStep(handle: Long, step: Int)
    private external fun nativeSetStepPage(handle: Long, page: Int)
    private external fun nativeExportWav(handle: Long, path: String, song: Boolean): String
    private external fun nativeExportOgg(handle: Long, path: String, song: Boolean): String
    private external fun nativeOpenProjectLibrary(handle: Long, dir: String): String
    private external fun nativeRefreshProjects(handle: Long)
    private external fun nativeNewProject(handle: Long, name: String): String
    private external fun nativeRenameProject(handle: Long, name: String): String
    private external fun nativeDeleteProject(handle: Long): String
    private external fun nativeCurrentProjectName(handle: Long): String
    private external fun nativeSetProjectPath(handle: Long, path: String)
    private external fun nativeSaveProject(handle: Long): String
    private external fun nativeLoadProject(handle: Long, path: String): String
    private external fun nativeLoadSample(handle: Long, path: String): String
    private external fun nativeShowStatus(handle: Long, text: String)
    private external fun nativeNoteOn(handle: Long, track: Int, note: Int, velocity: Int)
    private external fun nativeNoteOff(handle: Long, track: Int, note: Int)
    private external fun nativeSnapshot(handle: Long, out: IntArray)
    private external fun nativeSetMotion(handle: Long, source: Int, value: Float)
    private external fun nativeMidiNoteOn(handle: Long, channel: Int, note: Int, velocity: Int)
    private external fun nativeMidiNoteOff(handle: Long, channel: Int, note: Int)
    private external fun nativeMidiSetOut(handle: Long, on: Boolean)
    private external fun nativeSetTempo(handle: Long, bpm: Float)
    private external fun nativeMidiDrain(handle: Long, out: IntArray): Int

    companion object {
        init {
            System.loadLibrary("michanisma")
        }
    }
}
