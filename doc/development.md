# Building and testing Pronto

See [Release automation](release.md) for installers and tag rules.

## Formats and platforms

The CMake project builds VST3 and Audio Unit on macOS. The processor supports matching mono or stereo input/output layouts.

GitHub Actions builds and tests macOS and Windows x64. Linux has not been validated.

## Build

Requirements:

- CMake 3.24 or newer.
- A C++20 compiler and the development tools for your platform.
- Git and an internet connection for the initial JUCE download, or a local JUCE checkout.
- On macOS, Xcode command-line tools and a macOS SDK.

Run these commands from the repository root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

CMake fetches JUCE **9.0.1** automatically. For a local JUCE checkout, set the path as follows.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPRONTO_JUCE_PATH=/path/to/JUCE
cmake --build build --config Release --parallel
```

Build products are placed under `build/Pronto_artefacts/`. Plugin copying after a successful build is enabled in `CMakeLists.txt`; JUCE may copy the plugin bundles to the platform's plugin directories. Pass `-DPRONTO_INSTALL_LOCAL=OFF` to CMake if you only want local build artefacts.

### Xcode

With full Xcode installed, generate the project from the repository root.

```sh
cmake -S . -B build/xcode -G Xcode
open build/xcode/Pronto.xcodeproj
```

## Tests

An optional smoke test compares the custom filters against JUCE at multiple sample rates and Q values, checks preset recall and switch restoration for fractional host values, renders all three modes at three editor sizes, checks telephone frequency response, channel isolation and reset, and verifies mode routing and the Megaphone controls and Walkie-Talkie squelch timing.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPRONTO_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The editor rendering checks require an environment with GUI support.

## Source layout

- `Source/PluginProcessor.*` — audio processor, parameters and state persistence.
- `Source/PluginEditor.*` — interface layout and parameter attachments.
- `Source/Engines/` — processing for each [speaker mode](audio.md).
- `Source/DSP/` — filters, dynamics, saturation, line noise, horn and squelch effects.
- `Source/PresetManager.*` — factory programs and user presets.
- `Source/FilmstripSlider.h` — reusable image-based slider.
- `Assets/` — embedded backgrounds and controls. See [Interface artwork](interface.md).
- `Tests/` — parameter and editor smoke test.

## License

Copyright (C) 2026 Simone De Angelis.

PRONTO's original source code and project assets are licensed under the **GNU General Public License, version 3 only** (`GPL-3.0-only`). See [LICENSE](../LICENSE) for the full terms. The software is provided without warranty.

Third-party dependencies retain their own copyrights and licenses. In particular, [JUCE 9](https://github.com/juce-framework/JUCE/blob/9.0.1/LICENSE.md) is available under AGPLv3 or a commercial JUCE license. Using its AGPLv3 option also brings the applicable AGPL obligations to the combined build; PRONTO's GPL declaration does not relicense JUCE. GPLv3 and AGPLv3 permit combining their covered works under section 13 of the respective licenses. Preserve the relevant dependency notices when redistributing builds.
