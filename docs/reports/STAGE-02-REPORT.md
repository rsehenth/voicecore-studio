# VoiceCore Studio · Stage 02

> Translated into English from the Portuguese original `RELATORIO-ETAPA-02.md` (Stage 02B documentation policy). Content, figures and file references are unchanged; paths were adjusted to the new `docs/reports/` location. Links into `out/` point to local, git-ignored evidence files.

**Real-time audio engine and routing**
December 19, 2026 · Local delivery for owner evaluation

The native engine, the diagnostic interface and the x64 builds are implemented. The fast suite passes in Debug and Release. Real WASAPI opening and processing took place, muted, on the Windows 11 of this bench. The practical approval of the matrix remains pending.

## Deliverables

| Deliverable | Location |
|---|---|
| Permanent testing policy | [AGENTS.md](../../AGENTS.md) |
| Structure, source and build instructions | [README.md](../../README.md), [CMakeLists.txt](../../CMakeLists.txt) and [CMakePresets.json](../../CMakePresets.json) |
| Release x64 executable | [VoiceCore Studio.exe](../../out/build/release/VoiceCoreStudio_artefacts/Release/VoiceCore%20Studio.exe) |
| Engine, DSP, routes, devices and UI | [src](../../src) |
| Fast tests, benchmark, probe and JUCE reference | [tests](../../tests) |
| License and embedded components | [LICENSE](../../LICENSE), [THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md) and [licenses](../../licenses) |
| Script and practical criteria | [docs/VALIDATION.md](../VALIDATION.md) |

The [Stage 01 report](STAGE-01-REPORT.md) was preserved byte for byte at the time of this delivery. SHA-256 `D485770B3B48B4DC7B5429C1C744E0687699150C0C5714433CC8A9830357AF89` (hash of the original Portuguese file; the file was later translated into English).

## Implementation

- Capture and render enumeration through MMDevice, explicit selection, reopening by the same Windows ID and direction check. The physical or virtual route is selected in the same control. The program uses the endpoints already present.
- WASAPI shared mode by events with `IAudioClient3`. Each endpoint negotiates, per format, the closest supported duration and may fall back to the default shared period. The panel separates frames requested at 48 kHz, the effective period in the endpoint format and the buffer capacity. [WASAPI periods](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient3-getsharedmodeengineperiod)
- Engine decoupled from JUCE. The main render drives production as mono float32 at 48 kHz. Capture accepts a specific channel or the average of the first two. The boundary supports 16/24/32-bit integer PCM and float32. The mono voice occupies the front pair, or the center when the multichannel layout only offers a center.
- Asynchronous sampling by occupancy in the capture and monitor queues, with a 24-tap, 128-phase polyphase FIR. The control seeks a reserve of two relevant periods, with ratio adjustment limited to ±2,000 ppm. The nominal rate of each endpoint is applied separately. The main output receives a fixed conversion when its rate differs from 48 kHz.
- Ramp of approximately 5 ms for a unit amplitude change on mute. A lack of samples exhausts the ramp down to silence and requires a new priming. The monitor has its own queue and gain. It starts off and is disarmed on relevant failures. Recognized virtual endpoints are kept out of the monitor and known feedback routes are blocked.
- Catalog, preparation, recovery attempts and lifecycle stay outside the callbacks. The same WASAPI thread dispatches the capture, render and monitor events in sequence, with MMCSS when available. The three routes keep distinct clock domains. There are preallocated buffers, atomic controls and a bounded snapshot queue, with a separate terminal state.
- Endpoint loss, format change or a prolonged lack of events causes reopening by ID. An isolated monitor failure disarms the monitor without diverting the main output. A failure in capture or in the main output closes the audio session and resumes once available. Windows keeps its default devices. [WASAPI recovery](https://learn.microsoft.com/en-us/windows/win32/coreaudio/recovering-from-an-invalid-device-error)
- The JUCE window shows peak levels, the maximum RMS per block in the publication window, clips, CPU, memory, periods, latency estimate, counters and percentiles. The DSP contract includes preparation, block processing, reset, bypass, parameters, layout, latency and tail.

## Build and tests

| Item | Evidence |
|---|---|
| Build/test platform | Windows 11 Enterprise x64 build 26300, i7-12700KF, 20 logical processors, 31.8 GiB of RAM, Balanced plan |
| Toolchain | MSVC v143 19.44.35227 x64, Windows SDK 10.0.26100.0, CMake 4.2.3-msvc3 and Ninja 1.13.2 |
| JUCE | 9.0.7 · `ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a` · archive verified by SHA-256 `3c9aff1431b167a504db8d1723a535eb6a8179058505eaa619f6043a715a3235` |
| Build policy | Strict C++20, x64, dynamic runtime, Debug/Release and selection by preset/regex. The v143 toolchain was extracted into the workspace from the official packages verified by Microsoft's local catalog. |
| Fast tests | 4/4 Debug and 4/4 Release. Signal integrity, 1 kHz sine in 44.1↔48, PCM conversion, downmix, clipping and mute. Routing, period, overflow, underflow and FIFO refill. 12 combinations of rates and ±100/±300 ppm drift with simulated delay. SPSC transfer of 200,000 values in order. |
| Release interface | Window and characters verified. UI automation verified selection of the Shure MV6, Mute, Start with render at 336 frames and Stop. [Window capture](../../out/ui-release.png) · [GUI session telemetry](../../out/gui-muted-run.log) |
| Binary architecture | PE header `8664` x64 verified with `dumpbin`. SHA-256 `91D77AB2D1FDAB0AAC1CD98F368B1670001A76C13E3E2ABA9C388D259530E745` |

## Performance and stability

### Measured in a synthetic benchmark

Release scenario without a debugger. Each round processed 50,000 blocks of 256 frames after 2,000 warm-up blocks, with 44.1→48 kHz capture, periodic mute and a monitor queue. The times include the synchronous operations of the in-memory model. The audio period equivalent to 256 frames at 48 kHz is **5.333 ms**, calculated.

| Round | p50 (µs) | p95 (µs) | p99 (µs) | Max (µs) | Underflow/overflow |
|---|---:|---:|---:|---:|---:|
| 1 | 5.6 | 6.4 | 7.3 | 112.2 | 0/0 |
| 2 | 5.6 | 6.5 | 7.5 | 120.8 | 0/0 |
| 3 | 5.6 | 6.6 | 7.4 | 123.1 | 0/0 |

Highest p99 of 0.14% and highest peak of 2.31% of the nominal block, calculated from the measured durations. [Benchmark log](../../out/benchmark.log)

### Measured on WASAPI on Windows 11

Short tests, without recording, with the output muted. The p99 uses a QPC histogram with a 5 µs interval. The maximum keeps the observed duration. The table uses the duration of the main render callback, which includes the bridge, DSP and sample writing.

| Route and requested frames | Duration | Effective period capture/main | p50 / p95 / p99 / max (µs) | Underflow / overflow / discontinuity |
|---|---:|---|---|---|
| Shure MV6, 64 | 7.01 s | 336 / 336 | 15 / 25 / 50 / 113.6 | 0 / 0 / 0 |
| Shure MV6, 128 | 7.02 s | 336 / 336 | 15 / 30 / 45 / 52.9 | 0 / 0 / 0 |
| Shure MV6, 256 | 35.04 s | 336 / 336 | 15 / 25 / 45 / 56.7 | 0 / 0 / 0 |
| Shure MV6, 512 | 7.04 s | 480 / 480 | 20 / 35 / 60 / 62.7 | 0 / 0 / 0 |
| Shure MV6 → Voicemeeter Input, 256 | 35.03 s | 336 / 256 | 15 / 25 / 35 / 119.5 | 0 / 0 / 0 |
| Shure MV6 → Voicemeeter Input, Shure monitor, 256 | 35.04 s | 336 / 256 | 10 / 15 / 35 / 140.2 | 0 / 0 / 0 |

All the formats above negotiated 48 kHz. The 64 and 128 requests resulted in 336 frames on this physical route. In the physical test with a nominal 256, p99 and maximum stayed below 1% of the measured period. The audio thread used 0.94% of one core on average in that session. At the end, the probe recorded 2.29 MiB of private bytes and 11.59 MiB of total working set. The GUI with a muted WASAPI session showed 78.2 MiB of private bytes and 80.6 MiB of total working set in one sample. The private working set of the GUI under load remains pending. [Physical probe 256](../../out/probe-physical-256.log), [GUI proof](../../out/gui-smoke.log)

The HyperX Cloud III Wireless refused to open the monitor with `AUDCLNT_E_DEVICE_IN_USE` (`0x8889000a`). The virtual main output remained active. In that short repetition there was one capture underflow. With the monitor on the Shure MV6 at 336 frames, the virtual route operated muted for 35.04 s, with zero underflows and overflows on the monitor. On the Realtek at 480 frames, it ran for 8.05 s, also without underflows or overflows on the monitor. [HyperX probe](../../out/probe-monitor-16.log), [Shure probe](../../out/probe-virtual-shure-256.log), [Realtek probe](../../out/probe-monitor-11.log)

In the unavailable-ID proof, the supervisor made two attempts, kept the outputs closed and ended on the Stop command. The proof used deliberately absent identifiers. Physical hot-plug remains in the matrix. [Recovery probe](../../out/probe-recovery.log)

The shared low-latency JUCE WASAPI reference opened the same Shure endpoints at 48 kHz, with 336 current frames on capture and render. In 25 s it reported 3,574 calls, p50/p95/p99/max of 5/5/10/76 µs in the application callback and one capture xrun. The observed JUCE callback starts after the backend's internal work. The instrumented intervals differ and the end-to-end latency comparison remains pending. [JUCE reference log](../../out/juce-reference-336.log)

### Calculated, estimated and pending

- **Calculated.** 336 frames at 48 kHz correspond to a 7 ms period, 256 to 5.333 ms and 480 to 10 ms. The dry engine operates without effect lookahead. The converters add a delay that depends on the rate and the queues.
- **Estimated.** At the end of the physical test with 256 requested, the reading was 13.48 ms. In the 35 s virtual test, 10.67 ms. The estimate combines values reported by WASAPI, FIFO occupancy and the FIR margin. It varies with the phase of the events and excludes the external consumer.
- **Pending.** Physical measurement by correlation, p95 latency of the monitor and of the consumer, 60 min under load per route, WPR/ETW of allocations and locks, and private working set with the GUI active. The tests performed demonstrate short-duration operation with the local endpoints.

## Limitations and acceptance

- Windows 10 22H2, a second bench, load variation and 60 min tests remain in the validation matrix. Physical removal/reconnection, suspend, format change and the ≤5 s resumption deadline also remain.
- The enumeration identified Voicemeeter and Shure Virtual Audio. The probe fed the Voicemeeter render muted. Reception by OBS/Discord, the VB-CABLE-specific path and the audible signal up to the consumer await the controlled test.
- Loop protection uses IDs, the recognized virtual family and the container when available. Acoustic feedback, external routes and unknown virtual drivers depend on the bench setup. Protection by family is conservative.
- The IDs are the persistent Windows ones and keep the route during recovery. A reinstall may change the ID. The selection is not saved between runs. Changes of output, period and monitor take place between sessions.
- The FIR, the queue capacity and the drift parameters are a vocal baseline. Conversion on hardware outside 48 kHz and the full spectral response remain pending. The build only brings the diagnostic interface, passthrough, mute and the effects contract.
- **Mandatory VST3 gate.** Approve the interoperability licensing between the AGPL-3.0-only host and proprietary plugins before implementing and distributing the host. The check must include permissions or exceptions, when necessary. [Third-party notices](../../THIRD_PARTY_NOTICES.md)

**Acceptance status:** development delivery completed and available for evaluation. Practical completion depends on the real results of the [validation script](../VALIDATION.md) and on the owner's approval.
