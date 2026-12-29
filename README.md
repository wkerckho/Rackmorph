# RackMorph

*Automation made easy*: a channel strip that morphs between sounds along its own timeline, by Achtpoot Audio.

Instead of drawing dozens of automation lanes, set up to eight complete channel strips and sequence or blend between them.

* **Eight slots**, each with a filter, a four-band EQ, compressor, drive (console, tape or tube), width, mono bass, pan and a mixer with a fader.
* **A DAW-synced timeline** with step, linear and curved transitions, section markers and per-section locks.
* **Seven shared effect buses**: two delays, two reverbs, modulation, a parallel compressor and a parallel saturator.

![RackMorph](docs/manual/images/01-overview.png)

## Download

Ready-made builds for Windows and macOS are on the [releases page](https://github.com/wkerckho/Rackmorph/releases). Installation is described in [the manual](docs/manual/02-installation-and-quick-start.md).

Requirements: 64-bit Windows, or macOS 10.15 or newer; a host with stereo tracks. Formats: VST3 and standalone, plus Audio Unit on macOS. The macOS builds are not notarised, so clear the quarantine flag after copying them:

```sh
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/RackMorph.vst3 ~/Library/Audio/Plug-Ins/Components/RackMorph.component
```

## Documentation

* [User manual](docs/manual/README.md) (Markdown, with a PDF build: `./docs/build-manual.ps1`).
* [Making a release](RELEASING.md).

## Building

You need CMake 3.22 or newer, a C++20 compiler, git, and an internet connection for the first configure (JUCE is fetched with CMake's `FetchContent`). On Windows use Visual Studio 2022 or newer with *Desktop development with C++*; on macOS the Xcode command line tools.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target RackMorph_VST3 RackMorph_Standalone
```

On macOS add the `RackMorph_AU` target, and `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` to the configure step for a universal binary. The results are in `build/RackMorph_artefacts/Release/`.

### Tests and tools

```sh
cmake --build build --config Release --target RackMorphSelfTest RackMorphSnapshot
ctest --test-dir build -C Release --output-on-failure
```

| target | what it does |
| --- | --- |
| `RackMorphSelfTest` | Headless checks of the DSP, the timeline and the saved state. |
| `RackMorphSnapshot` | Renders the editor to the [screenshots of the manual](docs/manual/images/README.md). |

## Licence

The source code is [MIT](LICENSE). The binaries are built with JUCE and are therefore distributed under the AGPLv3. See [THIRD_PARTY.md](THIRD_PARTY.md).

VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc.
