# Third-party notices

Michanisma is distributed under GPL-3.0-only. It includes or links the
following third-party components:

- **nlohmann/json** — MIT License. Vendored as `third_party/nlohmann/json.hpp`.
- **libogg** — BSD-style license. Vendored under `third_party/ogg/`
  (see `third_party/ogg/COPYING`).
- **libvorbis / libvorbisenc** — BSD-style license. Vendored under
  `third_party/vorbis/` (see `third_party/vorbis/COPYING`).
- **JUCE** — GPL-3.0-or-later (or commercial). Vendored as a git submodule at
  `third_party/JUCE` for the VST3/standalone frontend. The JUCE license text
  is `third_party/JUCE/LICENSE.md`.
- **Steinberg VST3 SDK** — GPL-3.0-or-later. Bundled by JUCE for the VST3
  build.
- **Oboe** — Apache License 2.0. Consumed as an Android prefab dependency.
- **AndroidX / Jetpack Compose / Material 3** — Apache License 2.0.
- **Gradle** — Apache License 2.0.

The full license texts for the vendored libraries are kept with their source
trees. GPL-3.0-only applies to Michanisma's own source code.
