# Michanisma display spec

The screen is the instrument. These are hard constraints, not suggestions —
they are what separates an Elektron-class display from a dark Material app.

## Geometry

- **128 × 64 logical pixels**, authored at 1×. The host scales by an
  integer factor only (7× on the test phone, 8–11× on larger panels).
- No antialiasing, no fractional scaling, no bilinear filtering.
- Header 9 px · body 47 px · footer 8 px.
- **Default grid:** graph 20 px, four focus cells at 9 px, four secondary
  cells at 18 px. Cells are 30 px wide with 1 px gaps.
- **LIST:** six parameter rows at 8 px pitch. A row is
  `NAME ─ indicator ─ VALUE`; names are 3–4 characters (`CUT`, `RES`,
  `ATK`, `TYPE`, `BITS`).
- Selection inverts the selected cell in the grid; in LIST it inverts
  **only** the name and value cells. The indicator and the rest of the row
  stay on black — inverting the whole row turns the page into a menu.

## Type

- Cap height 7 px, 1 px tracking, proportional widths:
  most glyphs 4 px, `M`/`W` 5 px, `I`/`J`/`L`/`T` 3 px.
- Uppercase only. One face. Numerals tabular.
- A second size exists: 3× the same bitmap, used only for the value popup.
  Elektron does not have a type ramp; it has one face and a big value.
- Source of truth: `tools/fontgen/font.py`, generated into
  `core/include/mich/ui/font_data.hpp`. Never hand-edit the header.
- Do not build a 5×7 monospace terminal face. That is the single biggest
  reason a "retro" UI reads as a DOS emulator rather than an instrument:
  5×7 is squat, fixed-advance, and has no rhythm.

## Colour

- Four levels only: black, white, grey `#70757C`, dark `#36393E`.
- **Greys must be true greys.** A 1 px stroke cannot survive 50 % dithering —
  the prototype proved it immediately: labels turn into dotted noise.
  Dither is for large areas (bar tracks, disabled blocks), never for glyphs.
- No hue in the display. Coldness comes from value and density, not blue.

## Indicators

- Continuous parameters: 1 px track, 3 px fill.
- Enum parameters: one cell per value, filled up to the active index.
  A continuous bar for `WAVE = SAW` is meaningless; a 6-cell indicator
  is a position you can read at a glance.
- Bars are never taller than 3 px and never rounded.

## Value popup

- Three modes, selected on the UI page.
- **FULL**: full-width alternate view between the header and footer
  (9…55), with rules at top and bottom. Long name in grey, value at 3×,
  indicator underneath.
- **SMALL**: one-line bordered readout in the header (`CUT 56`), leaving
  the entire parameter body visible.
- **OFF**: no overlay; the page title/value already carries the focused
  parameter value.
- Appears instantly; holds 900 ms after the last edit; disappears
  instantly. No fade, no scale, no easing.
- **Sample start/end exception:** the popup becomes a waveform view. Short
  label (`START`/`END`) top-left, value at 2× top-right, waveform below with
  the active region white and the excluded tail grey, plus start/end markers
  and the live playhead. Four decimals, so jog and FINE changes are visible.

## MIDI setup (Android)

`MIDI` opens a panel over the app; it does not replace an LCD page.

- **CABLE / USB**: every platform MIDI device, with input/output counts and
  an `ON`/`OFF` switch. Hot-plugged devices appear here.
- **OTHER PORTS**: virtual MIDI services exposed by the OS.
- **BLUETOOTH LE**: `SCAN` lists the standard BLE-MIDI service. `ON`
  connects a discovered or saved device; scanning auto-connects saved
  devices. Addresses and names are shown so identical keyboards can be
  told apart.
- Selection is stored in app preferences, not the project. Turning a port
  off closes its input and output immediately; turning it on reconnects.
- Notes and clock enter through every selected input. Sequencer notes and
  24 ppqn clock leave through every selected output.

## Motion

There is no easing anywhere. Motion is stepped and functional.

| Event | Behaviour |
|---|---|
| Value popup | instant in, 900 ms dwell, instant out |
| Selection | instant inverse video |
| Page change | instant |
| Playhead | follows the step clock, 2 px accent border |
| Marquee | 1 px per 33 ms, 600 ms dwell at each end (when added) |
| Boot | stepped, ~1.5 s (when added) |

No springs, no blur, no shadows, no rounded corners, no ripples.

## Parameter pages: grid first, list second

The sound and effect pages default to a 2×4 visual grid. The old six-row
list remains as a secondary view for dense editing, p-locks and utility.

```
+----------------------------------------------------+
| T1 C4       [LIST]                        -- 120.0 |  header
| WAVE                                    PD 19      |  graph title + value
|      /\      /\      /\      /\                    |  124×20 value-driven graph
|     /  \    /  \    /  \    /  \                   |
|----------------------------------------------------|
| WV SAW   PD [bar]   FM [bar]   RNG [bar]           |  four focus cells
|----------------------------------------------------|
| [knob] RAT 1.00  [knob] NOI 0  [dash]  [dash]      |  four secondary cells
|----------------------------------------------------|
| SRC  FLT  AMP  LFO  LOF  MCH  MOR                  |  footer
+----------------------------------------------------+
```

- **Graph:** 124×20 at the top, one per page: ADSR envelope, filter
  response, LFO shape, oscillator scope, sample waveform, drum body,
  insert-FX response, send meters, reverb decay, delay taps, limiter curve.
  The graph title is left; the selected cell's full name and value are
  right. Curves are 1-bit and value-driven, never decorative.
- **Four focus cells:** 30×9 under the graph. Continuous parameters show a
  3 px value bar; enums show a two-character label and a four-character
  value. These are the four direct encoder parameters.
- **Four secondary cells:** 30×18 at the bottom. A 12×12 mini knob or icon
  plus a name and a compact value. Empty slots are dashed boxes, as on the
  latest Elektron machines.
- **Selection:** tap any non-empty cell, or turn the main jog. Tap the jog
  to step through the cells (empty slots are skipped). The selected cell is
  inverse video; locked cells get a bottom rule.
- **Android focus encoders:** drag any cell vertically to edit it; hold a
  cell to reset it. The four focus cells are the primary four-at-once
  controls; the main jog remains the precision/fine control. The FINE
  button applies to both. The VST3 editor adds four physical-style
  knobs aligned to the focus row.
- **LIST:** the header `LIST` toggle (or the panel `VIEW` button) switches
  to the six-row list. The list keeps the old `NAME | bar | VALUE` layout
  and the `NAME*` lock marker. The view choice is UI state, not project
  state; grid is the launch default.

Focus mapping:

| Page | Focus row | Secondary row |
|---|---|---|
| SRC BOREAS | WAVE, PD, FM, RING | RATIO, NOISE |
| SRC SAMPLER | START, END, PITCH, LOOP | DIR, LEVEL |
| SRC DRUM | TYPE, TUNE, PUNCH, NOISE | TONE, LEVEL |
| SRC GRANULAR | POS, SIZE, DENS, SPRAY | PITCH, REVERSE, SPREAD, LEVEL |
| SRC PHYSICAL | TUNE, DECAY, BRIGHT, EXCITER | EXC TONE, MATERIAL, POS, LEVEL |
| SRC FM4 global | ALGO, INDEX, FBK, LEVEL | empty |
| SRC FM4 OP1–4 | RATIO, LEVEL, ATK, DEC | SUS, REL, empty |
| FLT | CUT, RES, ENV, KEY | TYPE, DRIVE |
| AMP | ATK, DEC, SUS, REL | PAN, LEVEL |
| LFO | RATE, DEPTH, DEST, SHAPE | PHASE, MODE |
| LOFI | BITS, SR, FOLD, DRIVE | TONE, MIX |
| FX | TYPE, RATE, DEPTH, MIX | FDBK, TONE |
| SND | DLY, REV, DTON, RTON | DMOD, RMOD |
| REV | TYPE, SIZE, DECAY, DAMP | PREDLY, RET |
| DLY | TYPE, TIME, FDBK, TONE | MOD, RET |
| MST | LIMIT, WIDTH, LEVEL | reserved |

## Jog

The jog is the precision control, not a volume knob.

- 24 detents per revolution, haptic tick per detent.
- **Slow turn**: one parameter unit per detent.
- **Fast turn**: 3× or 8× acceleration, measured from detent velocity.
- **FINE**: quarter-step, for trimming sample start/end and tuning.
- Per-parameter resolution (`ParamInfo::jogScale`): 127 for display
  parameters, 1000 for sample positions (four decimals on screen),
  so slow rotation resolves below the integer display.
- **Tap** advances to the next non-empty cell on the grid; in LIST it
  wraps across the sound pages.
- **Hold** resets the parameter to its default.
- Eight dots around the knob show the selected cell in the 2×4 grid; in
  LIST view the first six are used.

Direct selection still exists: tap a parameter cell or row on the LCD, tap
a page tab in the footer. The Android focus cells can also be dragged
vertically to edit a parameter directly.

## Anti-patterns

Observed in the earlier groovebox UI and deliberately rejected:

- 5×7 monospace at 2× everywhere → terminal, not instrument.
- Giant inverted header block with a 2 px border → dashboard, not display.
- 8 px rounded value bars → web UI.
- Flat grey text instead of true grey → muddy at 1×.
- Decorative widgets (phase pies, spectrum) that do not show the actual
  parameter. The grid graphs are value-driven indicators, not decoration.

## One renderer

`core/src/ui` draws the 128×64 framebuffer; JUCE and Android only blit it.
This is why the phone and the plugin can be pixel-identical, and why the
font, layout, and popup timing can be tested as golden frames on CI.


## Panel layout (Android / VST3 chrome)

The panel is hardware, not Material. It obeys the same grid discipline as
the display but uses a silkscreen sans for labels, never the 128×64 face.

- **Left:** 44 dp track column, full height. T1–T8 with a small machine
  badge (`B`/`S`/`D`), PLAY and REC at the bottom, then a `LOAD`/`MIDI`
  button pair. The active track inverts.
- **Header:** track tag and last note on the left; step position and tempo
  on the right (`09 120.0`, `-- 120.0` stopped, `LCK05` while locking). Tap
  the tempo readout to focus it: the header inverts and the main jog edits
  BPM (0.1 with FINE, hold resets to 120). Tapping elsewhere returns the jog
  to the selected parameter. On grid pages the centre holds the
  `LIST`/`GRID` view toggle.
- **Footer:** four banks of six pages plus `MOR`, seven fixed 18 px tabs
  spanning the width. Bank A (sound): machine page, FLT, AMP, LFO, LOF,
  MCH. Bank B (state): PTN, SNG, PRJ, FX, SND, MIX. Bank C (space): REV,
  DLY, MST, TRG, SET, MOD. Bank D (MIDI/UI): MFX, UI and four spare pages.
  `MOR` cycles A → B → C → D → A.
- **Top:** LCD at 7× (448×224 dp) on an 800×360 dp panel with a 5 dp
  bezel, a full-height 28 dp `VOL` slider and jog 190 dp to its right, with
  FINE and VIEW underneath. The scale is adaptive: 7× at 360 dp, 6× on
  shorter screens. Never fractionally scale the display. `VIEW` toggles
  the current page between grid and list; the LCD header carries the same
  `LIST`/`GRID` toggle.
- **Middle:** 16 step pads, 38 dp tall. Dark pads with a 3 dp white LED
  bar when active; a 2 dp accent border marks the playhead. The keyboard,
  not the steps, is the only large light surface.
- **Bottom:** 2-octave keyboard (C3–C5 default), 56 dp tall, 25 keys
  (15 white at ~42 dp) plus OCT−/OCT+. Note names only on the C keys.
  Velocity comes from touch Y, top soft to bottom hard. A 28 dp full-height
  `VOL` slider in the gap between the display and the jog controls the
  master level (MST LEVEL), shows quarter tick marks and persists with the
  project.
- **Keyboard ownership:** held keys take the selected track; sequencer
  triggers for that track are suppressed until release. The touch keyboard
  tracks multiple pointers, so chords play without extra UI.
- **Parameter locks:** long-press a step to latch lock-edit, then use the
  jog or focus cells; locks apply at step boundaries and leave the base
  value untouched. REC + a parameter change while the transport is running
  writes a lock at the current playhead. During playback the cells, graphs
  and values follow the playhead's lock values. The 54 sound/machine
  parameters are lockable; insert FX and sends are not yet.
- **Step record:** with REC on and the transport stopped, a step pad selects
  the entry step (it does not toggle while REC is on). The header shows
  `S<step>`. Playing a note writes it to that step; notes held together form
  a chord (up to four). When the last note is released the selection advances
  one step, wrapping at the pattern end. The first note of a step-entry group
  replaces the old chord; notes held together append. With REC off
  the pads toggle steps normally. REC + play records at the playhead.
  REC + a parameter change on the 54 sound/machine parameters writes a p-lock
  at the current playhead/entry step instead of changing the base value.
  During playback the LCD follows the playhead p-locks, so values change
  step by step. Pattern swing is edited from the TRG page's `SWG` cell.
- **Sample import:** LOAD in the track column opens the system picker.
  A successful load shows a full-width `SAMPLE / LOADED / filename` status
  for 1.8 s (priority over the value popup), and the waveform view reflects
  the new sample. The last path is restored at launch.
- **PTN page:** 4×4 grid of patterns 01–16 with the current pattern
  inverse. `LEN n` in the title row; the jog edits length (1–128) with
  acceleration. Grid taps select a pattern, which restarts that pattern's
  sequence.
- **SNG page:** 4×4 grid of 16 song slots showing their pattern numbers.
  The playback slot is inverse. Tapping a slot assigns the current
  pattern; tapping ON/OFF (title right) toggles song mode.
- **PRJ page:** a named-project browser. Four rows per page with a page
  indicator and `<` / `>` arrows in the title. The active project is
  inverse. Tapping a row saves the current project and loads the selected
  one. The bottom action row is `NEW`, `SAVE`, `RENAME`, `DEL`; NEW and
  RENAME open a platform text dialog, DEL asks for confirmation. SAVE
  writes the active file; background auto-save and `.last` restore are
  automatic.
- **FX page:** grid: `TYPE`, `RATE`, `DEPTH`, `MIX` in the focus row and
  `FDBK`, `TONE` in the secondary row. Type (OFF, CHR, PHS, FLG) is text in
  its cell; the graph shows the phase/comb response. The list view keeps
  all six parameters with the old `NAME | bar | VALUE` rows.
- **SND page:** grid: `DLY`, `REV`, `DTON`, `RTON` in the focus row and
  `DMOD`, `RMOD` (post/pre) in the secondary row. The graph shows two
  send meters. The list view keeps the six send rows.
- **MIX page:** eight channel strips in two columns of four. Each strip
  shows track number, amp level and pan position. Tapping a strip selects
  that track; the jog edits its level, hold resets it. No popup.
- **REV page:** grid: `TYPE`, `SIZE`, `DECAY`, `DAMP` in the focus row and
  `PREDLY`, `RET` in the secondary row. Ten algorithms: ROOM, HALL, PLATE,
  CHAMBER, CATHEDRAL, SPRING, SHIMMER, GATED, REVERSE, CLOUD. Decay reads
  in seconds, predelay in ms; the graph shows the decay shape.
- **DLY page:** grid: `TYPE`, `TIME`, `FDBK`, `TONE` in the focus row and
  `MOD`, `RET` in the secondary row. Ten algorithms: DIGITAL, TAPE, BBD,
  PINGPONG, MULTITAP, REVERSE, DIFFUSE, PITCH, DUB, SYNC. `TIME` reads in
  ms (or a note division for SYNC), `MOD` reads as an interval for PITCH
  and a pattern for MULTITAP. The graph shows the tap pattern.
- **MST page:** limiter ceiling, stereo width and master level in the focus
  row; the graph draws the limiter transfer and stereo width. The remaining
  cells are reserved dashed boxes; the project still stores the three
  spare globals for later.
- **TRG page:** a 2×4 grid with `STEP`, `PROB`, `RCH` and `VEL` in the focus
  row and four dashed slots in the secondary row. `STEP` selects 1–128 and
  follows the step window page; `PROB` is 0–100%, `RCH` is 1–8 and `VEL`
  writes the step velocity. The graph shows the 16 steps of the current
  page: height is probability, ratchet subdivisions are black cuts, and
  the selected step is white. Tapping a step pad selects it. The secondary
  row carries `SWG`, the pattern swing (50–75%). No value popup covers the
  graph for step selection; PROB/RCH/VEL/SWG show the usual focused value
  in the title row.
- **MFX page:** a per-track MIDI FX grid. Focus row: `ARP` (OFF/UP/DOWN/
  UPDN/RND), `RATE` (X1/8–X8), `OCT` (1–4) and `GATE`. Secondary row:
  `CHRD` (OFF/MAJ/MIN/5TH/7TH/OCT/SUS/DIM) and `PIT` (±24 semitones).
  The graph draws the arp sequence or chord shape; when both are off it
  reads `NO MIDI FX`. Arp is monophonic; chord/pitch fill up to four voices.
  The page applies to sequencer steps, live keys and MIDI input.
- **SET page:** two tap rows plus two export rows, no value popup.
  `THEME` cycles WHITE, RED, GREEN and COLOR; `SCOPE` cycles LCD and PANEL.
  `PATTERN` and `SONG` each have flat `WAV` and `OGG` buttons. An export
  opens the document picker with a project-derived filename.
- **UI page:** bank D page 19. `MIDI IN` cycles `FOCUS`/`CHAN`; a green
  dot blinks on incoming notes. `POPUP` cycles `FULL`/`SMALL`/`OFF`:
  FULL is the 47 px alternate body view, SMALL is a one-line header
  readout, OFF hides the overlay entirely. `PROJECT` and `VERSION` are
  read-only; `VERSION` is generated from the git tag at build time. The popup
  mode and MIDI routing save with the project.
- **Themes:** the renderer uses sixteen semantic colour roles. WHITE is a
  monochrome display; RED is bright red LED; GREEN is phosphor green;
  COLOR is the full fixed 16-colour home-computer palette. LCD scope leaves
  the physical panel neutral; PANEL also applies the same family to the
  track column, jog, keys and pads. Track tags, page accents, waveforms,
  envelopes, granular grains, FM operators and machine tiles are coloured
  meaningfully in COLOR and collapse to the theme's palette in mono.
- **MOD page:** a 2×4 grid with `SLOT`, `SRC`, `DST` and `AMT` in the focus
  row. Four slots per track; sources are OFF, ACCX/Y/Z and GYRX/Y/Z;
  destinations CUT, PIT, PD, AMP, PAN and RAT. `AMT` is bipolar
  (-100%…+100%). The graph shows the six live motion sources as bars. The
  selected slot summary is in the title row; the footer tab is `MOD`.
- **Long enum values:** the graph header shows the full selected value;
  cells use compact labels (`CATH`, `PING`, `MULTI`). Units are uppercase
  (`MS`, `S`, `DB`). The list view still measures the value column first
  and shrinks its bar or segment meter to fit.
- **Step window:** 16 pads with chevrons at both ends; the labels show
  absolute step numbers (17, 21, …). The page clamps to the pattern length.
  The selected step carries an accent border. On the TRG page a tap selects
  the step instead of toggling it; the chevrons move the selection to the
  first step of the new page.
- **MACH page:** a colour-coded 3×2 browser under a `MACHINE` title, not a
  parameter grid. Six single-line tiles: `BOREAS`, `SAMPLER`, `DRUM`,
  `GRANULAR`, `PHYSICAL` and `FM4`, each with a colour swatch. The selected
  machine is filled with its machine colour; the others keep a dark frame.
  A tap switches the track's machine immediately; the footer's first tab
  and the track badge change. No value popup or two-line description on
  this page, so nothing collides with the footer.
- **Machine subpages:** the first footer tab cycles the machine source
  pages. FM4 has a global algorithm page plus four operator pages; the
  graph title reads `FM4 1/5` … `FM4 OP4 5/5`. The other machines use one
  source page.
- **Granular graph:** sample waveform in grey, a dotted spray band around
  the position, a position line, a grain-size bracket and density-driven
  grain dots. **FM4 graph:** the global page draws four numbered operator
  boxes, carrier inversion and arrows/bus routing; the operator pages draw
  the per-operator ADSR.
- **Physical graph:** a damped Karplus-Strong string wave with a pick
  marker.
- **P-locks:** long-press a step to latch lock-edit. The pad gets a white
  border, the footer shows `LCK05`, and the jog or a focus-cell drag edits
  that step's lock instead of the base value. Locked parameters show
  `NAME*` in LIST and a bottom rule in the grid; the pad keeps a small
  accent dot after the latch is released. Long-press again to leave lock
  mode (the base values return, the dot stays). Long-press the jog clears
  the selected lock. Locks never modify the base value.
