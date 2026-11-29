# Visual references

Notes from the current Elektron manuals (Digitakt II OS 1.17, Digitone II
OS 1.12, Syntakt OS 1.42, Tonverk OS 1.5) and how they shaped the
Michanisma display.

## What the current machines do

- All four use a **128 × 64 white 1-bit OLED** and **eight data-entry
  encoders**. The encoders and the on-screen cells share a spatial map.
- The main sound pages are **2×4 grids of parameter cells** (sometimes
  five columns because the track/level rail takes the first column). A
  cell holds a 12–16 px icon, a 3–4 character label and a value.
- The **AMP page** is the exception: a wide ADSR graph across the top
  (about 80 × 20 px), `ATK DEC SUS REL` labels beneath it, and a bottom row
  of secondary cells (`LEV`, `RSET`, `MODE`, `PAN`, `VOL`) with icons.
- **FLTR page 2** uses base/width response diagrams, envelope delay,
  keytrack and reset cells.
- **Syntakt SYN** is a 2×4 grid of waveform, tempo, spread, mode and detune
  icons; Elektron explicitly markets its “animated icons” as a feature.
- **Tonverk SRC** is a 2×4 grid with sample slot, note, velocity, length
  and probability icons.
- Long enum values are abbreviated in cells; the exact value is shown in
  the page header or while editing.

## What Michanisma adopted

- A **2×4 visual grid as the default** for SRC, FLT, AMP, LFO, LOF, FX,
  SND, REV, DLY and MST.
- A **wide value-driven graph** at the top of every grid page, not a grid
  of generic widgets: ADSR, filter response, LFO shape, scope, sample
  waveform, drum body/pitch, FX, sends, reverb decay, delay taps, limiter.
- **Four focus cells** directly under the graph, mapped to four direct
  encoders. On Android they are draggable touch encoders; the VST3 will
  use four physical-style knobs. The main jog remains the precision/fine
  control and can reach every cell.
- **Four secondary cells** with 12×12 mini knobs/icons and compact values;
  empty slots are dashed boxes.
- A **LIST** secondary view with the old six `NAME | bar | VALUE` rows for
  dense editing, p-locks and utility pages.
- One-bit, stepped, value-driven graphics only. No colour, no gradients,
  no easing.

## What we did not copy

- Eight encoders: four focus encoders plus the main jog is the deliberate
  simplification for a phone-first instrument. The VST3 can add the other
  four later if the workflow demands it.
- A uniform 32×32 widget grid: the wide graph reads better on 128×64 and
  leaves room for four values.
- OP-1 colour and playful illustrations: the cold 1-bit display is the
  identity.
