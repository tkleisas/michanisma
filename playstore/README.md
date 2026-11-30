# Google Play assets

Generated from the current app screenshots with `./playstore/generate.sh`.

## Files

| File | Play Console use |
|---|---|
| `icon-512.png` | App icon, 512×512, 8-bit truecolour, no alpha |
| `feature-graphic-1024x500.png` | Feature graphic, 1024×500 |
| `screenshots/phone/01-overview.png` | Phone screenshot, 1920×1080 |
| `screenshots/phone/02-step-entry.png` | Phone screenshot, 1920×1080 |
| `screenshots/phone/03-parameter-locks.png` | Phone screenshot, 1920×1080 |
| `screenshots/phone/04-midi-setup.png` | Phone screenshot, 1920×1080 |
| `screenshots/phone/05-machines.png` | Phone screenshot, 1920×1080 |
| `screenshots/phone/06-midi-fx.png` | Phone screenshot, 1920×1080 |
| `screenshots/phone/07-triggers.png` | Phone screenshot, 1920×1080 |
| `screenshots/phone/08-themes.png` | Phone screenshot, 1920×1080 |
| `video/michanisma-promo.mp4` | 79-second 1080p promo, captured from the phone |
| `video/michanisma-promo-poster.jpg` | Video poster frame |

All screenshots are 16:9, 8-bit PNG, no transparency.

## Store bundle

Build the Play Store bundle with the release signing environment:

```sh
export MICH_KEYSTORE="$HOME/.android/michanisma-release.jks"
export MICH_KEYSTORE_PASSWORD="$(cat "$HOME/.android/michanisma-release.password")"
export MICH_KEY_ALIAS=michanisma
export MICH_KEY_PASSWORD="$MICH_KEYSTORE_PASSWORD"
./gradlew :app:bundleRelease
```

Output:

```text
app/build/outputs/bundle/release/app-release.aab
app/build/outputs/mapping/release/mapping.txt
```

Upload the `.aab` to Play Console and keep the mapping file for crash
deobfuscation. CI also verifies:

- R8/resource shrinking succeeded
- the AAB is signed
- `bundletool` reports `PAGE_ALIGNMENT_16K`
- a generated universal APK passes `zipalign -c -P 16`
- `libmichanisma.so` LOAD segments are aligned to `0x4000`

## Play Console values

Use `listing.md` for the title, descriptions and contact details, and
`data-safety.md` for the Data safety questionnaire. The privacy policy URL is:

<https://tkleisas.github.io/michanisma/privacy.html>
