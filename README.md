# VoiceCore Studio

Real-time vocal mixer for Windows, with low-latency processing through native WASAPI and a mixer-style interface built with JUCE.

Official repository: **https://github.com/rsehenth/voicecore-studio**

## Purpose

VoiceCore Studio routes the audio of a selected microphone to a physical or virtual output with low latency and real-time telemetry and, in future stages, a native vocal effects chain and VST3 plugin hosting.

## Currently implemented features (Stage 02 engine + Stage 02B/02C interface)

**Audio engine (Stage 02)**

- Capture and playback endpoint enumeration through MMDevice, with explicit selection and reopening by the persistent Windows ID.
- WASAPI capture and playback in shared mode by events (`IAudioClient3`), with format negotiation, effective period and fallback to the default shared period.
- Mono float32 engine at 48 kHz with an approximately 5 ms mute ramp and dry passthrough (no effect processing).
- Conversion of channels and of integer PCM (16/24/32-bit) and float32 formats, including downmix and voice channel mapping.
- Preallocated SPSC queues with rate conversion and drift correction by asynchronous resampling.
- Main output and an optional local monitor on a distinct physical endpoint, with independent gain; the monitor starts off and is disarmed on failures.
- Blocking of known feedback routes on virtual devices and use of a virtual output for applications such as OBS Studio.
- Peak, RMS and clipping measurement; telemetry of callbacks, queues, drift, underflows, overflows, discontinuities, CPU and memory.
- Endpoint supervision with recovery attempts by ID, with no automatic device switching and no automatic monitor re-enabling.
- DSP node contract for future stages (preparation, per-block processing, reset, bypass, parameters, latency and tail).

**Interface (Stage 02B)**

- Mixer window with header (logo, preset selector, settings, engine state), routing bar (microphone, main output, monitor output, refresh, Start/Stop), microphone / main output / monitor channel strips (vertical faders, segmented meters, Mute and HEADPHONES buttons), Timbre and Processing sections, and a footer (sample rate, buffer, CPU, latency, diagnostics).
- Real controls: Start/Stop, device selection, Mute, headphones monitoring (silences only the monitor stream while running, never the main output), monitor volume fader, live peak meters for input, output and monitor, capture channel and buffer settings (in Settings), diagnostics window with every telemetry value of the previous interface.
- Controls without an engine implementation (input gain, output fader, limiter, presets, Timbre and Processing knobs) are drawn but **disabled** and explained by tooltips; nothing is simulated.
- English (en-US) and Brazilian Portuguese (pt-BR) with a language selector in Settings; the change is immediate, does not touch the audio and is persisted.
- Settings persistence in the per-user XML file (`%APPDATA%\VoiceCore Studio\VoiceCore Studio.settings`): microphone, main output, monitor output, monitor volume, requested buffer, capture channel and interface language. Restoring settings never starts the engine and never enables monitoring; monitoring always starts off and is armed explicitly.
- Keyboard and accessibility polish: visible focus rings, Escape closes tool windows, focus moves into Settings and Diagnostics when opened, and enabled and disabled controls explain themselves through tooltips.
- Custom `LookAndFeel`, images embedded in the executable, buffered static artwork, resizable window.

> The effect bypass does not exist as an interface control because the effects chain of Stage 03 has not been implemented yet. The current path is dry passthrough with a ramped mute.

## Planned features (not implemented)

- **Native effects** (Stage 03): Gain, Noise Gate, EQ/Bass Boost/Brightness, Pitch/Formant, De-esser, Compressor, Reverb, Limiter and calibrated meters. The interface already reserves their controls.
- **Presets and rack expansion** (later stages), including per-node bypass, latency compensation and versioned persistence.
- **VST3 hosting** (future stage, subject to licensing and interoperability approval) — not available yet.
- Validated support for Waves plugins (depends on its own matrix per version and system) — not available.
- Packaging and distribution of the final product.

## Technology stack

- Strict C++20
- Native WASAPI (shared mode by events) and COM/MMDevice
- JUCE 9.0.7 (graphical interface and I/O reference)
- CMake ≥ 3.26 with presets and Ninja
- MSVC v143 x64 (Visual Studio Build Tools 2022)
- Tests through CTest, our own benchmark/probe tools and a UI Automation smoke script

## System requirements

**Running**

- Windows 11 x64 (Windows 10 22H2 x64 is planned in the matrix, with validation pending for a later stage)
- Visual C++ x64 runtime
- One or more active WASAPI audio endpoints (physical microphone and physical or virtual output)
- For OBS Studio integration: a compatible virtual device pair already installed (for example Voicemeeter or VB-CABLE)

**Building**

- Windows x64 with MSVC v143 (`x64/x86`) and the Windows SDK
- CMake ≥ 3.26 and Ninja in the `PATH`
- Network access on the first configuration, so CMake can download and verify the JUCE archive pinned by SHA-256

## Building

In an x64 developer terminal with the toolchain configured:

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release

cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

For engine iteration after configuring Debug:

```powershell
cmake --build --preset quick-build
ctest --preset quick -R 'voicecore\.(signal|drift)'
```

Support tools (built separately and excluded from the default build):

```powershell
cmake --build --preset benchmark
cmake --build --preset juce-reference
cmake --build --preset release --target voicecore_ui_preview
.\out\build\release\voicecore_benchmark.exe
.\out\build\release\voicecore_wasapi_probe.exe --list
.\out\build\release\voicecore_juce_reference.exe --list
.\out\build\release\voicecore_ui_preview.exe preview.png 2
.\out\build\release\voicecore_ui_preview.exe full-150.png 1.5 full 1180 740
```

`voicecore_ui_preview` renders the reusable widgets offscreen with synthetic levels, or the full mixer window with `full [width height]`, at a chosen physical pixel scale (never part of the product), to check meters, layout and pixel scaling:

The GUI ↔ engine smoke test drives the real window through UI Automation with real endpoints (it keeps Mute on, so nothing is audible; it takes about one minute and expects the default device names of the owner's bench, adjustable by parameters):

```powershell
.\tests\GuiSmoke.ps1 -Mic 'Microfone (Shure MV6)' -Main 'Voicemeeter Input (VB-Audio Voicemeeter VAIO) [virtual]' -Monitor 'Alto-falantes (Realtek(R) Audio)'
```

The Release executable is generated at:

`out/build/release/VoiceCoreStudio_artefacts/Release/VoiceCore Studio.exe`

See the [validation script](docs/VALIDATION.md) for the manual tests. Long tests and benchmarks are not part of the fast suite; timed sessions are capped at five minutes, and any longer session requires the owner's explicit approval (see [AGENTS.md](AGENTS.md)).

## Project layout

| Path | Content |
|---|---|
| `src/engine`, `src/routing`, `src/dsp` | Real-time engine, queues, rate conversion, DSP node contract |
| `src/wasapi`, `src/devices`, `src/diagnostics` | WASAPI streams and session, endpoint catalog, telemetry |
| `src/ui` | Interface: `MainView` (mixer and engine integration), `Settings` (per-user audio and language storage), `Widgets`, `Theme` (look and feel, embedded images), `Strings.def`/`Strings` (localization) |
| `assets/` | Interface graphics embedded into the executable (`branding`, `controls`, `indicators`, `icons`) |
| `docs/design` | Visual concept and asset notes |
| `docs/reports` | Stage reports (English) |
| `docs/screenshots` | Real screenshots of the interface |
| `tests` | Fast tests, benchmark, WASAPI probe, JUCE reference, UI preview and GUI smoke script |

## Localization

Every user-facing string lives in `src/ui/Strings.def` as `VC_STR(id, en-US, pt-BR)`. To add a language, add a column to each entry and one `Language` entry in `src/ui/Strings.cpp`. The language is chosen in Settings, applies immediately and is stored in the per-user settings file.

## Licensing

The project is distributed under **AGPL-3.0-only** (see [LICENSE](LICENSE)). JUCE 9.0.7 is embedded under the AGPL option; the applicable third-party notices and license texts are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and in the [licenses](licenses) folder.

Hosting proprietary VST3 plugins requires prior licensing and interoperability analysis between the AGPL host and the plugins; it must not be announced as a completed feature.

## Documentation and reports

All documentation is written in English (see [AGENTS.md](AGENTS.md)).

- [Stage 01 report](docs/reports/STAGE-01-REPORT.md)
- [Stage 02 report](docs/reports/STAGE-02-REPORT.md)
- [Stage 02H report](docs/reports/STAGE-02H-REPORT.md) — complementary validation
- [Stage 02B report](docs/reports/STAGE-02B-REPORT.md) — professional interface
- [Stage 02C report](docs/reports/STAGE-02C-REPORT.md) — final Stage 02B refinement
- [Validation script](docs/VALIDATION.md)
- [Interface assets and design notes](docs/design/UI-ASSETS.md)
- [Testing, duration, documentation and localization policies](AGENTS.md)

## Roadmap summary

| Stage | Content | Status |
|---|---|---|
| 01 | Technical audit, architecture and planning | Completed |
| 02 | Real-time audio engine, WASAPI, passthrough, mute, meters, monitor and virtual route | Implemented; complementary validation under owner evaluation |
| 02B | Professional graphical interface, engine integration, en-US/pt-BR localization | Implemented; awaiting owner visual approval |
| 02C | Stage 02B final refinement: settings persistence, DPI/layout, keyboard/tooltips, memory measurement, documentation and Git review | Implemented; awaiting owner approval |
| 03 | Native effects and vocal chain | Planned — not started |
| 04+ | Presets, rack expansion, VST3 hosting (subject to licensing) and packaging | Planned — not started |

## Current development status

Stage 02 is implemented, with Debug/Release builds, the fast suite passing and synthetic and short-duration measurements recorded in the [Stage 02 report](docs/reports/STAGE-02-REPORT.md); the complementary validation (Stage 02H) is in the [Stage 02H report](docs/reports/STAGE-02H-REPORT.md), including the open items that depend on the owner and on bench conditions. Stage 02B replaced the diagnostic window with the mixer interface; see the [Stage 02B report](docs/reports/STAGE-02B-REPORT.md).

Stage 02C finished the Stage 02B refinement (settings persistence, layout/DPI checks, keyboard/tooltip/state review, memory measurement, documentation policy and Git review); see the [Stage 02C report](docs/reports/STAGE-02C-REPORT.md). Stage 03 has not been started and awaits the owner's express approval.
