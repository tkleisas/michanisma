# Releases

Michanisma uses GitHub Actions for CI and tagged releases.

## Workflows

`.github/workflows/ci.yml` runs on pushes to `main`, pull requests and `v*`
tags:

- **Host** builds with CMake on Ubuntu 22.04 (glibc 2.35), runs the 27
  CTest checks, renders a smoke frame, and packages
  `michanisma-<version>-linux-x86_64.tar.gz`.
- **Android** runs the JVM unit tests, builds debug and release APKs, checks
  the release signature on tags, and packages both APKs.
- **VST3** builds the JUCE plugin and standalone on Ubuntu 22.04, runs the
  headless processor check and packages the Linux VST3.
- **Release** runs only for `v*` tags, waits for all jobs, and publishes the
  artifacts with generated release notes.

## Signing

Release APKs use a dedicated RSA-4096 key. The keystore is not stored in the
repository. CI reads four repository secrets:

- `ANDROID_KEYSTORE_BASE64` — base64 of the PKCS#12 keystore
- `ANDROID_KEYSTORE_PASSWORD`
- `ANDROID_KEY_ALIAS`
- `ANDROID_KEY_PASSWORD`

Without these variables a local `assembleRelease` falls back to the Android
debug key so it remains installable for testing. To reproduce a signed
release locally:

```sh
export MICH_KEYSTORE="$HOME/.android/michanisma-release.jks"
export MICH_KEYSTORE_PASSWORD="$(cat "$HOME/.android/michanisma-release.password")"
export MICH_KEY_ALIAS=michanisma
export MICH_KEY_PASSWORD="$MICH_KEYSTORE_PASSWORD"
./gradlew :app:assembleRelease
```

Keep the keystore and password outside the repository. Losing the key means
future APKs cannot update an existing installation without an uninstall.

## Versioning

- `scripts/version.sh` is the only version resolver. It uses the exact
  `v*` tag, otherwise `git describe`, and falls back to `VERSION` only when
  the source has no git metadata.
- CMake generates `mich/version.hpp` from it; the UI and VST3 use that.
- Gradle uses the same script for `versionName` and derives `versionCode`
  as `major*10000 + minor*100 + patch`.
- Each release is tagged `v<version>`, for example `v0.3.1`. CI checks out
  full history/tags so the tag is visible to the build.
