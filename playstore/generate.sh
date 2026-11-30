#!/usr/bin/env bash
# Regenerate Google Play store graphics from docs/screenshot-*.png.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
OUT=playstore
FONT_MONO=/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf
FONT_SANS=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
BG='#08080f'
INK='#f4f1e8'
DIM='#8e96aa'
CYAN='#57e8ff'
GREEN='#5dff7a'
YELLOW='#ffe45a'
RED='#ff4d5a'
GOLD='#ffc94d'
PURPLE='#b57bff'

# 512x512 Play icon, no alpha.
convert -size 512x512 "xc:${BG}" \
    -fill "$INK" -draw 'rectangle 96,133 134,379' \
    -fill "$INK" -draw 'rectangle 180,95 218,379' \
    -fill "$INK" -draw 'rectangle 265,171 303,379' \
    -fill "$INK" -draw 'rectangle 351,114 389,361' \
    -fill "$CYAN" -draw 'rectangle 96,414 416,428' \
    -alpha on -channel A -evaluate set 100% +channel \
    -depth 8 PNG32:"$OUT/icon-512.png"

# 1024x500 feature graphic.
convert -size 1024x500 "xc:${BG}" \
    -fill "$CYAN" -draw 'rectangle 0,0 1024,4' \
    -fill "$PURPLE" -draw 'rectangle 0,496 1024,500' \
    -font "$FONT_MONO" -pointsize 58 -fill "$INK" -annotate +70+140 'MICHANISMA' \
    -pointsize 23 -fill "$CYAN" -annotate +72+190 '8-TRACK GROOVEBOX' \
    -font "$FONT_SANS" -pointsize 19 -fill "$DIM" -annotate +72+230 'Six machines. One 128x64 screen.' \
    -pointsize 18 -fill "$GOLD" -annotate +72+286 'ANDROID  +  VST3' \
    -pointsize 15 -fill "$DIM" -annotate +72+320 'Free software. GPL-3.0-only.' \
    \( docs/screenshot-android.png -resize 560x252! \
       -bordercolor '#333a4c' -border 3 \) \
    -geometry +430+124 -composite \
    -type TrueColor -depth 8 -alpha off \
    PNG24:"$OUT/feature-graphic-1024x500.png"

make_shot() {
    local src="$1" name="$2" caption="$3" sub="$4" accent="$5"
    convert -size 1920x1080 "xc:${BG}" \
        -fill "$accent" -draw 'rectangle 0,0 1920,6' \
        -font "$FONT_MONO" -pointsize 30 -fill "$accent" -annotate +70+80 "$caption" \
        -font "$FONT_SANS" -pointsize 19 -fill "$DIM" -annotate +72+118 "$sub" \
        -fill '#141414' -draw 'rectangle 150,170 1770,910' \
        \( "$src" -bordercolor '#333a4c' -border 3 \) \
        -geometry +160+180 -composite \
        -font "$FONT_MONO" -pointsize 17 -fill "$INK" -annotate +70+1004 'MICHANISMA' \
        -font "$FONT_SANS" -pointsize 15 -fill "$DIM" -annotate +70+1034 'Eight-track groovebox' \
        -font "$FONT_MONO" -pointsize 15 -fill "$DIM" -annotate +1490+1004 'tkleisas.github.io/michanisma' \
        -type TrueColor -depth 8 -alpha off \
        PNG24:"$OUT/screenshots/phone/$name"
}

make_shot docs/screenshot-android.png 01-overview.png '8-TRACK GROOVEBOX' 'Four voices per track. Six machines.' "$CYAN"
make_shot docs/screenshot-step-record.png 02-step-entry.png 'STEP ENTRY' 'Play a note. It lands on the armed step.' "$GREEN"
make_shot docs/screenshot-plock.png 03-parameter-locks.png 'PARAMETER LOCKS' 'Per-step values, applied sample-accurately.' "$YELLOW"
make_shot docs/screenshot-midi.png 04-midi-setup.png 'MIDI SETUP' 'Cable, virtual and Bluetooth LE ports.' "$GOLD"
make_shot docs/screenshot-machines.png 05-machines.png 'SIX MACHINES' 'Boreas, sampler, drum, granular, physical and FM4.' "$PURPLE"
make_shot docs/screenshot-mfx.png 06-midi-fx.png 'MIDI FX' 'Arpeggiator, chord memory and pitch, per track.' "$RED"
make_shot docs/screenshot-trig.png 07-triggers.png 'TRIGGERS & SWING' 'Probability, ratchets, velocity and swing.' "$CYAN"
make_shot docs/screenshot-themes.png 08-themes.png 'THREE THEMES' 'White, red, phosphor green, or the 16-colour palette.' "$GREEN"

# Web copies used by the GitHub Pages site.
mkdir -p docs/assets
cp "$OUT/icon-512.png" docs/assets/michanisma-icon.png
cp "$OUT/feature-graphic-1024x500.png" docs/assets/playstore-feature.png
cp docs/screenshot-android.png docs/assets/hero-android.png
cp "$OUT/screenshots/phone/01-overview.png" docs/assets/store-overview.png
cp "$OUT/screenshots/phone/02-step-entry.png" docs/assets/store-step.png
cp "$OUT/screenshots/phone/04-midi-setup.png" docs/assets/store-midi.png
cp "$OUT/screenshots/phone/08-themes.png" docs/assets/store-themes.png
