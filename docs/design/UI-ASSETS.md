# Interface assets and design notes

Source: the "VoiceCore Studio UI Assets" package supplied by the project owner (42 files: branding, controls, indicators, icons, reference sheets, documentation and manifest). Only what the application draws was copied into `assets/`; the reference sheets, the redundant logo sizes and unused components stay in the original package outside the repository. The full concept image is kept as a design reference in [voicecore-ui-concept.png](voicecore-ui-concept.png) and is **not** used as an application background.

## Palette

| Element | Color |
|---|---|
| Main background | `#111923` |
| Panels | `#1B2733` |
| Control background | `#101922` |
| Borders | `#354655` |
| Primary cyan | `#00C6EF` |
| Primary text | `#F2F6FA` |
| Secondary text | `#A9B7C4` |
| Signal present | `#65E921` |
| Warning | `#FFB524` |
| Clipping | `#F53B42` |

The palette lives in `src/ui/Theme.h` (`colour::*`). Typography is Segoe UI, scaled with the window.

## Assets used

| Folder | Files | Use |
|---|---|---|
| `assets/branding` | `voicecore-logo-256.png`, `voicecore.ico`, `voicecore.rc` | Header logo and window icon; the `.ico` is the executable icon through `voicecore.rc` (JUCE's own converter cannot read it) |
| `assets/controls` | `knob-body.png`, `fader-handle.png` | Knob body and fader handle; pointers, arcs, tracks, values and scales are drawn at run time |
| `assets/indicators` | `led-*.png` (4), `vu-*.png` (4) | State LEDs and meter segments, scaled once per size and pixel density |
| `assets/icons` | 10 icons | Channel titles, Mute/headphones buttons, settings, footer and diagnostics |

Buttons, panels, dropdowns and numeric read-outs are drawn natively (rounded rectangles) because the metallic images distort when stretched. All images are compiled into the executable with `juce_add_binary_data`; nothing is read from disk at run time.

## Component map

| Component | Implementation |
|---|---|
| Knob | `VoiceLook::drawRotarySlider` over `juce::Slider` (270° sweep, bipolar centre marker) |
| Fader | `VoiceLook::drawLinearSlider` over `juce::Slider`, dB scale in `DbScale` aligned through `faderInset()` |
| Meter | `Meter`: 2 dB segments from -60 dB to +12 dB (+0 dB on the monitor), repainted only when the lit segment count changes |
| Buttons | `IconButton` (rounded, cyan outline when active, text + icon) |
| Static artwork | `Backdrop` (buffered to an image so 30 Hz meter updates never repaint it) |

## Behaviour rules

- Meters represent real engine metrics (peak with decay, clip hold); no placeholder values.
- Controls the engine does not implement (input gain, output fader, limiter, presets, all Timbre and Processing knobs) are disabled and explained by tooltips.
- Passive widgets (read-outs, meters, dB scales) pass mouse events through so tooltips resolve on the containing control; interactive controls carry their own localized tooltips and accessible titles.
- Keyboard focus is visible on buttons, combo boxes and faders; Tab skips disabled controls; Escape closes the Settings and Diagnostics windows.
- State is never conveyed by color alone: Mute and HEADPHONES also change the icon, engine state has a text label next to its LED.
- Settings (devices, monitor volume, buffer, capture channel and language) persist in the per-user XML file; restoring them never starts the engine or enables monitoring.
- No graphics work happens on the audio thread; the interface reads snapshots from the existing publication queue at 30 Hz.
