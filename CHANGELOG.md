# Changelog

All notable changes to Michanisma are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.3.4] - 2026-12-02

### Added

- Android: tap the header tempo readout to focus it, then turn the main jog
  to set BPM (FINE gives 0.1 BPM steps; hold resets to 120). The tempo saves
  with the project.

## [0.3.3] - 2026-12-01

### Fixed

- VST3 host compatibility: the host-facing surface is now 37 macros (four
  per track plus five globals) instead of every engine parameter, and
  JUCE's 16x130 MIDI-CC automation parameters are disabled. Hosts that
  build a widget per parameter, such as YAWN, no longer create thousands
  of controls and stall.
- VST3 state is gzip-compressed (~5 KB instead of ~574 KB), so hosts that
  transfer state over a pipe do not block on project or editor load. Raw
  and zlib-framed legacy states still load.

## [0.3.2] - 2026-11-30

### Added

- Google Play App Bundle (`.aab`) target with ABI/language/density splits.
- R8 full mode, resource shrinking and a maintained ProGuard rules file.
- 16 KB page-size support: 16 KB ELF segments, uncompressed native libraries
  and 16 KB zip alignment; CI validates with `bundletool` and `zipalign`.
- GitHub Pages site, privacy policy, Play Store icon, feature graphic,
  screenshots and listing/data-safety copy in `playstore/`.
- R8 mapping file published with releases.

## [0.3.1] - 2026-11-30

### Fixed

- The on-screen UI version was hardcoded to `0.1.0`.
- Android `versionName`, the VST3/CMake version and the generated
  `mich/version.hpp` now all come from the git tag via `scripts/version.sh`.
  `versionCode` is derived from the same semantic version.
- CI checks out tags so tagged builds report the tag version exactly.

## [0.3.0] - 2026-11-30

### Added

- Proper step-entry workflow: with REC on and stopped, tap a step to arm it,
  play notes or held chords, and the selection advances automatically when
  the last note is released.
- The first note of a step-entry group replaces the old chord; held notes
  append, preserving chord entry.
- The LCD header shows the armed step (`S45`) during step recording.

### Changed

- While REC is on, step pads select the entry step instead of toggling;
  turn REC off to toggle steps on and off.
- Live step recording with the transport running still writes at the
  playhead.

## [0.2.1] - 2026-11-30

### Fixed

- Android step pads now capture the absolute step for the current page, so
  toggling steps on pages above 32 (for example step 45) no longer acts on a
  stale page-zero step.
- Long-pressing a step now latches the displayed absolute step instead of
  the raw 0–15 pad index, so later-page p-locks show the correct `LCKxx`.

## [0.2.0] - 2026-11-30

### Added

- JUCE VST3 and standalone wrapper with the shared engine and 128x64
  framebuffer.
- Four focus-row knobs, panel track/step controls, host transport and PPQ
  sync, MIDI note input, and host state/preset storage.
- Host automation for all 8x54 sound/machine parameters and 18 globals.

### Notes

- The VST3 is built on Linux for x86_64 and packaged with the standalone
  and docs. Other platforms can build from source with `-DMICH_BUILD_VST3=ON`.

## [0.1.0] - 2026-11-30

First public release.

### Added

- Eight-track C++20 groovebox engine with four-voice polyphony per track.
- BOREAS, SAMPLER, DRUM, GRANULAR, PHYSICAL and FM4 machines.
- Shared 128x64 renderer with WHITE, RED, GREEN and fixed 16-colour COLOR
  themes, plus LCD/PANEL scope.
- 24 pages across four banks; 2x4 grid and six-row list views.
- Ten reverbs, ten delays, per-track sends, MIX and MST pages.
- 16 patterns with probability, ratchets, chord steps, per-step p-locks
  and pattern swing.
- Per-track MIDI FX: arp (X1/8-X8), chord memory and pitch.
- Motion modulation from accelerometer and gyroscope.
- Android app with Oboe audio, USB/virtual/Bluetooth LE MIDI, port picker,
  sample import, project library, and WAV/OGG pattern and song export.
- Headless render tool, 23 host regression tests, and Android JVM tests.
- GitHub Actions CI for Linux host tools and Android debug/release APKs;
  `v*` tags publish a GitHub release.

### Notes

- Release APKs on the GitHub release page are signed with the Android debug
  key so they are installable. Use a private keystore for store builds.
- The Android app remains the reference frontend; the VST3 uses the same
  renderer and engine.

[0.3.2]: https://github.com/tkleisas/michanisma/releases/tag/v0.3.2
[0.3.1]: https://github.com/tkleisas/michanisma/releases/tag/v0.3.1
[0.3.0]: https://github.com/tkleisas/michanisma/releases/tag/v0.3.0
[0.2.1]: https://github.com/tkleisas/michanisma/releases/tag/v0.2.1
[0.2.0]: https://github.com/tkleisas/michanisma/releases/tag/v0.2.0
[0.1.0]: https://github.com/tkleisas/michanisma/releases/tag/v0.1.0
