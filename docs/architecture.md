# Architecture

## Shape

```
core/            pure C++20. The product.
  include/mich/  engine, params, ui
  src/engine.cpp BOREAS voice + 8-track sequencer
  src/ui/        Canvas, font, Screen (128×64 framebuffer)
app/             Android: Compose shell, JNI, Oboe
tools/render/    headless audio + golden-frame harness
tools/fontgen/   glyph source → generated C++ header
plugin/          JUCE VST3 + standalone
```

Both frontends own only three things: an audio device, an input surface,
and a way to show a bitmap. Parameters, sequencing, synthesis, and screen
layout live in `core`.

## Engine

Eight monophonic tracks, six machines, sixteen patterns of 1–128 steps, a
sixteen-slot song, three page banks of six parameters, and global delay and
reverb engines. The parameter table is flat by design (`page * 6 + row`) so
a preset is a dense array and a p-lock is `(index, value)`. The visual
grid maps its eight cells onto this table through `pageSlotParam(slot)`;
SRC, FLT and FX reorder their slots, MST leaves its spare cells empty.
Global effect parameters live in a separate 18-value block addressed above
the per-track table.

Real-time rules:

- `render()` allocates nothing, locks nothing, and never calls JNI.
- UI → audio: atomic floats per parameter; per-block coefficient updates.
- Audio → UI: atomic playhead, step masks, tempo.
- The sequencer splits each block at step boundaries, so triggers are
  sample-accurate regardless of the host buffer size.

The value stack that will carry p-locks and scenes is not built yet, but the
parameter indexing and atomic store are shaped for it:

```
resolved = base + modulation ⊕ (p-lock > scene > macro)
```

## BOREAS — the cold machine

The target is the Nordic digital character, not analog warmth.

```
wavetable/PD osc ──┐
2-op FM (ratio)  ──┤
digital noise    ──┼─► 24 dB SVF ─► wavefold ─► bit crush ─► decimate ─► tone
ring mod         ──┘        │                                      │
                            └──────────── amp env (hard) ──────────┘
```

What makes it cold:

- **Phase-locked, drift-free sources.** Envelopes reset to zero on every
  trigger; there is no analog slop.
- **Hard exponential envelopes.** 0.5 ms attack, exponential decay and
  release, a 55 % gate. The click is part of the sound.
- **A clean 24 dB filter.** No drive in the filter path; resonance thins
  the low end instead of saturating it.
- **A deliberate lo-fi stage** as an instrument: sine wavefolder, 16/12/10/8/6/4
  bit quantiser, 1×–8× sample-rate decimation, tone tilt, dry/wet.
- **Discrete control.** Enum parameters are stepped, the jog is detented,
  and the display shows positions rather than smoothed values.

Pages: `SRC` (wave, PD, ratio, FM, noise, ring) · `FLT` (cut, res, type,
env, key, input drive) · `AMP` (ADSR, pan, level) · `LFO` (rate, depth,
dest, shape, phase, mode) · `LOFI` (bits, decimate, fold, drive, tone, mix).

## SAMPLER (prototype)

A generated 1.5 s metallic one-shot stands in for file import. The voice is
pitched by the track note plus `PITCH`, reversible, and runs through the same
filter and lo-fi stage, so it inherits the cold character rather than sounding
like a separate player. `STRT`/`END` use a 1000-step jog scale and four
decimals; the value popup becomes a waveform with active/inactive regions,
start/end markers, and the live sample position. Loop points wrap sample
accurately and soft edges prevent clicks at trims.

Import (SAF picker → app storage → WAV/AIFF decode) is the next sampler step.

## State: patterns, song, project

- **Steps** are 128-bit masks per track (four 32-bit words) with a
  per-pattern `length` of 1–128. Notes, velocities and p-lock values are
  stored for all 128 steps; the UI shows a 16-step page window.
- **Patterns**: 16 slots. `capturePattern` snapshots the live atomics into
  a slot; `loadPatternLive` copies a slot back on the audio thread, driven
  by `patternLoad` at the top of `render` (or at a song boundary). Pattern
  switching saves the current live pattern first. Every step also carries
  probability (0–100) and ratchet (1–8); the audio thread draws from a
  private xorshift RNG at step boundaries and retriggers the voice on even
  subdivisions.
- **Song**: 16 pattern indices. At the end of a pattern, if song mode is
  on, the audio thread saves the live pattern, advances the slot and loads
  the next pattern, which may have a different length.
- **Polyphony**: every track owns four `Voice` objects. `trigger` picks a
  free voice, or the quietest/releasing one, then `startVoice` initialises
  that voice. Each voice keeps its own amp envelope, filter state, lo-fi
  hold, machine phase and MIDI-note bookkeeping. The render path processes
  voices sequentially into a per-track stereo bus, then runs the shared
  insert FX, sends and pan sum once per track. The LFO is advanced once per
  track per sample into a small modulation buffer, so it does not multiply
  by the number of voices. Voice stealing sends a MIDI note-off for the
  stolen note. Live note-off releases matching voices only; the track is
  sequencer-owned again when no live voices remain. Sequencer steps still
  store one note, but release tails and polyphonic MIDI/live input overlap.
- **MIDI**: sequencer triggers place 3-byte note events in a lock-free
  single-producer queue (`setMidiOut`, `popMidiEvent`). Note offs follow the
  gate, voice end, ratchet retrigger, machine change, sample reload and
  transport stop. Live keyboard notes never echo to MIDI. Android drains
  the queue through JNI and sends to every open device. Input routing has
  two modes: `FOCUS` (default) sends every channel to the selected track;
  `CHAN` maps channels 1–8 to tracks 1–8 and falls back to the selected
  track. The MIDI clock estimator updates the engine tempo every 24
  pulses, and mapped transport messages start/stop playback. Android's
  MidiManager owns USB and virtual devices; a BLE scan calls
  `openBluetoothDevice` for the standard BLE-MIDI service and then uses the
  same ports. `MidiIo` keeps one record per open device with its own input
  and output ports, so each selected port can be opened or closed without
  disturbing the others. Disabled port keys and BLE address/name pairs live
  in `SharedPreferences`; saved BLE devices are reconnected by an
  address-filtered scan on resume. `MidiSelection` holds the pure key,
  name and persistence rules and is covered by JVM tests.
- **VST3/standalone**: `plugin/` is a JUCE wrapper with no musical logic.
  The processor owns one `Engine` and exposes a compact host surface: 37
  macros (four per track — `LEVEL`, `CUTOFF`, `PAN`, `DLY SEND` — plus
  `MASTER LEVEL`, `STEREO WIDTH`, `LIMITER`, `REVERB RETURN` and
  `DELAY RETURN`) through custom `AudioProcessorParameter` objects. Deep
  machine editing stays in the LCD/editor. JUCE's 16x130 MIDI-CC
  automation parameters are disabled
  (`JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0`) so hosts that build a
  widget per parameter do not stall; MIDI CC input still reaches
  `processBlock`. The processor renders interleaved stereo into the host
  buffer. The editor blits the same 128x64 `Canvas`; four physical-style
  knobs map to `focusParam(0..3)` on grid pages and to the first four list
  rows otherwise. Host transport supplies BPM, play state and PPQ;
  `syncToHostPosition` aligns the sequencer at a seek or start. The host
  `MemoryBlock` wraps a gzip-compressed `ValueTree` containing `saveState`
  plus UI track/page/view fields (~5 KB instead of ~574 KB); raw and
  zlib-framed legacy states are still accepted. A headless
  `mich_plugin_check` exercises audio, MIDI, host sync and state.
- **Project**: JSON (nlohmann, version 10) stores name, machine assignments,
  144 per-track parameter slots (sound, machine extras, insert FX and
  sends), 18 global effect parameters, 16 patterns (length, step words, notes,
  velocities, per-step probability/ratchet, sparse locks over 54
  parameters), the song, theme/scope, MIDI input routing, the four motion
  routing slots per track and the sample path. Old version-2 projects zero
  the former machine-enum slot and restore machine-extra defaults; older
  patterns get 100% probability and one trigger per step. Version 5 added
  theme/scope; version 6 added the motion matrix; version 7 added MIDI
  FOCUS/CHAN routing; version 8 added sparse chord-note slots; version 9
  saved all 144 per-track parameter slots and the pattern swing; version 10
  adds the popup display mode. `saveProject` also captures the live pattern.
  `loadProject` applies machines/params immediately, queues the current
  pattern for the audio thread and reloads the sample if present.
- **Project library**: `Engine::setProjectDirectory` owns the library.
  `refreshProjects` scans `*.json`, reads display names, and sorts them.
  Each save/load updates `<dir>/.last`; `openLastProject` restores it or
  falls back to the first project, creating PROJECT 01 if the directory is
  empty. `loadProjectAt` saves the current project before switching.
  `newProjectNamed`, `renameProject` and `deleteCurrentProject` maintain
  unique names and files; the Android app migrates an older single
  `project.json` into `projects/project-01.json` at startup.
- **Export**: `exportWav` and `exportOgg` save the current project, load a
  private `Engine` clone and render one pattern or all 16 song slots at
  48 kHz. WAV is 16-bit stereo RIFF; OGG uses the bundled libogg/libvorbis
  VBR encoder at quality 0.5. Both add a two-second reverb/release tail and
  write without touching the live engine. Android uses
  `CreateDocument` and copies the cache file to the chosen URI.
- **Motion**: Android `MotionIo` normalises accelerometer values by 9.81
  and gyroscope values by 4, smooths them and calls `setMotionSource`.
  The engine keeps six atomic source values (ACCX/Y/Z, GYRX/Y/Z) and four
  routing slots per track. `computeBlocks` turns each slot into CUT, PIT,
  PD, AMP, PAN or RAT offsets at block rate; the per-sample path applies
  the offsets next to the LFO. The MOD page uses synthetic parameters
  102–105, like TRG's page-local parameters.
- **Page bank**: 24 pages, six per bank, plus `MOR`. Bank A (sound) is
  0–5: SRC/SMP/DRM, FLT, AMP, LFO, LOF, MCH. Bank B (state) is 6–11: PTN,
  SNG, PRJ, FX, SND, MIX. Bank C (space) is 12–17: REV, DLY, MST, TRG,
  SET, MOD. Bank D (MIDI/UI) is 18–23: MFX, UI and four spare pages.
  `MOR` cycles A → B → C → D → A. Structural pages are tap-driven;
  the jog edits the machine (MACH), pattern length (PTN) and the selected
  track level (MIX). TRG, MOD and MFX use page-local synthetic parameters
  (90–94, 102–105 and 108–113). PRJ is a tap-driven project browser/store.
- **Grid view**: sound/effect pages default to a 2×4 visual grid. The
  engine exposes `pageSlotParam(slot)` (the eight cell parameters),
  `focusParam(slot)` (the four direct cells) and `jogCell(slot, ...)`.
  SRC remaps its slots per machine; FLT and FX put ENV/KEY and MIX in the
  focus row. A per-engine `gridView` bool switches to the six-row list.
  The grid is UI state, not project state. The Android focus cells are
  dragged vertically through `nativeJogCell`; the main jog selects any
  cell. The VST3 provides four knobs on the same mapping.
- **P-locks**: `paramEditStep` returns the latched lock step, or the
  playhead while REC/playing. `setParam`/`jogParam` write the 54 lockable
  sound/machine parameters there. `paramDisplayStep` makes the UI read the
  playhead lock values, so cells/graphs change step by step; insert FX and
  sends remain base-level. `tools/plock_check.cpp` covers the path.
- **UI page**: bank D page 19 carries MIDI input routing and the value
  popup mode (`FULL`/`SMALL`/`OFF`). SMALL is a one-line header readout;
  OFF leaves the body untouched. The mode saves in the project.
- **Theme palette**: the framebuffer stores a 4-bit semantic colour index.
  `Level` now has sixteen roles: primary, secondary, rules plus red, green,
  yellow, blue, magenta, cyan, orange, purple, pink, lime, teal and gold.
  Drawing code uses those roles directly, so track tags, page accents,
  waveforms, envelopes, granular grains, FM operators and machine tiles
  mean something before any theme is applied. `Canvas::copyToRgba8888/Argb`
  maps indices through `themeColor`: WHITE/RED/GREEN collapse the roles to
  four mono levels, COLOR uses the full fixed 16-colour palette. There is
  no x-dependent hue post-process. `themeScope` only changes whether the
  Android panel uses the same palette or the neutral one; the core does not
  know Compose colours.
- **Display graphs**: `Screen` draws value-driven graphs for SRC (scope,
  sampler waveform, drum body, granular spray, physical string, FM
  algorithm and operator envelopes), FLT (response), AMP (ADSR with live
  stage dot), LFO (shape + phase), LOFI (quantised scope), FX, SND, REV,
  DLY, MST, TRG (probability/ratchet) and MOD (six motion sources).
  Envelope/LFO/motion state is published through lock-free atomics; the
  graph draws on the UI thread and never touches the audio thread.
- `tools/project_check.cpp` verifies the save/load round-trip.
- `tools/project_library_check.cpp` verifies create/save/switch/rename/
  delete and `.last` restore.
- `tools/export_check.cpp` verifies WAV headers, OGG magic and both
  pattern/song lengths.
- `tools/mod_check.cpp` checks MOD grid mapping, source clamping and
  accelerometer-to-pan routing.
- `tools/midi_route_check.cpp` checks FOCUS/CHAN input routing and the
  saved setting.
- `tools/polyphony_check.cpp` checks four-voice allocation, per-note
  release, stealing and a MIDI chord on the selected track.
- `tools/chord_check.cpp` checks chord storage, live recording, four-voice
  playback and project round-trip.
- `tools/swing_check.cpp` checks 50%/75% step timing, the TRG swing slot
  and project persistence.
- `tools/midi_fx_check.cpp` checks pitch, chord, step/live arp, lower-rate
  arps, MFX grid mapping and project settings.
- `tools/plock_check.cpp` checks audio p-lock application plus REC lock
  capture and playhead-following UI text.
- `tools/host_sync_check.cpp` checks PPQ step alignment and base-value
  automation without p-lock capture.
- `tools/step_page_check.cpp` checks 64- and 128-step pages and state
  round-trips above step 32.
- `tools/step_record_check.cpp` checks step selection, chord grouping,
  overwrite and live-record behavior.
- `tools/version_check.cpp` checks the tag-derived `mich/version.hpp`.
- `plugin/tests/plugin_check.cpp` runs the VST3 processor headlessly:
  parameters, audio, MIDI, host PPQ sync and state restore.
- `app/src/test/.../MidiSelectionTest.kt` checks MIDI port keys, BLE
  selection persistence and display-name fallbacks.
- `tools/theme_check.cpp` checks 16 unique COLOR entries, mono collapse,
  red/green dominance and themed framebuffer copies.
- `tools/ui_layout_check.cpp` renders every page, machine, view and theme
  (1152 frames), checks the MCH/SET/UI hitboxes, popup modes and counts
  meaningful colours.
- `tools/ui_audit.cpp` writes a PPM set for manual visual review.

## Machines

Six machines share the per-track parameter block. The machine source page
uses slots 0–5 plus the extra bank 30–53; the shared FLT/AMP/LFO/LOF chain
follows every machine. All 54 sound/machine parameters are p-lockable.

| Machine | Source controls | Character |
|---|---|---|
| BOREAS | WAVE, PD, FM, RING, RATIO, NOISE | wavetable + 2-op FM |
| SAMPLER | START, END, PITCH, LOOP, DIR, LEVEL | one-shot, pitched |
| DRUM | TYPE, TUNE, PUNCH, NOISE, TONE, LEVEL | six percussion voices |
| GRANULAR | POS, SIZE, DENS, SPRAY, PITCH, REVERSE, SPREAD, LEVEL | eight-grain cloud |
| PHYSICAL | TUNE, DECAY, BRIGHT, EXCITER, EXC TONE, MATERIAL, PICK, LEVEL | Karplus-Strong string |
| FM4 | ALGO, INDEX, FBK, LEVEL + four operator pages | 4-op FM, per-op ADSR |

- Page 5 is `MACH`, a 3×2 machine browser. The machine source tab cycles
  subpages; FM4 has a global page plus four operator pages (ratio, level,
  A/D/S/R per operator). The footer first tab shows the current machine.
- `setMachine` resets the source bank and the AMP defaults to that
  machine's character, and retires the voice on the audio thread.
- Track badges use three bits per track: B/S/D/G/P/F.
- Sampler, drum, granular, physical and FM4 sequencer steps default to C4
  (60) rather than the track's BOREAS note; the keyboard transposes them.
- `tools/machine_check.cpp` renders FM4, PHYSICAL and GRANULAR and checks
  their source-page mappings.
- `tools/trig_check.cpp` checks the TRG slot map, selected-step/page sync,
  probability gating, project storage and four-way ratchet timing.
- `tools/midi_check.cpp` checks sequenced note on/off, ratchet note
  emissions and the live-note-through guard.

## DRUM

- One voice per track, six types: KICK, SNARE, HAT, TOM, CLAP, METAL.
- TUNE maps 40–400 Hz and is transposed by the note. PUNCH drives a 20 ms
  pitch envelope; NOISE adds the transient and noise component; TONE is a
  one-pole lowpass before the main filter; LEVEL is the drum gain.
- The amp envelope comes from the AMP page, so it remains editable and
  p-lockable. A zero-sustain amp stage now frees the voice when it reaches
  silence.
- `tools/drum_check.cpp` renders an isolated kick and snare, then checks
  that both are audible and that changing TYPE changes the audio.

## Insert FX

- One insert per track, mono in → stereo out, after the lo-fi stage and
  before pan/amp.
- **CHORUS**: two modulated taps (8 ms base, ±5 ms) with 90° LFO offset,
  feedback and a wet tone filter.
- **FLANGER**: the same delay structure at 0.5 ms base with ±2.5 ms, higher
  feedback.
- **PHASER**: four first-order all-pass stages per channel with a shared
  LFO, stereo phase offset, feedback and tone.
- RATE maps 0.05–5 Hz, TONE 500 Hz–20 kHz; MIX is dry/wet. Delay lines are
  4096 samples per channel and track, reset on `prepare`/project load.
- Parameters live at indices 54–59 (`FX` page 9). They are saved with the
  project (params 0–59 per track) but are **not p-lockable yet**: the lock
  mask covers the 54 sound/machine parameters. Extending it to the FX and
  send pages is a follow-up.
- `tools/fx_check.cpp` verifies the chorus alters the dry signal and creates
  a stereo image.

## Sends, delay and reverb

- The `SND` page is per track: delay and reverb send levels, send tones,
  and pre/post taps. Each track has two one-pole tone filters and two send
  accumulators. The tap is post-fader by default; pre mode takes the
  signal before amp/pan so a fader move does not change the reverb feed.
- One **global** delay and one **global** reverb, with per-track sends.
  The space block is 18 globals: REV 72–77, DLY 78–83, MST 84–89.
  One algorithm per global effect, not one per track.
- `core/include/mich/dsp/reverb.hpp` implements ten algorithms:
  - ROOM: short modulated 8×8 FDN with early reflections.
  - HALL / CHAMBER / CATHEDRAL: longer FDN variants with different delay
    sets, decay ranges, predelay and early-reflection weights.
  - PLATE: input diffusion plus a figure-eight plate tank.
  - SPRING: six dispersive allpasses and two spring delays.
  - SHIMMER: FDN with an octave-up two-grain feedback path.
  - GATED: FDN tail cut by a transient gate.
  - REVERSE: reversed grains fed into the FDN.
  - CLOUD: granular grains fed into the FDN.
- `core/include/mich/dsp/delay.hpp` implements ten algorithms:
  - DIGITAL, TAPE (wow/flutter + head-bump EQ), BBD (dark two-pole
    bucket-brigade emulation with clock noise), PINGPONG, MULTITAP (four
    taps, three patterns), REVERSE, DIFFUSE, PITCH (two-grain shifter),
    DUB (resonant band-pass colour with stable feedback), SYNC (tempo
    divisions + ducking).
- Both engines allocate in `prepare()` and never allocate in `process()`.
  A type change fades the old state out over 25 ms, resets the buffers and
  fades the new algorithm in, so switching algorithms does not click.
- The master stage applies stereo width, master level, per-channel DC
  blockers and a soft limiter with a ceiling derived from `MST LIMIT`.
- Per-type output gains keep the ten algorithms within a usable loudness
  range; the return controls sit on top.
- `tools/reverb_check.cpp` and `tools/delay_check.cpp` render every
  algorithm, verify finite/audible/distinct tails and check maximum-
  feedback stability. `tools/send_check.cpp` verifies the send path and
  limiter ceiling.

## Sample import

- `core/io/audio_file` parses WAV (PCM 8/16/24/32 and float32) and AIFF
  (PCM 8/16/24/32), mixes channels to mono, and peak-guards above 0 dBFS.
- The engine keeps two sample buffers and an active index. The loader
  writes the inactive buffer on a worker thread and flips the index; the
  audio thread reads one index per callback. `sampleChanged` retires any
  playing sampler voices at the next block.
- The source rate is stored with the sample and multiplied into the
  playback increment, so no resampling is needed when a 44.1 kHz file is
  used in a 48 kHz engine.
- Android copies the picked document into `filesDir/samples` and stores the
  path in SharedPreferences; the last sample reloads on launch.
- `tools/audio_file_check.cpp` writes and re-reads a WAV and an AIFF,
  checking rate, frame count and mono mix.

## P-locks

Each track keeps a 30-bit mask and a value per (step, parameter):

```
m_lockMask[track][step]          bit p = parameter p is locked on this step
m_lockValue[track][step][param]
```

- The UI stores `lockStep`; `jog()` and `resetParam()` route to the lock
  when it is set, otherwise to the base value.
- The audio thread uses `pval(track, param)`: the current sequencer step's
  lock if present, else the base atomic.
- `computeBlocks()` runs once per render chunk, after `advanceStep()`, so a
  lock takes effect on the exact step boundary rather than the next host
  buffer.
- Locks are independent of trigs: a lock on an off step still changes the
  sound for that step. The pad shows a dot for any locked step.
- `tools/plock_check.cpp` verifies the audio path: an isolated step with a
  low-cutoff lock must be measurably quieter than the un-locked render.

This is the first slice of the value stack described at the top. Scenes and
modulation will be additional overlays with different priorities; p-locks
already sit above the base.

## Live notes and step record

- UI → audio is a 256-entry SPSC note queue. `noteOn`/`noteOff` enqueue;
  the audio thread drains at the top of `render`.
- A step stores an optional note and velocity (0 = use the track's base
  note). With REC on and stopped, `noteOn` writes to `selectedStep` and
  increments a held-note counter; the last `noteOff` advances the selection
  by one step (wrapping at the pattern length). With REC on and playing,
  `noteOn` writes to the playhead instead. REC+step selects the entry step
  without toggling; REC off keeps the normal toggle behavior.
- The first note of a step-entry group replaces the old chord; subsequent
  notes in the same held group append, which is how chords are grouped.
  `m_recordHeld` is cleared when REC or transport changes.
- A held live note sets a per-track hold; the sequencer skips that track
  while the key is down, so playing over a pattern does not fight it.
- MIDI and motion meet here too: MIDI input calls `noteOn`/`noteOff` from
  the device thread, and sensor values are atomic stores consumed by the
  audio thread at block boundaries.

## Threading

```
UI thread ──► JNI ──► atomics / Engine::jog ──► audio thread
UI thread ──► Screen::draw ──► RGBA framebuffer ──► Bitmap / Image
```

Oboe's data callback is a C++ object (`AudioOut`). Kotlin never enters the
audio thread and no JNI call happens per buffer. MIDI input enters through
`noteOn`/`noteOff`; sequencer MIDI output leaves through a lock-free queue
drained by Kotlin. Sensor values are atomic control-rate stores.

## Reuse map

| Source | What we take | What we leave |
|---|---|---|
| `../Scratch` | Oboe open/fallback pattern, JNI shape, audio-focus/lifecycle discipline, angle→rate gesture math | DJ deck, time-stretch, its visual language |
| `../volna` | native test harness style, MIDI/MPE structure, yawn DSP sync pattern | its performance surface |
| `../groovebox` | allocation-free canvas idea, 8 px grid discipline, theme roles, font-chart tooling | its 5×7 face, density, and widget-heavy pages |
| `../yawn` | future machine/effect sources once a specific voice is wanted | the DAW, 64 tracks, plugin host, 1,550-test surface |

The engine interface deliberately mirrors `yawn::instruments::Instrument`
(`init`, `process`, parameter table) so a yawn machine can be dropped behind
the same `Machine` seam later without changing the frontends.

## Test strategy

- `mich_render` renders audio offline and dumps one PPM per page plus the
  popup. Runs with no device and no host.
- `mich_reverb_check`, `mich_delay_check` and `mich_effects_switch_check`
  cover all twenty algorithms, the fade/reset path and maximum feedback.
- `mich_grid_check` covers the 2×4 slot mapping, focus-cell encoders and
  the LIST toggle. `mich_machine_check` renders FM4, PHYSICAL and GRANULAR
  and checks the source-page mappings.
- `mich_machine_ui` writes PPM frames for the new machine pages.
- Next: golden-frame hashes for the UI and golden-audio RMS/spectral
  fingerprints for the engine in CI.
- Debug builds should assert no allocation inside `Engine::render`.

## Roadmap

1. **Slice 1 (done)** — shared core, BOREAS voice, 8-track step sequencer,
   128×64 renderer, jog, Oboe on device.
1b. **Sampler prototype (done)** — generated one-shot, waveform view,
   precision start/end/loop on the jog.
1c. **Playable panel (done)** — track column, 2-octave keyboard, live notes
   with last-note priority, step record, per-step notes, LED-bar steps.
1d. **P-locks (done)** — latched lock-edit, per-step parameter overlay,
   sample-accurate application, audio regression check.
1e. **Sample import (done)** — SAF picker, WAV/AIFF decoder, double-buffered
   swap, source-rate compensation, persistence.
1f. **Machines (done)** — per-track assignment, MACH browser, B/S/D badges,
   DRUM with six voices.
1g. **State layer (done)** — page bank, 1–128-step patterns, song mode,
   JSON project with auto-save/load, persistent machine assignments.
1h. **Insert FX (done)** — per-track chorus/phaser/flanger, FX page and
   project persistence.
1i. **Send FX and space bank (done)** — per-track sends, ten reverbs, ten
   delays, MIX/MST pages, third footer bank and master limiter.
1j. **Visual parameter grid (done)** — 2×4 cells, wide graphs, four focus
   cells, draggable Android encoders, LIST toggle.
2. **VST3 (done)** — JUCE wrapper, host transport/PPQ sync, four focus
   knobs, same framebuffer in the editor, shared state blob.
3. **Sequencer depth** — conditional trigs, micro-timing, per-track
   length, pattern chaining, swing.
4. **Machines** — six machine types, granular, Karplus-Strong, four-op FM,
   per-operator envelopes, browser and badges (done for this slice).
5. **MIDI** — USB + BLE MIDI input, CC learn, clock in/out, MPE later.
6. **Performance** — crossfader/scenes, effect p-locks, background playback
   service and audio focus.
7. **Project format (done)** — `saveState`/`loadState` provide one JSON
   blob shared by the Android project files and the VST3 host state.
