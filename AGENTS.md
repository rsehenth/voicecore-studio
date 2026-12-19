# VoiceCore Studio

All agents and AI models must read this file before starting any implementation in this repository. This policy is permanent and cannot be changed or ignored without the owner's authorization.

## Testing policy and build efficiency

The project must have a lean, objective testing strategy driven by real risks.

### Mandatory guidelines

- Do not create tests only to increase the number of tests or the numeric coverage.
- Do not create redundant, repetitive or low-value tests.
- Do not test trivial behavior of established libraries and frameworks.
- Prefer parameterized tests when different inputs verify the same behavior.
- Reuse existing fixtures and test infrastructure.
- Prioritize regression tests for real problems found during development.
- Avoid dependencies that exist only for tests.
- Use incremental builds and run targeted tests during development.
- Run the full suite at integration, audit and release milestones.

### Validation priorities

- Audio processing and integrity.
- Latency and stability.
- Clipping, distortion and artifacts.
- Operation of the DSP effects.
- Preset persistence and recovery.
- Device disconnection and recovery.
- Concurrency and memory management.
- VST3 compatibility, when implemented.
- Regressions in existing features.

Long stability tests, benchmarks and validation on real hardware must be run separately from the fast automated test suite.

Every new test must have a clear and verifiable technical purpose.

The goal is to maximize the reliability of the software, not the number of tests.

## Test duration policy

- Timed tests, stability tests and hardware validation sessions must not exceed five minutes.
- Avoid prolonged stress tests and redundant validation runs.
- Prioritize efficient, targeted, risk-based testing.
- Longer testing requires explicit owner approval.
- Do not claim long-term stability based solely on five-minute tests.
- The previous 60-minute homologation requirement is retired; the five-minute cap is the definitive policy.

## Global documentation and localization policy

### Documentation

- All project documentation must be written exclusively in English (en-US).
- All technical reports, architecture documents, development reports, README files and changelogs must be written in English.
- Documentation filenames must use English.
- Existing Portuguese documentation must be translated into English without losing technical or historical information.
- Third-party documentation must retain its original content and attribution.

### User interface localization

- The VoiceCore Studio interface must support English (en-US) and Brazilian Portuguese (pt-BR).
- Provide a language selector in the application settings.
- Language changes must take effect immediately, without restarting the application or interrupting audio processing.
- Persist the selected language across application restarts.
- Centralize all translatable interface strings (`src/ui/Strings.def`).
- Translate menus, controls, tooltips, dialogs, notifications and user-facing error messages.
- Keep the localization architecture extensible for additional languages in the future.
