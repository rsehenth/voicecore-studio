# Stage 02 audio validation

> Translated from the Portuguese `HOMOLOGACAO.md`. Control names in the original text ("Start", "Mute", "Stop", "Enable monitor on start") refer to the Stage 02 diagnostic window. Since Stage 02B they map to the **Start/Stop** button, the **MUTE** buttons and the **HEADPHONES** button of the new mixer; the monitor output is chosen in the routing bar. Under the definitive test duration policy in [AGENTS.md](../AGENTS.md), timed sessions are capped at five minutes; any longer session requires the owner's explicit approval. The earlier 60-minute homologation requirement is retired and remains only in the historical reports.

## Preparation

Use Release x64 without a debugger, headphones on the physical output and a signal source with a controlled level. Run the matrix on Windows 10 22H2 x64 and Windows 11 x64. Record edition, build, CPU, memory, power plan, driver, endpoint names, formats, effective buffer size and concurrent applications. Use a second, independent configuration to verify portability.

The window starts with no output selected and the monitor off. Select the microphone and the output explicitly. Test **Start**, **Mute** and **Stop**, in that order. Lower the gain of the physical device before the first Start. To monitor, select another physical endpoint, keep the initial volume low, enable monitoring and press Start. The monitor level can be adjusted during the session. The route selection and the monitor authorization are valid for the session. After Stop or after a route loss, confirm the monitor again. Change the devices, monitor volume, requested buffer, capture channel and language, close and reopen the application; confirm the values are restored, the engine remains stopped and monitoring remains off.

## Signal and route

1. With a 1 kHz tone below clipping, check the peak and RMS before and after mute. Capture the start and end of the ramps. Confirm there are no clicks, distortion or invalid samples. Compare the output channels and verify the input average with in-phase and out-of-phase signals. Repeat at 44.1 kHz, keeping the engine at 48 kHz.
2. With VB-CABLE already available, select **CABLE Input** as the render device in VoiceCore and **CABLE Output** as the **Audio Input Capture** source in OBS. For another cable, use the equivalent pair documented by the vendor. Use a single source for the cable and keep its monitoring in OBS off during the first test.
3. Record a short authorized test phrase and a known tone locally. Confirm a single signal on the expected channels, silence after Mute, and a monitor gain that is independent of the recording. In Discord, repeat with Mic Test and a bench call, with AGC, echo cancellation and suppression controlled. Repeat with a third consumer.
4. Verify the blocking of capturing the cable's own return into the output of the same cable, of using the same device as output and monitor, and of monitoring through a recognized virtual cable. Also confirm that the Windows defaults remain as they were before the test.

Configuration references: [VB-CABLE](https://vb-audio.com/Cable/), [OBS audio sources](https://obsproject.com/kb/audio-sources), [Discord voice input](https://support.discord.com/hc/en-us/articles/214925018-Where-d-my-Audio-Input-go-Various-Voice-Issues).

## Period, latency and stability

1. Test 256, 64, 128 and 512 requested frames. For each endpoint, note the rate, the effective period, its duration and the reported buffer capacity. Record any fallback. Compare equal effective periods.
2. Warm up for 60 s before each test. For the three short rounds, record p50, p95, p99, maximum and duration of each period. The base callback targets at a nominal 256 are p99 ≤25% and maximum ≤75% of the effective period. The resource targets are average CPU ≤2% of the machine and private working set ≤100 MiB. Collect the private working set with a system tool. The panel shows private bytes and total working set.
3. For physical latency, inject an impulse or chirp through an interface/recorder with physical loopback and capture the input and output references on the same time base. Correlate the waveforms and record p50, p95 and p99. Target p95 ≤25 ms on the monitor. For the virtual route, capture and correlate with the recording at the consumer input, target p95 ≤40 ms. Record the panel's estimated latency separately.
4. Run each route for a timed session of up to 5 min, with a nominal 256 or an identified equivalent period. Include independent clocks and load variation with OBS when the session budget allows. After priming, the target is zero spontaneous losses. Record discontinuities, underflows, overflows, omitted/silenced frames, drift, queues, CPU, private working set, threads and handles. Run one short test with the window hidden if time permits. Do not extrapolate five-minute results into long-term stability claims.
5. Use WPR/ETW to trace the heap and contention with Start completed, the window active and mute/gain changes. Inspect the VoiceCore stacks and separate WASAPI/driver behavior. Target zero allocations, frees, lock waits and synchronous I/O from VoiceCore inside the callback.
6. To compare JUCE with the native path, use the same endpoints, rate and effective periods. The JUCE tool records only the time observed inside its own application callback. Use the same external loopback measurement and driver instrumentation to compare latency and total cost.

## Recovery

1. Open the route with mute or a low signal. Disconnect and reconnect the USB microphone 10 times. Repeat with the physical output and with 10 disable/enable cycles of the cable in the Windows panel, under the owner's control.
2. In each cycle, note the failure, the time elapsed between Windows making the endpoint available again and VoiceCore signalling resumption, the ID used, the monitor state, the peak and any artifacts. Target ≤5 s. Check for silence during the absence, for no automatic device switching and for no automatic re-enabling of the monitor.
3. Test Stop during recovery. Cover suspend/resume, format change, microphone permissions and a missing virtual output. An ID recreated by Windows requires an explicit selection. Collect the report, local logs and observations from the cycles.

## Support commands

```powershell
cmake --build --preset benchmark
cmake --build --preset juce-reference
.\out\build\release\voicecore_benchmark.exe
.\out\build\release\voicecore_wasapi_probe.exe --list
.\out\build\release\voicecore_wasapi_probe.exe --unavailable
.\out\build\release\voicecore_juce_reference.exe --list
```

Use `--muted <capture-index> <output-index> <frames> <seconds> [monitor-index]` with the native probe. The JUCE tool accepts the first four arguments after `--muted`, without a monitor. Use the indexes produced by the tool itself on the current machine. The probes open the endpoints and keep the output muted. To verify the signal at the consumer and measure physical latency, use the application and the setup above.
