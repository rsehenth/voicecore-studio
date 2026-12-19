# VoiceCore Studio · Stage 02B

**Professional graphical interface and audio engine integration**
December 19, 2026 · Local delivery for owner evaluation

**Status.** The diagnostic window was replaced by a mixer-style interface built from individual components and native JUCE widgets. The fast suite passes in Release, a real-endpoint GUI ↔ engine smoke test passes, and the Release executable is built. Visual approval, listening tests with a live microphone and Windows display-scaling checks on the owner's monitors are **pending**. Stage 03 was not started.

> Naming note: the brief asked for `RELATORIO-ETAPA-02B.md`. The new documentation policy (English file names, in `docs/reports/`) takes precedence, so this report is `docs/reports/STAGE-02B-REPORT.md`. The three earlier reports were translated and renamed the same way.

## 1. Deliverables

| Deliverable | Location |
|---|---|
| New interface | [src/ui](../../src/ui): `MainView` (layout, engine integration, settings, diagnostics), `Widgets` (meters, faders, knobs, buttons), `Theme` (look and feel, embedded images), `Strings.def`/`Strings` (localization), `Main.cpp` (window) |
| Embedded assets | [assets](../../assets) (23 files, 800 KiB, including the icon resource script), compiled into the executable with `juce_add_binary_data`; design notes in [docs/design](../design/UI-ASSETS.md) |
| Release x64 executable | `out/build/release/VoiceCoreStudio_artefacts/Release/VoiceCore Studio.exe` (5.2 MiB, SHA-256 `73554856706C5C7A101D80898227D68E502E5F485F21FA6531091500A747E049`) |
| Screenshots (real, from the running application) | [docs/screenshots](../screenshots) |
| Integration test | [tests/GuiSmoke.ps1](../../tests/GuiSmoke.ps1) |
| Widget preview tool (not shipped) | [tests/UiPreview.cpp](../../tests/UiPreview.cpp) |
| Translated reports and documentation | [STAGE-01](STAGE-01-REPORT.md), [STAGE-02](STAGE-02-REPORT.md), [STAGE-02H](STAGE-02H-REPORT.md), [VALIDATION](../VALIDATION.md), [README](../../README.md), [AGENTS](../../AGENTS.md), [THIRD_PARTY_NOTICES](../../THIRD_PARTY_NOTICES.md) |
| Knowledge graph of `src/` | `graphify-out/` (graph.html, graph.json, GRAPH_REPORT.md): 759 nodes, 1,208 edges, 46 communities; structural (AST) extraction only, no model tokens spent |

## 2. What the interface contains

| Area | Content | Backed by the engine? |
|---|---|---|
| Header | Logo, preset selector, Settings, engine state LED + text | State: yes. Presets: **no** (disabled, "No preset") |
| Routing bar | Microphone, main output, monitor output, Refresh, Start/Stop | Yes |
| Microphone strip | Peak meter, peak read-out, Mute, input gain fader | Meter, read-out and Mute: yes. Input gain fader: **no** (disabled) |
| Main output strip | Peak meter, peak read-out, Mute, limiter indicator, output fader | Meter, read-out and Mute: yes. Limiter and fader: **no** (disabled) |
| Monitor strip | Fader (−60 … 0 dB), meter, dB read-out, HEADPHONES toggle | Yes (see 3) |
| Timbre | Bass, Mids, Treble, Brightness, Pitch, Formant knobs | **No** (disabled, tooltip explains) |
| Processing | Bass Boost, Compressor, Gate, De-esser, Reverb (LED + knob + read-out) | **No** (disabled, tooltip explains) |
| Footer | Sample rate (48 kHz engine), buffer, CPU, estimated latency, Diagnostics | Yes (buffer = effective main period while running, requested value otherwise) |
| Settings window | Language (en-US / pt-BR), capture channel, requested buffer | Yes; capture channel and buffer locked while the engine runs |
| Diagnostics window | Every line of the old detail panel, plus the status line | Yes (see 5) |

Nothing is simulated: disabled controls show "—" instead of values, and meters only move with the real signal. The two Mute buttons (microphone and output) are two views of the engine's **single** mute stage and stay synchronized; their tooltips say so.

## 3. Monitoring without interrupting the main output

- Idle: HEADPHONES chooses whether the monitor route is opened at Start (requires a physical monitor output; otherwise the message "Select a physical output for the monitor." appears).
- Running with a monitor stream: HEADPHONES silences or restores **only** the monitor stream (gain 0 ↔ fader value; the existing 5 ms ramp avoids clicks). The main output (OBS, Discord…) is untouched. Verified in the smoke test: the engine stays `Motor ativo` and keeps its three streams while toggling.
- Running without a monitor stream: the button is disabled with an explanatory tooltip (the route can only be changed between sessions, as before).
- Stop, or an engine-reported monitor reset, turns monitoring off, as in Stage 02.

## 4. Changes outside `src/ui` (minimal)

| File | Change | Why |
|---|---|---|
| `src/diagnostics/Telemetry.h`, `src/wasapi/Session.cpp` | New `Snapshot::monitorLevel` (peak/RMS of the monitor render block, already computed for the clip counter), reset beside `input`/`output` | The monitor meter must show a real measurement instead of a value derived from other levels |
| `src/devices/Endpoints.h/.cpp` | `routeError()` still returns a message pointer, now one of five shared constants in `routeIssue::`, with English text | Lets the UI localize the messages by pointer comparison. The unit tests only test the pointer for null, so they are unchanged |
| `CMakeLists.txt` | Binary data target, UI sources, `voicecore.rc` for the executable icon, `voicecore_ui_preview` developer target | JUCE's icon converter silently produced no file from the supplied `.ico`, so the official `.ico` is attached through a plain resource script |

The audio thread, queues, WASAPI code and DSP contract were not modified.

## 5. Preserved functionality

| Stage 02 feature | Where it lives now |
|---|---|
| Start / Stop | Start/Stop button (routing bar) |
| Mute | Both MUTE buttons |
| Device selection and refresh | Three combo boxes + Refresh; selection survives refresh and language change |
| Monitor on/off and volume | HEADPHONES button, monitor fader |
| Meters | Three real-time peak meters with clip hold |
| Buffer and capture channel settings | Settings window |
| Diagnostics (capture/main/monitor stream, CPU, MMCSS, memory, latency, per-stream callback percentiles, queues, drift, under/overflows, silence/discarded frames, faults, attempts/recoveries, clips) | Diagnostics window, same lines, translated |
| Error handling (enumeration failure, route errors, failure stage + HRESULT, capture channel hint, monitor reset) | Status text beside the engine LED (tooltip shows it in full) |

## 6. Localization

All user-facing text is in `src/ui/Strings.def` (96 entries, en-US and pt-BR). Route-error messages coming from the engine layer are mapped through the same table. The language selector is in Settings; the switch is applied by a change broadcast to every component, so no restart is needed and the audio is untouched; the choice is stored in the per-user settings file and defaults to the system language on first run. Verified in the smoke test: the language was switched to English **while the engine was running** (status stayed "Engine running", all controls, tooltips, combo placeholders and the Settings and Diagnostics window titles changed) and back to Portuguese. During that test two bugs were found and fixed: the native title of the tool windows did not follow the language, and the language combo box needed the same retrying popup lookup as the device boxes (test-side).

## 7. Performance

Same machine and route for both builds (Release x64, Shure MV6 → Voicemeeter Input, Mute on, no monitor), process CPU from `TotalProcessorTime` over the sampling window, as a percentage of the whole machine (20 logical processors). The previous interface was rebuilt from the staged Stage 02 source for this comparison only (temporary target, removed afterwards). Single run each, so treat differences below ~0.05 percentage points as noise.

| State | Previous diagnostic UI (24 Hz) | New mixer UI (30 Hz) |
|---|---:|---:|
| Stopped, 20 s | 0.211 % CPU · 78 MiB private | **0.102 %** · 100.5 MiB private |
| Running, muted, 45 s | 0.370 % CPU · 84 MiB private | **0.179 %** · 103.2 MiB private |

- CPU roughly halves although the refresh rate rose from 24 to 30 Hz: meters repaint only when the lit segment count changes, labels and footer repaint only when their text changes, and the static artwork is a cached bitmap.
- Private memory grows by about 20 MiB (decoded images, cached meter segments, buffered artwork, extra components). The Stage 01 target of ≤100 MiB refers to the *private working set*, which was not re-measured for the new interface; the earlier private working set was about 32 MiB. Private bytes are shown here as a conservative upper bound.
- Diagnostics text is only built while its window is visible (about 4 Hz).
- Images are decoded once from embedded data; meter segment bitmaps are rescaled once per size and pixel density.
- The diagnostics window reports the engine's own numbers for the smoke run: audio thread 0.65 % of one core, MMCSS active, callback p99 55 µs or less on all three streams, 0 late callbacks, 0 under/overflows, 0 discontinuities, 0 clips ([sample](../screenshots/diagnostics-sample.txt)).
- Latency and stability of the engine are unchanged by design (no audio-thread code was touched). No timed test longer than five minutes was run, in line with the test duration policy; this report makes no long-term stability claim.

## 8. Tests performed

| Test | Result |
|---|---|
| Fast suite, Release (`signal`, `routing`, `drift`, `concurrency`) | 4/4 passed after the engine-layer edits |
| GUI ↔ engine smoke test with real endpoints (`tests/GuiSmoke.ps1`, ≈1 min, Mute on, never audible) | Passed: select Shure MV6 / Voicemeeter Input / Realtek monitor; both Mute buttons synchronize; engine reaches "running" with all three streams (capture 336 frames, main 256, monitor 480); HEADPHONES toggled twice while running without stopping the main output; Diagnostics window content verified; live language switch; Stop |
| Widget rendering (`voicecore_ui_preview`) with synthetic levels at 1× and 2× pixel scale | Meter colors, segment alignment with the dB scale and clip display checked visually (found and fixed a meter/scale misalignment) |
| Resize | 980×640 (minimum), 1182×772 (default) and 1700×1000 captured: no clipped or overlapping controls ([min](../screenshots/03-min-size-980x640.png), [large](../screenshots/04-large-1700x1000.png)) |
| Incremental builds | Whole-project Release build and `VoiceCoreStudio` target rebuilt incrementally throughout; no compiler warnings reported |

No new unit tests were added: the new logic is presentation and wiring, covered by the integration test above, in line with the project testing policy.

## 9. Implemented and pending

**Implemented**

- Full mixer layout, custom `LookAndFeel`, knobs, vertical faders with dB scale, segmented meters, LEDs, icons, logo, window and executable icon, resizable window.
- Real: Start/Stop, device selection/refresh, Mute, headphones monitoring, monitor volume, three meters, buffer and capture channel settings, diagnostics window, error messages, footer values.
- en-US / pt-BR with immediate, persisted switching and an extensible string table.
- Assets embedded in the executable; the application does not read the original assets folder.
- English documentation and reports, updated README, AGENTS.md policies, `.gitignore`.

**Pending**

- Everything that needs DSP: input gain, output fader, limiter, presets, Timbre and Processing knobs (graphics ready, controls disabled).
- Visual approval by the owner, and a listening test with a microphone that delivers signal (the Shure MV6 delivered digital silence in Stage 02H and again here, so meters were only verified with synthetic levels in the preview tool and not with live audio).
- Windows display scaling of 125 %/150 %/200 % on a real monitor: JUCE handles per-monitor DPI and the widgets rescale their bitmaps by physical pixel scale (verified offscreen at 2×), but it was not exercised on a scaled display.
- Settings persistence for buffer and capture channel (only the language is stored).
- Screen-reader/keyboard polish: controls have accessible titles and focus rings, but a full keyboard-only pass was not done.
- No git commit was made (the repository still has no commits; all work is staged/untracked for the owner's review).

## 10. Risks and notes for the owner

- The old Portuguese reports and README were replaced by their English translations. Copies of the originals are kept locally, outside version control, in `out/original-pt-docs/`. The Stage 01 translation was checked section by section (the original's SHA-256, quoted in the Stage 02 report, matched before the file was replaced).
- `docs/VALIDATION.md` keeps the historical 60-minute stability requirements but now opens with a note that timed sessions are limited to five minutes unless the owner approves otherwise.
- Output Mute and microphone Mute being the same switch is a deliberate honesty choice; a separate output mute needs an engine change.
- JUCE is used under AGPL-3.0, as before; the interface graphics come from the owner's asset package and their licensing was not changed or verified here.
