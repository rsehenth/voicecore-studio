# Third-party notices

The VoiceCore Studio code is distributed under AGPL-3.0-only. The application embeds JUCE 9.0.7 modules at commit `ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a`, under the AGPLv3 option. The modules in the application build are `juce_gui_basics`, `juce_graphics`, `juce_events`, `juce_data_structures` and `juce_core`. The standalone reference tool also uses `juce_audio_devices` and `juce_audio_basics`. [JUCE notice](licenses/JUCE.md) · [SBOM of the pinned commit](https://github.com/juce-framework/JUCE/blob/ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a/JUCE.spdx.json)

| Component compiled through the modules | JUCE inventory version | License and preserved notice |
|---|---|---|
| zlib | 1.3.2 | [Zlib](licenses/zlib.txt) |
| HarfBuzz | 15.0.0 | [MIT-Modern-Variant](licenses/HarfBuzz.txt) |
| SheenBidi | 2.9.0 | [Apache-2.0](licenses/SheenBidi.txt) |
| LunaSVG | 3.5.0 | [MIT](licenses/LunaSVG.txt) |
| PlutoVG | 1.3.2 | [MIT](licenses/PlutoVG.txt) |
| libpng | 1.6.58 | [libpng-2.0](licenses/libpng.txt) |
| IJG JPEG | 10.0 | [IJG](licenses/IJG.txt) |
| libwebp | 1.6.0 | [BSD-3-Clause](licenses/libwebp.txt) and [patent grant](licenses/libwebp-PATENTS.txt) |

This software is based in part on the work of the Independent JPEG Group.

The binary uses the Windows system libraries and the dynamic Visual C++ runtime. The toolchain and SDK follow Microsoft's terms. Virtual cables, OBS and other consumers are external software, obtained and configured by the owner. The corresponding VoiceCore source is in this directory. CMake contains the immutable reference and the hash of JUCE. [Visual C++ redistribution](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files/)

The interface graphics in `assets/` (logo, knobs, faders, indicators and icons) come from the VoiceCore Studio UI asset package supplied by the project owner.

**Mandatory open item before implementing and distributing the VST3 host:** validate the licensing for interoperating with proprietary plugins with the AGPL-3.0-only host, including any permissions or exceptions and the holders able to grant them. The SDK and the plugins have their own conditions. Record the decision and the evidence before authorizing that stage.
