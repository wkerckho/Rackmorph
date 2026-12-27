# Licensing and third-party material

## This project

The source code and documentation are released under the [MIT License](LICENSE).

## Binaries

The binaries are built with [JUCE](https://juce.com), which is used here under the [GNU AGPLv3](https://www.gnu.org/licenses/agpl-3.0.html). **Distributed binaries are therefore covered by the AGPLv3 as a whole.** The corresponding source is this repository, at the tag of the release. The MIT License keeps applying to this project's own source files.

## Libraries (fetched at build time)

| Library | Licence | Used for |
| --- | --- | --- |
| [JUCE 8](https://github.com/juce-framework/JUCE) | AGPLv3 (or a commercial JUCE licence) | plug-in framework |
| [VST 3 SDK](https://github.com/steinbergmedia/vst3sdk) (bundled with JUCE) | MIT | VST3 format |
| [AudioUnitSDK](https://github.com/apple/AudioUnitSDK) (bundled with JUCE) | Apache 2.0 | Audio Unit format (macOS) |

JUCE itself includes further components (zlib, libpng, jpeglib, HarfBuzz and others) under permissive licences; see JUCE's `LICENSE.md`.

## Trademarks

VST is a registered trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc.
