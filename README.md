# Michanisma

[![CI](https://github.com/tkleisas/michanisma/actions/workflows/ci.yml/badge.svg)](https://github.com/tkleisas/michanisma/actions/workflows/ci.yml)
[![License: GPL-3.0-only](https://img.shields.io/badge/license-GPL--3.0--only-blue.svg)](LICENSE)

An eight-track digital groovebox in the Nordic-machine tradition: cold
wavetable/FM sources, a clean 24 dB filter, hard envelopes, and a lo-fi stage
that is part of the sound. One C++20 engine, two frontends — a JUCE VST3 and
an Android app on Oboe.

Current release: **0.3.3** ([changelog](CHANGELOG.md)) · [website](https://tkleisas.github.io/michanisma/) · [79-second promo](https://tkleisas.github.io/michanisma/#video) · [privacy](https://tkleisas.github.io/michanisma/privacy.html)

![Michanisma on Android: AMP page, focus cells, 16-colour theme and full-height volume slider](docs/screenshot-android.png)

![Sampler grid: waveform, focus cells and secondary encoders](docs/screenshot-sampler.png)

![A WAVE lock on step 5 with the LCK05 latch](docs/screenshot-plock.png)

![Step entry: C4 recorded into step 13, armed step advanced to S14](docs/screenshot-step-record.png)

![An imported drum loop in the sampler](docs/screenshot-import.png)

![Six-machine browser](docs/screenshot-machines.png)

![FM4 algorithm display](docs/screenshot-fm4.png)

![Granular spray band around the sample position](docs/screenshot-granular.png)

![Karplus-Strong physical string](docs/screenshot-physical.png)

![TRIG page: step probability, ratchet count and the step graph](docs/screenshot-trig.png)

![Red, phosphor-green and 16-colour themes](docs/screenshot-themes.png)

![SET: theme, scope and WAV/OGG export](docs/screenshot-settings.png)

![UI settings: MIDI input routing and popup size](docs/screenshot-ui.png)

![MIDI setup: cable, virtual and Bluetooth LE ports, each selectable](docs/screenshot-midi.png)

![VST3/standalone editor: shared LCD, four focus knobs and step row](docs/screenshot-vst3.png)

![Project browser with the current project highlighted](docs/screenshot-projects.png)

![MOD page with live accelerometer/gyroscope sources](docs/screenshot-motion.png)

![Per-track MIDI FX: arp, chord and pitch](docs/screenshot-mfx.png)

![DRUM body and pitch graph with focus cells](docs/screenshot-drum.png)

![Pattern page in the state bank](docs/screenshot-pattern.png)

![Song page and the footer banks](docs/screenshot-song.png)

![Insert FX grid with phase/comb graph](docs/screenshot-fx.png)

![Shimmer reverb graph and focus cells](docs/screenshot-reverb.png)

![Digital delay taps and focus cells](docs/screenshot-delay.png)

![Master limiter curve, stereo width and level](docs/screenshot-master.png)

![Eight channel strips on the MIX page](docs/screenshot-mix.png)

![Per-track send levels and post/pre modes](docs/screenshot-send.png)

## Status

Slice 1 is running on a physical Android 15 device:

- Shared `core/` with no JUCE and no Android dependencies.
- **BOREAS** voice: wavetable/phase-distortion + 2-op FM + noise + ring mod,
  24 dB/12 dB state-variable filter, hard exponential ADSR, 1 LFO, and a
  lo-fi stage (wavefold, 6–16 bit crush, 1×–8× decimation, tone, mix).
- **Four-bank page system**: SOUND (machine page, FLT, AMP, LFO, LOFI,
  MACH), STATE (PTN, SNG, PRJ, FX, SND, MIX), SPACE (REV, DLY, MST, TRG,
  SET, MOD) and MIDI (MFX, UI and spare pages), with a `MOR` tab that
  cycles A → B → C → D → A.
- **Visual parameter pages**: sound and effect pages default to a 2×4
  grid with a wide value-driven graph — ADSR, filter response, LFO shape,
  oscillator scope, sample waveform, drum body, insert FX, sends, reverb
  decay, delay taps, trigger probability and the limiter curve. The four focus cells are the
  direct controls and are draggable on Android (hold to reset); the main
  jog remains the precision/fine control. The header `LIST` toggle (and the panel `VIEW`
  button) switches to the six-row list for dense editing and p-locks.
  The VST3 editor provides four knobs on the same focus mapping.
- **Patterns**: 16 patterns, each 1–128 steps with its own length. The 16
  step pads are a paged window; the step row's chevrons page through up to
  eight pages. The PTN page edits the length with the jog.
- **Song**: 16 slots holding pattern numbers; song mode chains them,
  advancing at each pattern's own length.
- **Projects**: a named project library under app storage, with a PRJ
  browser that pages through projects and loads on tap. NEW, SAVE, RENAME
  and DEL are available on the page; names are entered with a platform text
  dialog. Switching projects saves the current one first. The `.last`
  marker restores the active project on launch, and an older single
  `project.json` is migrated automatically. Projects carry machine
  assignments, all sound parameters, insert FX, sends, global settings,
  patterns, per-step probability/ratchet, motion routing, song and the
  sample path. The format is version 10 and still loads older files.
- **Per-track insert FX**: the FX page has TYPE (OFF/CHR/PHS/FLG), RATE,
  DEPTH, FDBK, MIX and TONE. Chorus and flanger are modulated stereo
  delays; phaser is a four-stage all-pass with feedback. It runs after the
  lo-fi stage and before pan, with per-track delay lines and smoothed tone.
- **Sends and space FX**: the SND page sets per-track delay/reverb sends,
  send tones and pre/post taps. One global delay and one global reverb feed
  the master. Ten delay algorithms (DIGITAL, TAPE, BBD, PINGPONG, MULTITAP,
  REVERSE, DIFFUSE, PITCH, DUB, SYNC) and ten reverbs (ROOM, HALL, PLATE,
  CHAMBER, CATHEDRAL, SPRING, SHIMMER, GATED, REVERSE, CLOUD) live on the
  REV and DLY pages. The MST page holds the limiter ceiling, stereo width
  and master level. A MIX page shows eight channel strips; tap a strip and
  use the jog for its level.
- **Six machines per track**: BOREAS (wavetable/FM), SAMPLER (one-shot),
  DRUM (six tuned percussion voices), GRANULAR (eight-grain cloud),
  PHYSICAL (Karplus-Strong string) and FM4 (four-operator FM). The MACH
  page assigns a machine from a colour-coded 3×2 browser; the track column
  shows a B/S/D/G/P/F badge. The first source tab cycles machine subpages
  (FM4 has global + four operator pages).
- **Polyphony**: each track has four independent voices (32 total), each
  with its own amp envelope, filter, lo-fi state and machine phase. Voices
  are stolen quietly when the pool is full. Insert FX and sends process
  the summed track bus. The touch keyboard tracks multiple pointers, MIDI
  chords stack on the selected track, and release tails overlap.
- **Chord steps**: every sequencer step stores up to four notes with
  separate velocities. REC adds held notes to the current step; playback
  triggers the whole chord, ratchets all notes together and reports the
  chord in the step LED pair and project file.
- **MIDI FX**: the MFX page gives every track its own ARP, CHORD and PITCH
  processor. Arp modes are UP, DOWN, UPDN and RND, with X1/8–X8 rate
  (slower than one hit per step up to eight), 1–4 octaves and a gate;
  chord types are MAJ, MIN, 5TH, 7TH, OCT, SUS and DIM; PITCH is ±24
  semitones. The same processing feeds sequencer steps, live keys and MIDI
  input. Arp is monophonic on its track; chord/pitch expand up to the
  four-voice pool.
- **Swing**: the TRG page's secondary row carries `SWG` (50–75%). It is
  pattern-level and lengthens even 16ths / shortens odd 16ths; the
  sequencer, ratchets, gates and step arp all follow the swung length.
- **VST3 / standalone**: the JUCE wrapper hosts the same engine and draws the
  same 128x64 framebuffer in a 920x680 editor. Four physical-style focus
  knobs mirror the focus row on every parameter page; the display handles
  page, bank, cell, machine, step and pattern selection, and SHIFT+step
  latches a p-lock. Host transport, tempo, PPQ seeks, MIDI input and host
  automation drive the engine. The host surface is 37 macros: four per
  track (`LEVEL`, `CUTOFF`, `PAN`, `DLY SEND`) plus `MASTER LEVEL`,
  `STEREO WIDTH`, `LIMITER`, `REVERB RETURN` and `DELAY RETURN`. Deep
  editing stays in the LCD. The complete project is stored as
  gzip-compressed VST3 state (~5 KB instead of ~574 KB), so hosts that
  transfer state over a pipe do not stall. Build with
  `-DMICH_BUILD_VST3=ON`.
- **UI settings**: bank D's `UI` page sets MIDI input routing and the value
  popup size (`FULL`, `SMALL`, `OFF`). SMALL puts a one-line readout in the
  header; OFF leaves the whole parameter body visible. Popup mode saves
  with the project. `MIDI IN` and popup mode are no longer crowded onto
  the SET page.
- **DRUM**: KICK, SNARE, HAT, TOM, CLAP and METAL with tune, punch, noise,
  tone and level, shaped by the shared amp/filter/lo-fi chain and fully
  p-lockable.
- **SAMPLER** machine: generated one-shot, start/end/loop/pitch/direction,
  through the same filter and lo-fi stage.
- **GRANULAR**: position, grain size, density, spray, pitch, reverse,
  stereo spread and level. The waveform graph shows the spray band, grain
  dots, size bracket and position line.
- **PHYSICAL**: Karplus-Strong string with tune, decay, brightness,
  exciter, exciter tone, material, pick position and level. The graph
  shows the damped string and pick marker.
- **FM4**: six algorithms, global index/feedback/level and full per-operator
  ADSR/ratio/level pages. The global page draws the operator routing
  diagram; the four operator pages draw each envelope.
- **Themes and settings**: the UI is drawn with sixteen semantic colour
  roles from the start, so track tags, page accents, waveforms, envelopes,
  granular grains, FM operators and machine tiles all carry meaning before
  any theme is applied. WHITE, RED and GREEN collapse those roles to a
  monochrome palette (bright red LED and phosphor green respectively);
  COLOR uses the full fixed 16-colour home-computer palette. The SET page
  also cycles LCD/PANEL scope. Theme and scope are saved with the project.
- **WAV and OGG export**: the SET page has PATTERN and SONG buttons in both
  WAV and OGG Vorbis. Exports render offline through a private engine
  clone, so the live transport is untouched, then open the Android document
  picker. WAV is 48 kHz/16-bit stereo; OGG is 48 kHz stereo VBR. libogg and
  libvorbis are bundled under `third_party/`.
- **Motion control**: the MOD page exposes four routing slots per track:
  ACCX/ACCY/ACCZ or GYRX/GYRY/GYRZ to CUT, PIT, PD, AMP, PAN or RAT, with
  a bipolar amount. The accelerometer and gyroscope are normalised and
  smoothed on Android; the graph shows all six live motion sources. The
  same matrix is saved with the project.
- **MIDI setup**: the `MIDI` button under the track column opens a port
  picker listing cable/USB, virtual and Bluetooth LE devices with their
  input/output counts. Every port has an `ON`/`OFF` switch; selected cable
  ports hot-plug, and a Bluetooth scan finds nearby BLE-MIDI keyboards.
  Choices are saved separately from the project and restored on launch;
  previously selected BLE devices reconnect automatically. The default
  input mode is `FOCUS`: select T1–T8 and every incoming note plays that
  track. Tapping the `MIDI IN` row on the bank-D UI page switches to `CHAN`,
  where channels 1–8 map to tracks 1–8 and other channels fall back to the
  selected track.
  Incoming clock estimates the tempo and MIDI Start/Stop drives transport.
  Tap the header tempo readout to focus it, then turn the main jog to set
  BPM (FINE gives 0.1 BPM steps; hold resets to 120). The tempo saves with
  the project. The sequencer sends note on/off with per-step velocity and
  ratchets, plus 24 ppqn clock and Start/Stop to every selected output.
- **Playable**: 2-octave keyboard with octave shift and velocity from touch Y.
  A held key owns its track, so the sequencer does not steal it.
- **Step record**: with REC on and the transport stopped, tap a step to arm
  it, then play a note. Chords are entered by holding notes together; the
  selection advances one step when the last note is released, and the header
  shows `S45` style feedback. The first note of a step-entry group replaces the
  old chord; notes held together append. With REC on and the
  transport running, notes record at the playhead. Turn REC off to toggle
  steps on and off with the pads. A chord step gets a second LED bar and
  per-step notes play back chromatically.
- **Per-step triggers**: the TRG page selects a step and edits its
  probability (0–100%), ratchet count (1–8) and velocity. The graph draws
  one bar per step on the current page: bar height is probability, black
  divisions show ratchet subdivisions, and the selected step is white.
  The step pads select a step while TRG is open. Probability and ratchet
  are saved with every pattern.
- **Parameter locks**: long-press a step to latch lock-edit, turn the jog
  to lock any of the 54 sound/machine parameters on that page. Locks are
  per-step and applied sample-accurately at step boundaries; the base value
  is untouched. REC + a parameter edit while playing writes a lock at the
  current playhead instead of changing the base, and the LCD follows the
  playhead lock values during playback. The value popup can be FULL, SMALL
  (one-line header) or OFF from the UI page.
- **Sample import**: LOAD opens the system document picker, copies the file
  into app storage, and decodes WAV/AIFF (PCM 8/16/24/32, float32) in the
  shared C++ core. The last sample is restored at launch. Source rates are
  compensated, so a 44.1 kHz file plays in tune in a 48 kHz engine.
- Eight monophonic tracks, 16 patterns of 1–128 steps, sample-accurate step clock.
- Track column left of the display (T1–T8, machine badge, PLAY/REC),
  `LOAD`/`MIDI` buttons at the bottom, dark step pads with LED bars and a
  keyboard underneath. A full-height vertical
  `VOL` slider sits in the open space between the display and the jog,
  with tick marks for easier targeting. It mirrors MST LEVEL and persists
  with the project.
- 128×64 display authored at 1× and rendered entirely in C++: one
  four-level framebuffer, integer-scaled, with theme palettes from mono to
  a fixed 16-colour home-computer look.
- Four banks of six pages plus `MOR`, fixed-width footer tabs; 2×4
  visual grid by default, six-row LIST as the secondary view.
- Waveform view with start/end markers and a live playhead; 1000-step
  resolution on the jog, four decimals on screen, FINE for quarter steps.
- Jog encoder with velocity acceleration, fine mode, push-to-step, hold-to-reset.
- Oboe: exclusive low-latency AAudio, one-burst buffer, zero xruns over the
  test run. Latency is bounded by the device HAL (see below).

Not yet: effect p-locks, animated machine/function icons, MIDI CC learn
and MPE. Insert FX parameters are base-level (not p-locked) for now. REC
writes per-step p-locks for the 54 sound/machine parameters; insert FX and
sends are still base-level.

## Layout

```
core/          engine + display renderer (pure C++20)
app/           Android: Compose shell, JNI bridge, Oboe callback
third_party/   nlohmann/json, libogg, libvorbis
tools/render/  headless audio renderer and UI frame dumper
tools/fontgen/ glyph source → generated font header
docs/          architecture, display spec, GitHub Pages site, privacy policy
playstore/     Play Store icon, feature graphic, screenshots, promo video
```

## Build

### Host tools

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/mich_render /tmp/mich
./build/mich_plock_check
./build/mich_audio_file_check
./build/mich_drum_check
./build/mich_project_check
./build/mich_fx_check
./build/mich_send_check
./build/mich_reverb_check
./build/mich_delay_check
./build/mich_effects_switch_check
./build/mich_grid_check
./build/mich_machine_check
./build/mich_trig_check
./build/mich_midi_check
./build/mich_project_library_check
./build/mich_export_check
./build/mich_mod_check
./build/mich_midi_route_check
./build/mich_polyphony_check
./build/mich_chord_check
./build/mich_swing_check
./build/mich_midi_fx_check
./build/mich_theme_check
./build/mich_ui_layout_check
./build/mich_host_sync_check
./build/mich_step_page_check
./build/mich_step_record_check
./build/mich_version_check
```

`mich_plock_check` renders the same step with and without a cutoff lock and
fails if the lock did not reach the audio path. `mich_audio_file_check`
writes and re-reads a WAV and an AIFF, checking rate, frame count and the
mono mix. `mich_drum_check` renders an isolated kick and snare and fails
if the drum voice is silent or the type change does not alter the audio.
`mich_project_check` saves and reloads a project and verifies the machine,
pattern, length, step, song slot, sends and global effects. `mich_fx_check`
confirms the chorus changes the dry signal and creates a stereo image.
`mich_send_check` verifies the delay/reverb send path and limiter ceiling.
`mich_reverb_check` and `mich_delay_check` render all ten algorithms and
check finite, audible, distinct tails plus maximum-feedback stability.
`mich_effects_switch_check` cycles every algorithm while a note rings and
verifies the crossfade/reset path stays finite. `mich_grid_check` verifies
the 2×4 slot mapping, focus-cell encoders and the LIST toggle.
`mich_machine_check` renders FM4, PHYSICAL and GRANULAR and verifies their
source-page mappings. `mich_trig_check` covers probability/ratchet timing;
`mich_midi_check` covers sequenced note on/off and the live-note guard.
`mich_project_library_check` covers the named-project library;
`mich_export_check` verifies WAV and OGG pattern/song files; `mich_mod_check`
covers the motion page and pan modulation; `mich_midi_route_check` covers
FOCUS/CHAN input routing; `mich_polyphony_check` covers voice allocation,
release, stealing and MIDI chords; `mich_chord_check` covers chord storage,
recording, playback and project round-trip; `mich_swing_check` covers
swung step lengths; `mich_midi_fx_check` covers pitch, chord, step/live arp
and project settings; `mich_theme_check` covers the 16-role
palettes; `mich_ui_layout_check` renders every page/machine/view/theme
including the UI settings page and checks MCH/SET/UI hitboxes.
`mich_host_sync_check` covers PPQ alignment and base-value automation;
`mich_step_page_check` covers 64/128-step paging; `mich_step_record_check`
covers step entry, chord grouping, overwrite and live record;
`mich_version_check` checks the tag-derived version header; `mich_plugin_check`
exercises the VST3 processor.

Writes `/tmp/mich.wav`, one PPM per parameter page, a LIST-view frame and
the value-popup frame. No audio device or DAW required.

### VST3 and standalone

The JUCE wrapper is optional so host tests stay lightweight. Initialise the
JUCE submodule, then configure with the plugin enabled:

```sh
git submodule update --init
cmake -S . -B build-vst3 -DMICH_BUILD_VST3=ON -DMICH_BUILD_TOOLS=OFF
cmake --build build-vst3 --target Michanisma_VST3 Michanisma_Standalone -j
```

On Linux install the usual JUCE GUI/audio dependencies first:

```sh
sudo apt-get install pkg-config libasound2-dev libfreetype6-dev libx11-dev libxext-dev \
  libxinerama-dev libxrandr-dev libxcursor-dev libxcomposite-dev \
  libxrender-dev libgl1-mesa-dev
```

Artifacts:

- `build-vst3/plugin/Michanisma_artefacts/Release/VST3/Michanisma.vst3`
- `build-vst3/plugin/Michanisma_artefacts/Release/Standalone/Michanisma`

The editor uses the same 128x64 framebuffer as Android. The four knobs
follow the current focus row; click the display for pages, banks, cells,
machines, steps and patterns. Mouse wheel or vertical display drag edits
the hovered cell, and SHIFT+step latches a p-lock. Host transport, tempo,
PPQ seeks and MIDI input drive the engine. The VST3 state blob contains the
whole project, including patterns, p-locks, swing, MIDI FX, theme and UI
position.

### Android

Requires the Android SDK with NDK 27.2, JDK 17, and a device.

```sh
echo "sdk.dir=$HOME/Android/Sdk" > local.properties
JAVA_HOME=/path/to/jdk17 ./gradlew :app:installDebug
```

The app is landscape, fullscreen, and starts stopped. Press **PLAY**.
`MIDI` opens port setup; selected ports are remembered across launches.

For a Play Store bundle:

```sh
./gradlew :app:bundleRelease
```

Outputs:

- `app/build/outputs/bundle/release/app-release.aab`
- `app/build/outputs/mapping/release/mapping.txt`

R8 full mode and resource shrinking are enabled for release. Native
libraries are uncompressed, 16 KB ELF-aligned and 16 KB zip-aligned through
AGP 8.10.1. CI verifies the AAB with `bundletool` and `zipalign` before
publishing it. Privacy policy and Play listing copy live in `docs/privacy.html`
and `playstore/`.

### Font

Edit `tools/fontgen/font.py`, then:

```sh
python3 tools/fontgen/gen.py
```

Never edit `core/include/mich/ui/font_data.hpp` by hand.

## Builds and releases

Every push to `main` runs the host suite on Linux plus the Android unit
tests and builds debug/release APKs. Pushing a `v*` tag publishes a GitHub
release with:

- `michanisma-<version>-linux-x86_64.tar.gz` (renderer and UI audit tools)
- `michanisma-<version>-linux-vst3.tar.gz` (VST3, standalone and docs)
- `michanisma-<version>-debug.apk`
- `michanisma-<version>-release.apk`
- `michanisma-<version>.aab` (Play Store bundle)
- `michanisma-<version>-mapping.txt` (R8 deobfuscation)

Tagged release APKs use a dedicated release key stored in repository
secrets; local builds without those variables fall back to the debug key.
See [`docs/release.md`](docs/release.md) for signing and local reproduction.
The public version comes from the git tag (`git describe`); `VERSION` is only
a fallback for source tarballs. Version `0.3.3` is tagged `v0.3.3`.

## Latency

The test phone (realme RMX3760) has no FastMixer and a 960-frame HAL, so its
floor is roughly 40 ms round trip regardless of app configuration. The engine
requests exclusive AAudio, float stereo at 48 kHz, and a one-burst buffer.
On hardware with a fast audio path the same code runs at a few milliseconds.

## Design references

The display is specified in [`docs/ui-spec.md`](docs/ui-spec.md), with the
Elektron reference notes in [`docs/ui-references.md`](docs/ui-references.md).
The engine, threading, reuse map, and roadmap are in
[`docs/architecture.md`](docs/architecture.md).


## License

Michanisma is free software: you can redistribute it and/or modify it under
the terms of the **GNU General Public License, version 3 only**
(`GPL-3.0-only`). See [`LICENSE`](LICENSE) for the full text.

Third-party components and their licenses are listed in
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
