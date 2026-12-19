# VoiceCore Studio · Stage 02H

> Translated into English from the Portuguese original `RELATORIO-ETAPA-02H.md` (Stage 02B documentation policy). Content, figures and file references are unchanged; paths were adjusted to the new `docs/reports/` location. Quoted Windows and application strings (device names such as "Fones de ouvido", the Portuguese interface texts and the OBS profile name "Sem nome") are kept in their original language because they are the literal names observed on the bench.

**Complementary validation of the audio engine**
December 19, 2026 · Partial result with owner-side open items

**Status.** The objective short-duration tests, the fast suite, the synthetic benchmark, the analysis of the monitoring and the investigation of `AUDCLNT_E_DEVICE_IN_USE` were completed. The audible signal of the Shure MV6 could not be validated because the device delivers digital silence on Windows; the owner chose to leave the open items for later. The prolonged test was stopped at the owner's request after **12 min 03 s** of active session, with OBS active during the first **4 min 07 s**. No audio engine code was changed and Stage 03 was not started.

## Bench environment

| Item | Observed value |
|---|---|
| System | Windows 11 Enterprise x64, build 10.0.26300 |
| Processor / memory | Intel Core i7-12700KF, 12 physical cores, 20 logical, 31.8 GiB of RAM |
| Video | NVIDIA GeForce RTX 3080 Ti |
| Executable | `out/build/release/VoiceCoreStudio_artefacts/Release/VoiceCore Studio.exe` (Release x64) |
| OBS Studio | 33.0.3, obs-websocket 5.7.6, installed in `C:\Program Files\obs-studio` |
| Voicemeeter | Voicemeeter Banana running (`voicemeeterpro`), existing configuration unchanged |
| Other applications | MOTIV Mix 1.10.1.31 installed and stopped; no third-party test application was force-closed |
| Relevant endpoints | `Microfone (Shure MV6)` (capture), `Fones de ouvido (Shure MV6)` (render), `Fones de ouvido (HyperX Cloud III Wireless)` (capture and render), `Voicemeeter Input` (render), `Voicemeeter Out A1` and `Voicemeeter Out B1` (capture), `MOTIV Mix Virtual Input/Output`, `Alto-falantes (Realtek(R) Audio)` |

The OBS configuration was backed up before the tests and restored at the end (profile `Sem nome`, collection `Sem nome`, WebSocket disabled as originally). The temporary local test recordings were deleted and not published.

## 1. Audible signal validation

### Executed

- **Real session of the Release x64 application**: selection of `Microfone (Shure MV6)` as capture, `Voicemeeter Input (VB-Audio Voicemeeter VAIO) [virtual]` as main output, average channel 1/2, requested period of 256 frames, monitor off and mute started **Off**. The session ran for 30 s with telemetry collected every 0.5 s and screenshots at t=4 s, 21 s and 26 s.
  - Effective periods: capture **336 frames / 7.00 ms / buffer 738**; main output **256 frames / 5.33 ms / buffer 562**; 48 kHz on both endpoints.
  - Accumulated callbacks: capture p50/p95/p99/max **10/20/25/104.1 µs** (0.5% of the period at p99); main **20/35/45/117.8 µs** (1.0% at p99); zero deadline misses.
  - Final counters: **0 underflows, 0 overflows, 0 discontinuities, 0 render failures, 0 attempts/resumptions, 0 clips, 0 discarded frames**. 1,280 silence frames were inserted during priming.
  - Process CPU in the last sample: 0.62%; audio thread: 0.87% of one core (accumulated average); private memory 89.5 MiB.
- **Mute control in the interface**: short 12 s test with interface automation: initial state confirmed **Off**, automatic switch to **On** at t=3.18 s (confirmed) and return to **Off** at t=8.07 s (confirmed), with no session failures. [Log](../../out/02h-ui-mute.log) · [Events](../../out/02h-ui-mute.log.events.txt) · [Off screenshot](../../out/02h-ui-mute-off.png) · [On screenshot](../../out/02h-ui-mute-on.png)
- **Microphone diagnosis**: direct capture of the Shure MV6 through DirectShow (`ffmpeg -f dshow`, 3 s, 44.1 kHz stereo) resulted in `mean_volume: -91.0 dB` and `max_volume: -90.3 dB`, close to the 16-bit LSB, that is, digital silence. In VoiceCore the meters remained at **Peak -inf dBFS / RMS -inf dBFS** in all samples, with `0 clips`, both with mute Off and after mute was engaged. The corresponding OBS recording was also digital silence (`mean_volume` and `max_volume` of -91.0 dB). The silence is therefore **upstream of VoiceCore**.

### Not executed / pending

- Real audible validation: response when speaking into the microphone, meter level with signal, absence of perceived clipping, pops and distortion, and audible confirmation of mute. The owner reported being unable to speak into the microphone at the time and later chose to leave the test pending.
- Because the Shure MV6 delivered digital silence, it was not possible to confirm whether the device's physical/software mute is active or whether there is other conditioning in the Shure driver/application. Checking the physical state of the MV6 depends on the owner.
- **Bypass**: Stage 02 has no effect bypass control because there is no effects chain implemented yet. The current path is dry passthrough with a mute ramp. The integrity of the dry pass is covered by the deterministic tests (`signal`: exact dry path, ramp, meter calibration and mute), but audible confirmation of the dry pass with a real signal remains pending.

## 2. OBS Studio integration

### Executed

- A temporary profile and collection were created in OBS (backup of the existing configuration beforehand and restoration at the end), with **a single** `wasapi_input_capture` source pointing to `Voicemeeter Out A1 (VB-Audio Voicemeeter VAIO)`, initialized at **48,000 Hz**. [OBS log of the signal test](../../out/02h-obs-signal-log.txt)
- Test route: `Microfone (Shure MV6)` → VoiceCore Studio (capture) → `Voicemeeter Input` (VoiceCore render) → Voicemeeter Bus A1 → `Voicemeeter Out A1` (OBS capture).
- The existing Voicemeeter configuration was only read: the physical microphone appears at `InputDev index='1'` (Shure MV6), routed to bus B1 (`busa='0' busb='1'`); virtual strip 4 (Voicemeeter Input) is routed to A1 (`busa='1'`). By choosing `Voicemeeter Out A1` in OBS, the test source does not include the direct path of the physical microphone that Voicemeeter keeps on B1. No Voicemeeter configuration was changed.
- A **local recording** was made without public streaming: an MKV file of **36.87 s**, with H.264 video and AAC 48 kHz stereo audio, ended normally by OBS. [Signal log](../../out/02h-obs-signal-log.txt) · [Session telemetry](../../out/02h-signal-obs-gui.log) · [App screenshots](../../out/02h-signal-t4.png), [mute](../../out/02h-signal-t21-mute.png), [final](../../out/02h-signal-t26.png)
- The local test recording was analyzed and then deleted; no recording file was published.

### Not executed / pending

- Empirical confirmation that OBS receives **a single copy of the voice** and that there is no duplication/feedback: the recording was digital silence (-91 dB) because the microphone delivered no signal. The analysis of the Voicemeeter configuration indicates a single path through A1, but confirmation with speech depends on the owner.
- Repetition with other consumers (Discord/Mic Test, a third application) is not in the scope of this round and remains in the validation matrix.

## 3. Monitoring and `AUDCLNT_E_DEVICE_IN_USE`

### Executed

- **Reproduction of the error**: with the HyperX Cloud III Wireless as **main output** (`HyperX render`) and the Shure MV6 as capture, opening failed with `AUDCLNT_E_DEVICE_IN_USE` (`0x8889000a`) at the main output stage for **64, 256 and 512 frames**. [Log](../../out/02h-hyperx-main.log)
- **HyperX capture endpoint**: `Microfone (HyperX Cloud III Wireless)` → `Alto-falantes (Realtek(R) Audio)` opened normally (48 kHz, 480 frames / 10 ms / buffer 1056), with **0 underflows/overflows** in 6 s. [Log](../../out/02h-hyperx-capture.log) This indicates that the problem is in the HyperX **render** endpoint, not in the whole headset.
- **Evidence of use by another application**: Voicemeeter Banana is running and its existing configuration lists `Fones de ouvido (HyperX Cloud III Wireless)` as `OutputDev index='1'` (output A1). It was not possible to confirm the internal occupancy mode without interfering with Voicemeeter; there was no forced shutdown and no change to global Windows settings.
- **Monitor isolation**: route Shure MV6 → Voicemeeter Input with the HyperX monitor and period 256 ran for 10.05 s; the main output remained active with 1,994 render callbacks, p50/p95/p99/max of **15/25/40/96 µs**, **0 underflows, 0 overflows, 0 discontinuities**, while the monitor was disarmed (`monitor_reset=1`, `monitor_hr=0x8889000a`). [Log](../../out/02h-hyperx-monitor.log)
- **Positive monitor control**: the same route with the monitor on `Fones de ouvido (Shure MV6)` opened the monitor (48 kHz, 336 frames / 7 ms / buffer 738) and ran for 8.06 s with **0 underflows/overflows** on the monitor. [Log](../../out/02h-shure-monitor.log)
- **Monitor off by default**: verified in the code (the checkbox starts unchecked and the route only includes the monitor when it is checked) and in the interface screenshots, where the monitor field remains at "Selecionar saída física distinta" and the "Ativar monitor ao iniciar" box is not checked. [Screenshot](../../out/02h-signal-t4.png)
- Physical and virtual routes without a monitor kept working: Shure → Shure headphones (10 s, 1,418 callbacks, p99 40 µs, 0 under/over) and Shure → Voicemeeter Input (8 s, 1,589 callbacks, p99 35 µs, 0 under/over). [Physical](../../out/02h-shure-physical.log) · [Virtual](../../out/02h-shure-virtual.log)

### Diagnosis and fix

- Probable cause: the HyperX render endpoint is occupied by another application (Voicemeeter, which uses it as output A1). There is no indication of incompatibility with the negotiated period, since 64, 256 and 512 frames fail with the same error and the capture of the same device opens normally.
- **Required fix**: none in VoiceCore. The monitor was disarmed without interrupting the main output, as required. Freeing the HyperX (changing Voicemeeter's A1 output or closing the application that occupies it) is the owner's decision and was not done in this stage.

## 4. Device recovery

### Executed

- Probe with deliberately absent identifiers (`--unavailable`): `missing_endpoint_retries=2 no_fallback=1 stopped=1`, with no opening of alternative devices and a clean shutdown on the Stop command. [Log](../../out/02h-unavailable.log)
- The review of the failure flow confirms that the session closes the route, stays in recovery on the selected IDs and does not automatically switch endpoints; the monitor is disarmed on failure.

### Not executed / pending

- Physical disconnection and reconnection of the Shure MV6 microphone, measurement of the resumption time (target ≤5 s), verification of silence during the absence, preservation of the selected output and absence of redirections with real endpoints. The owner chose to leave the test pending; disabling/re-enabling the device in Windows was not used to simulate the event.

## 5. Stability and performance

### Fast suite and synthetic benchmark

- Fast suite: **4/4 in Release** and **4/4 in Debug** (`signal`, `routing`, `drift`, `concurrency`), with no failures. [Log](../../out/02h-tests.log)
- Synthetic benchmark (Release, 3 rounds of 50,000 blocks of 256 frames, 44.1→48 kHz path + in-memory monitor), equivalent period of 5.333 ms:

| Round | p50 (µs) | p95 (µs) | p99 (µs) | Max (µs) | Under/overflow |
|---|---:|---:|---:|---:|---:|
| 1 | 5.6 | 6.2 | 7.5 | 141.6 | 0/0 |
| 2 | 5.7 | 6.2 | 8.3 | 180.5 | 0/0 |
| 3 | 5.4 | 6.0 | 7.5 | 160.5 | 0/0 |

The highest p99 was 0.16% and the highest peak 3.38% of the calculated nominal period. [Log](../../out/02h-benchmark.log)

### Prolonged WASAPI test (partial — cancelled by the owner)

The test planned for 60 minutes ran with VoiceCore (Shure MV6 → Voicemeeter Input, mute Off, 256 requested frames) and OBS recording `Voicemeeter Out A1`. The owner cancelled the test because the full duration was not needed at this time. The VoiceCore session stayed active for **12 min 03 s** (14:54:53–15:06:57); OBS kept recording for **4 min 07 s** (14:54:46–14:58:54, MKV file of 247.4 s, H.264 + AAC 48 kHz stereo) before being ended externally during the cancellation. [OBS log](../../out/02h-obs-stability-log.txt)

| Metric | Observed value |
|---|---|
| Effective periods | Capture 48 kHz, 336 frames (7.00 ms), buffer 738; main 48 kHz, 256 frames (5.33 ms), buffer 562; monitor off |
| Accumulated callbacks (last reading) | Capture p50/p95/p99/max 10/15/25/278.1 µs (0.5% at p99); main 15/20/35/286.4 µs (1.0% at p99); 0 deadline misses |
| Underflows / overflows / discontinuities | 0 / 0 / 0 |
| Render failures / attempts / resumptions | 0 / 0 / 0 |
| Silence / discarded frames | 1,536 / 0 |
| Clips | 0 |
| Capture queue / drift | 725 frames / -329.4 ppm (instantaneous) |
| Process CPU (last sample) | 0.31% of the machine |
| Audio thread (accumulated average) | 0.52% of one core; MMCSS active |
| Latency estimated by the panel | 9.02 ms (estimate, not a physical measurement) |
| Memory (start → end of the active part) | Private 84.0 → 105.5 MiB; working set 82.9 → 106.7 MiB; private working set 31.1 → 53.8 MiB |
| Threads / handles | 38 → 28 threads; 674 → 679 handles |

[Collected resources](../../out/02h-stability-60m.log.resources.csv) · [Events](../../out/02h-stability-60m.log.events.txt) · [Final window telemetry](../../out/02h-stability-partial-final-state.txt)

**Note on memory.** The linear growth observed over the 12 minutes (~1.8 MiB/min of private memory and ~1.9 MiB/min of private working set) was investigated with a short 150 s test on the same route **without polling the accessibility tree**. In that test the memory was stable after warm-up: private memory from 87.4 MiB (10.5 s) to 89.1 MiB (158.5 s), private working set from 31.8 to 33.7 MiB, ending with 85.0 MiB private / 84.3 MiB resident, with 0 under/over, 0 discontinuities, 0 clips, capture callbacks 10/10/25/138.4 µs (0.5% p99) and main 15/20/35/176.9 µs (1.0% p99). The growth in the prolonged test was therefore attributed to the continuous UI Automation polling (`FindAll` every 2 s) used by the measurement harness, and not to the normal operation of the application. [CSV](../../out/02h-mem-nopoll.csv) · [Final telemetry](../../out/02h-mem-nopoll-final.txt)

### Latency and full duration

- **End-to-end latency**: not measured. There was no physical loopback/impulse infrastructure or correlated capture in this round; the panel values (9–15 ms) are estimates and must not be treated as a real measurement.
- **60-minute test**: not completed (the 12 min 03 s partial is recorded above). If the owner wishes to meet the 60-minute acceptance target of Stage 01, the test can be repeated with OBS active and without UIA polling during the whole period.

## 6. Restrictions and compliance

- No additional DSP effect was implemented; no VST3 plugin was loaded.
- No change was made to the engine code, architecture or interface; the changes in this round were documentation only (`README.md`, `.gitignore`, this report) and repository preparation.
- No public streaming was started; no file or recording was published.
- Existing OBS and Voicemeeter settings were preserved (OBS restored from backup; Voicemeeter was not changed). No global Windows setting was modified and no owner application was force-closed.
- Stage 03 was not started.

## 7. Summary: tests performed and not executed

### Performed

| Test | Result |
|---|---|
| Fast suite Release/Debug | 4/4 and 4/4 passed |
| Synthetic benchmark (3 rounds) | p99 ≤ 8.3 µs, maximum 180.5 µs, 0 losses |
| Real WASAPI capture/playback, short duration | Physical Shure, Shure→Voicemeeter, Shure monitor: 0 losses; callbacks below 1% of the period at p99 |
| GUI session with mute Off and meters | Executed; meters at -inf due to the microphone's digital silence |
| Mute control in the interface | Off → On → Off confirmed; 12 s with no failures |
| OBS format and initialization | Source `Voicemeeter Out A1` 48 kHz, local recording 36.87 s |
| Isolation of the HyperX monitoring failure | Main output held for 10 s with no losses; monitor disarmed |
| Monitor off by default | Confirmed in behavior and in the interface |
| `AUDCLNT_E_DEVICE_IN_USE` investigation | Reproduced as HyperX render; HyperX capture works; Voicemeeter occupies A1 |
| Absent endpoint (`--unavailable`) | 2 attempts, no fallback, clean stop |
| Prolonged test | Partial: 12 min 03 s of active session, OBS 4 min 07 s, 0 losses |
| Memory test without UIA polling | 150 s stable (~85 MiB private) |

### Not executed / pending

| Test | Reason |
|---|---|
| Audible validation with speech on the Shure MV6 | Microphone returning digital silence; owner unavailable to speak/check physical mute |
| OBS with voice and single-copy confirmation | Depends on the microphone signal |
| Physical disconnection/reconnection and resumption time ≤5 s | Depends on owner participation (owner chose to leave it pending) |
| Full 60 min tests per route | Cancelled by the owner; partial recorded |
| End-to-end latency by correlation | No suitable loopback/impulse infrastructure |
| Windows 10 22H2 and second bench | Postponed to a later stage pending the owner's express approval |
| Discord/third consumer | Out of the scope of this round; remains in the matrix |

## 8. Problems identified, fixes and open items

1. **Shure MV6 without a digital signal** — direct capture in Windows at -91 dBFS and VoiceCore at -inf dBFS. Owner action: check the physical/software mute of the MV6, cables/device selection and repeat the audible signal and OBS tests. There is no evidence of a defect in VoiceCore.
2. **HyperX render unavailable due to concurrent use** — `0x8889000a` for all tested periods; Voicemeeter uses the endpoint as A1. No code fix is needed; freeing the endpoint is the owner's decision. The monitor remains isolated and can be disarmed.
3. **Memory growth under continuous UI Automation polling** — an artifact of the measurement harness; without polling, memory was stable over 150 s. Recommendation: do not use intensive UIA polling in long tests; if screen reader support becomes a future requirement, investigate it separately.
4. **Owner open items to close the Stage 02 validation**: audible signal and OBS with voice; physical disconnection/reconnection and resumption; a possible full 60 min test; physical latency measurement if infrastructure exists; validation on Windows 10 22H2 and a second bench upon express approval; final validation before starting Stage 03.

**Conclusion.** Stage 02H performed the objective tests possible on this bench, with no changes to the engine code. The practical validation remains **partial**, conditioned on the open items above and on the owner's express approval.

## Local evidence

The logs and screenshots below are in `out/` (local, outside version control):

- `out/02h-tests.log`, `out/02h-benchmark.log`
- `out/02h-unavailable.log`, `out/02h-hyperx-main.log`, `out/02h-hyperx-monitor.log`, `out/02h-shure-monitor.log`, `out/02h-hyperx-capture.log`, `out/02h-shure-physical.log`, `out/02h-shure-virtual.log`
- `out/02h-ui-mute.log`, `out/02h-ui-mute.log.events.txt`, `out/02h-ui-mute-off.png`, `out/02h-ui-mute-on.png`
- `out/02h-signal-obs-gui.log`, `out/02h-signal-t4.png`, `out/02h-signal-t21-mute.png`, `out/02h-signal-t26.png`, `out/02h-obs-signal-log.txt`
- `out/02h-stability-60m.log.resources.csv`, `out/02h-stability-60m.log.events.txt`, `out/02h-stability-partial-final-state.txt`, `out/02h-obs-stability-log.txt`
- `out/02h-mem-nopoll.csv`, `out/02h-mem-nopoll-final.txt`
