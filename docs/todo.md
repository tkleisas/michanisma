# Todo / backlog

Ordered roughly by phase. The engine roadmap is in
[`architecture.md`](architecture.md); this list is for concrete features and
visual work.

## Done: space effects

The Freeverb placeholder is gone. The engine now has one global delay and
one global reverb, per-track sends, a third footer bank and a MIX page.

- **Ten reverbs** (`core/include/mich/dsp/reverb.hpp`): ROOM, HALL, PLATE,
  CHAMBER, CATHEDRAL, SPRING, SHIMMER, GATED, REVERSE, CLOUD. Shared
  controls: TYPE, SIZE, DECAY, DAMP, PREDLY, RET.
- **Ten delays** (`core/include/mich/dsp/delay.hpp`): DIGITAL, TAPE, BBD,
  PINGPONG, MULTITAP, REVERSE, DIFFUSE, PITCH, DUB, SYNC. Shared controls:
  TYPE, TIME, FDBK, TONE, MOD, RET. Type-specific roles: tape MOD =
  wow/flutter, BBD TONE = bandwidth, multitap MOD = pattern, pitch MOD =
  interval, dub TONE = cutoff / MOD = resonance, sync TIME = division /
  MOD = duck depth.
- **Host**: global REV 72–77, DLY 78–83, MST 84–89; per-track SND 60–65.
  Bank C is REV, DLY, MST, TRG, SET, MOD; `MOR` cycles A → B → C → A. The old
  MST delay/reverb controls are replaced by the MIX page (eight channel
  strips, tap to select, jog for level).
- **DSP**: shared predelay, input diffusion, 8×8 Hadamard FDN, plate tank,
  spring allpasses, two-grain pitch shifter, granular/reverse grain pools.
  Buffers allocate in `prepare()`; type changes crossfade over 25 ms.
- **Master**: stereo width, master level, per-channel DC blockers and a
  soft limiter whose ceiling comes from MST LIMIT.
- **Tests**: `mich_reverb_check`, `mich_delay_check`, `mich_send_check`.
  All ten algorithms render finite, audible, distinct tails and stay
  bounded at maximum feedback.

## Done: visual parameter grid

- Sound and effect pages default to a 2×4 cell grid with a 124×20
  value-driven graph: ADSR with a live stage dot, filter response with an
  envelope-driven cutoff marker, LFO shape + phase dot, oscillator scope,
  sample waveform, drum body/pitch, insert FX, sends, reverb decay, delay
  taps and limiter curve.
- Four focus cells with value bars or compact enum values; four secondary
  cells with 12×12 mini knobs/icons; dashed empty slots.
- Four focus cells are draggable touch encoders on Android and honour FINE,
  acceleration, hold-to-reset and the latched p-lock step.
- Header `LIST`/`GRID` toggle and panel `VIEW` button; the six-row list is
  the secondary view. Grid is the launch default.
- `mich_grid_check` covers the slot mapping, focus encoders and toggle.

## Done: six machines

- BOREAS, SAMPLER, DRUM, GRANULAR, PHYSICAL and FM4 are in the machine
  browser. MCH is a 3×2 grid; track badges use three bits.
- GRANULAR: eight-grain cloud with position, size, density, spray, pitch,
  reverse, spread and level. The SRC graph draws the spray band, grain
  dots, grain-size bracket and position line.
- PHYSICAL: Karplus-Strong string with tune, decay, brightness, exciter,
  exciter tone, material, pick position and level. The graph draws the
  damped string and pick marker.
- FM4: six algorithms, global index/feedback/level, full per-operator
  ratio/level/ADSR pages. The global graph draws the operator algorithm;
  the four operator pages draw each envelope.
- Machine extras use the 30–53 parameter bank; the machine enum moves out
  of the parameter table. `kLockParams` is now 54 and lock masks are 64-bit.
- Project version 3 introduced machine ids and all extras; old version-2
  projects restore the new defaults. Version 4 adds per-step probability
  and ratchet. Master volume has a full-height slider between the display
  and jog, wired to MST LEVEL.

## Done: per-step probability and ratchet

- Every step stores probability (0–100%) and ratchet count (1–8). The
  audio thread skips a step probabilistically and retriggers the voice on
  even subdivisions for ratchets; both are saved with the pattern.
- The TRG page is a 2×4 grid: STEP, PROB, RCH and VEL for the selected
  step. The graph shows probability bars, ratchet cuts and the selected
  step; step pads select a step while the page is open.
- Project version 4 adds the pattern fields; older projects load with
  100% probability and one trigger per step.
- `mich_trig_check` covers the page mapping, probability gate and a 4×
  ratchet rendering.

## Done: themes and settings

- SET page cycles WHITE, RED, GREEN and COLOR, plus LCD/PANEL scope.
- The shared renderer maps its four levels through a theme palette. RED
  is bright red, GREEN is phosphor green, and COLOR uses a fixed 16-colour
  home-computer palette in flat screen bands. Android panel colours follow
  the same family when scope is PANEL; LCD scope leaves the panel neutral.
- Theme and scope save with the project; the format is version 10 and older
  files load as WHITE / LCD.
- MIDI routing status is shown on the UI page.

## Done: MIDI

- Android MidiManager owns USB, virtual and Bluetooth LE devices. The MIDI
  setup panel lists every port with IN/OUT counts and an ON/OFF switch.
- Selected cables hot-plug. A BLE scan uses `openBluetoothDevice` with the
  standard BLE-MIDI service; selected BLE devices reconnect on resume and
  every choice survives a restart.
- Notes on channels 1–8 play tracks 1–8; other channels play the selected
  track. Sequencer note on/off (including ratchets) goes to every selected
  output.
- Incoming clock estimates tempo; Start/Stop/Continue drive transport.
  Outgoing 24 ppqn clock and Start/Stop run on a dedicated timing thread.
- `mich_midi_check` covers note output, ratchet events and the live-note
  guard. Device testing used the Volna MIDI service (clock and note flow).
- `MidiSelectionTest` covers port keys, BLE selection encoding and names.

## Done: project library and export

- Named projects in a `projects/` directory with a paged PRJ browser,
  NEW/SAVE/RENAME/DEL, save-before-switch, `.last` restore and migration
  from the old single `project.json`.
- Pattern and song export to WAV (16-bit 48 kHz stereo) and OGG Vorbis
  (VBR, bundled libogg/libvorbis). Both use an offline engine clone and the
  Android document picker.
- `mich_project_library_check` and `mich_export_check` cover both.

## Done: semantic colour engine

- The framebuffer now stores a 4-bit semantic colour index with sixteen
  roles. UI drawing uses those roles directly for track tags, page accents,
  waveforms, envelopes, granular spray and grains, FM operators, machine
  tiles, project rows and action buttons.
- WHITE, RED and GREEN collapse the roles to mono palettes; COLOR uses the
  fixed 16-colour home-computer palette.
- MCH is a single-line 3×2 colour-coded browser with no description/footer
  collision. TRG/MOD list views skip empty slots. Granular spray is a
  hatched/polka field with multi-coloured grains.
- `mich_theme_check` and `mich_ui_layout_check` cover palettes and all
  page/machine/view/theme frames.

## Done: polyphony

- Four voices per track (32 total). Each voice has its own amp envelope,
  filter, lo-fi state and machine phase; voice stealing prefers quiet or
  releasing voices.
- Per-track insert FX, sends and pan sum now run once on the summed bus.
  LFO is advanced once per track per sample.
- The touch keyboard tracks multiple pointers. MIDI FOCUS chords stack on
  the selected track; CHAN maps channels 1–8. Sequencer steps still store
  one note, but release tails overlap.
- `mich_polyphony_check` and `mich_midi_route_check` cover the engine path.
- Chord steps store up to four notes per step, record appended notes and
  play/ratchet the whole chord; `mich_chord_check` covers it.

## Done: MIDI FX and swing

- Per-track MFX page in bank D: arp (UP/DOWN/UPDN/RND), rate, octaves,
  gate, chord memory and pitch. It feeds sequencer steps, live keys and
  MIDI input; arp is monophonic and chord/pitch expand to four voices.
- Pattern swing 50–75% in the TRG secondary row, saved with each pattern.
- Project version 9 stores the full parameter bank and swing.
- `mich_midi_fx_check` and `mich_swing_check` cover both.
- Arp rate includes slower-than-step `X1/8`, `X1/4` and `X1/2` options.
- Popup size is selectable (FULL/SMALL/OFF) on the bank-D UI page.
- REC parameter edits write p-locks at the current playhead; playback UI
  follows those values.
- The UI page also owns MIDI FOCUS/CHAN routing, so SET stays uncluttered.
- Arp rates now include slower-than-step X1/8, X1/4 and X1/2.

## Done: motion modulation

- Accelerometer and gyroscope sources are normalised and smoothed on
  Android. Four routing slots per track map ACCX/Y/Z or GYRX/Y/Z to CUT,
  PIT, PD, AMP, PAN or RAT with a bipolar amount.
- The MOD page is a 2×4 grid with SLOT, SRC, DST and AMT; the graph shows
  all six live sources. The matrix saves with the project.
- `mich_mod_check` covers the page, clamping and pan routing.

## Next

- Per-step probability/ratchet should gain direct p-lock/trig-condition
  integration later.

## Done: Play Store bundle and storefront

- `bundleRelease` produces a signed AAB; R8 full mode and resource shrinking
  reduce the APK from ~21 MB to ~4.6 MB.
- 16 KB page-size support with 16 KB ELF and zip alignment; CI verifies the
  generated bundle with `bundletool` and `zipalign`.
- R8 mapping published with releases.
- GitHub Pages site, privacy policy, Play icon, feature graphic, eight
  1920×1080 screenshots and listing/data-safety copy.
- Store assets live in `playstore/`; regenerate with `playstore/generate.sh`.

## Done: tag-derived versioning

- `scripts/version.sh` resolves the exact `v*` tag (then `git describe`,
  then `VERSION`), and CMake generates `mich/version.hpp` from it.
- Android `versionName` and `versionCode` use the same script.
- CI fetches tags; the UI page and VST3 now report the release version.
- `mich_version_check` covers the generated header.

## Done: step entry workflow

- REC + stopped: tap a step to arm it, play notes or held chords, and the
  selection advances on the final note-off.
- The header shows `S<step>`; a new note group replaces old chord data.
- REC off remains the step toggle mode; REC + play records at the playhead.
- `mich_step_record_check` covers selection, chords, overwrite and live
  recording.

## Done: VST3 and standalone

- JUCE VST3 and standalone wrapper in `plugin/`, built with
  `-DMICH_BUILD_VST3=ON`.
- Four focus knobs aligned to the focus row; display clicks handle pages,
  banks, cells, machine selection, patterns and songs.
- Shared 128x64 framebuffer and the same panel vocabulary as Android.
- Host BPM, play/stop and PPQ seek sync; MIDI note input; `FREE PLAY` for
  standalone hosts that report a stopped playhead.
- State/preset blob wraps the complete engine project and UI position,
  gzip-compressed to ~5 KB for the host.
- 37 host macros: four per track (`LEVEL`, `CUTOFF`, `PAN`, `DLY SEND`)
  plus `MASTER LEVEL`, `STEREO WIDTH`, `LIMITER`, `REVERB RETURN` and
  `DELAY RETURN`. Deep machine parameters stay in the LCD editor.
  JUCE's 16x130 MIDI-CC automation parameters are disabled so hosts do
  not build thousands of widgets.
- `mich_plugin_check` covers audio, MIDI, PPQ sync and state; pluginval
  passes audio, automation, state and editor tests.

## Later

- Per-port MIDI routing (separate input and output selections).
- MIDI CC learn and MPE.
- Extend p-locks to insert FX and the effect pages. The 54 sound/machine
  parameters lock; FX and sends do not yet. TRG edits are pattern data,
  not p-locks.
- Tune the algorithms by ear on the device: plate brightness, cathedral
  predelay, cloud density, BBD noise floor, tape head bump.
- Global effect presets and a quick A/B compare.
- Delay/reverb tempo sync for more than SYNC (optional).
- Freeze/hold on the reverb and delay.

## Visual / UI

- **Animated machine and function icons.** Elektron-style 1-bit glyphs with
  2–6 stepped frames, no easing, integer timing (~8–12 fps), never
  anti-aliased. Candidates:
  - machine icons: BOREAS (wave), SAMPLER (waveform/record head), DRUM
    (kick/step pulse)
  - function icons: sequencer running, song mode, project save, MIDI in,
    clock, FX, record
  - placement: MACH browser rows, page tabs, main screen, boot/status
  - shared frame data generated by `tools/fontgen` so C++ and any future
    editor render identical pixels.
- **Animated parameter icons.** The large graphs are done; the next step is
  per-parameter 12×12 icons that change with the value (filter opening,
  envelope shape, LFO rotation, drum pitch drop, delay taps). The graph
  header already shows the selected value; the icons make the secondary
  cells readable at a glance.
- **Sequencer extras**: lock-density meter, loop-region shimmer on the
  sampler graph, peak-hold meters.
- **Remaining graph polish**: cloud/reverse reverb grain density, BBD/tape
  delay colour, 16-step drum pattern preview.
- Animated boot mark and stepped page transitions (single-frame invert
  flashes only; no fades).
- Marquee for long sample/project names; peak-hold meters.
- Main screen: pattern overview, track levels, transport, machine/effect
  entry points.
- Settings screen: audio buffer/latency, MIDI, storage, appearance, about.

## Sound / sequencing

- **Advanced granular modes.** The basic GRANULAR machine is done. Add a
  mode switch / additional grain pages for:
  - POSITION, GRAIN SIZE (5–200 ms), DENSITY (grains/s), SPRAY (position
    jitter), PITCH, REVERSE probability, WINDOW (Hann / Tukey), SPREAD.
  - A scheduled grain pool (max ~32 simultaneous grains per track) with
    Hann windows, fractional read heads and position freeze.
  - Variants: cloud (density/spray), freeze (position scan stopped),
    scrub (position follows an LFO/envelope).
  - Must reuse the existing start/end and p-lock overlay; grain parameters
    should be lockable per step.
- **Physically modelled percussion.** Modal resonator voice as a new machine
  (PERC) and a dedicated KICK variant:
  - Exciter: short impulse/noise burst with level, tone and duration.
  - Resonator bank: 2–4 modes with frequency ratios, per-mode damping and
    decay; membrane/metal/wood character selects ratios and drive.
  - Kick: low membrane mode with pitch envelope, damping and click; no
    static sample needed.
  - Parameters: TUNE, DECAY, EXCITER, EXC TONE, MATERIAL, LEVEL, plus a
    mode-ratio page. All lockable.
- More insert types: ring mod, compressor, short digital delay, frequency
  shifter.
- Multiple named projects and a project browser; project duplication.
- Machine browser additions: FM and wavetable variants, drum kits.
- Conditional trigs, micro-timing, per-track length, swing.
- Song mode: loop range, repeats, transpose.
- MIDI: USB + BLE input, CC learn, clock in/out, MPE later.
- Sample browser and multiple samples per project; compressed formats.

## Platform

- Multiple named projects and a project browser.
- Automation and scenes / crossfader.
