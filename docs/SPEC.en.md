# Technical specification through v0.7

Target: native C++17/Qt plugin for OBS Studio 33.0.3 on Windows x64. Minimize CPU overhead; use GPU textures rather than a browser source.

- A native source, one shared active model across all instances, dark dock and Tools menu entry. The dock can float.
- Models in UUID folders with JSON and copied PNGs; create, switch, rename, duplicate, remove with confirmation and automatically save settings.
- Existing OBS audio source, −60 to 0 dB scale. Permanent silence marker, unlimited unique thresholds within the integer dB range. Highest reached threshold wins. Per-model smoothing, hysteresis and release delay. Target rise response within 100 ms, subject to measurement.
- Independent single-image idle events for each threshold, random min/max interval, duration, enable switch. Queue coincident events; immediately cancel on voice-level change.
- Optional breathing (amplitude, period) and shake (amplitude, frequency) in always/speaking/by-volume modes. Off by default.
- PNG emotions with manual toggle or duration, reset, OBS native hotkeys and stable model/emotion IDs. Voice state continues underneath.
- Independent model canvas width and height 16–4096 px. Legacy models default to 512×512. Size from silent PNG and explicit Apply; preserve image aspect ratio, transparent padding, bottom-center alignment. Publish native source dimensions with the completed replacement texture set. Preview uses actual aspect ratio and shows estimated GPU texture memory. Warn when applying size estimated above 1 GiB.
- Russian and English UI, FAQ, hover question marks, hotkey labels, and project documentation. Global Auto (OBS), Russian or English; restart required. User-created names remain unchanged.
- Asynchronous PNG decode, cached GPU textures, no per-frame disk access, no browser. Only the optional update check contacts GitHub. Hidden sources do not animate; closed dock does not update the preview.
- No GIF, video, sprite sheets or Twitch integration.

## Acceptance criteria

CI state-machine tests and canvas/storage tests, Windows x64 compilation and archive integrity are necessary but not sufficient. Manual OBS 33.0.3 validation must cover transparency, voice and idle transitions, missing microphone/PNG, persistence and legacy migration, switching size/model, motions, emotions and hotkeys, language restart, 500 PNGs, 12-hour stability, and performance with the dock closed. A CPU overhead goal of 0.5% on an i7-7700 is a target, not a measured result.

## v0.8

Submodels replace static emotions. They have independent voice PNGs and idle events with default inheritance of markers, voice parameters, breathing and shake. Audio source and canvas are shared. Missing PNGs fall back to the parent state at the nearest lower threshold; an explicit empty independent idle list disables idle. Edit a submodel without switching the live character. Toggle and hold use separate OBS hotkeys; releasing a hold restores the preceding selection. A new parent resets the selection. Preload all referenced textures of the active model and its submodels.

A portable .pngmizer package contains JSON plus original PNGs. Import creates a new model ID, validates format, sizes and filenames, and cleans up incomplete imports. Limits: 4 GiB total, 128 MiB per PNG, 16 MiB JSON. Microphone and OBS hotkeys are reassigned locally. Hover help appears and disappears immediately. GPL license unchanged; optional donation links only. GIF is outside v0.8.

## v0.8.1
Wheel scrolling does not change numeric fields or closed combo boxes. Exact threshold input and dragging across neighbors preserve all marker associations; −60 dB remains fixed and duplicate thresholds are forbidden. Idle trigger chance 0–100% defaults to 100%. Optional shared interval chooses one enabled positive-chance idle uniformly and rolls its chance, resetting after display or failure. Inheritance and package transfer include new fields; old packages remain compatible. GIF is not supported yet.

## v0.8.2
- Regular maximizable editor, separate from OBS docks. A separate dock only contains current-model emotion buttons.
- Per-field automatic fallback for numeric parameters, modes and effect toggles. Muted values mean inherited; editing overrides, Reset restores parent. Marker sets and idle lists detach on edit; missing PNGs inherit. Explicitly disabled idle remains disabled.
- Compact static UI, preview repaint only on changes.

## v0.9.0
- Model tab for general settings; quick actions dock with hideable emotion and named idle sections. Manual idle plays once, interrupts on voice marker change.
- GIF and PNG frame editor, base loops and idle plays once; predecode and VRAM.
- Shared random timer plus per-idle independent timer. Voice-driven breathing/shake defaults for new models, optional sway.

## v0.10.0 addendum

- Explicit model draft Save, discard or cancel on closing, switching and exporting. The preview reflects committed settings.
- Global default audio source for new/imported models; individual model source retained.
- Model-wide PNG/GIF/frame-sequence accessory layers with position, scale, angle, front/back ordering and shared motion; independent toggle/hold hotkeys and hideable dock block. Schema 7 packages.
- Idle deletion at card bottom with confirmation.

## v1.0.0

- Audio source and smooth/release/hysteresis are copied independently from the draft, with no texture reload or visual draft changes. Discard restores saved values. Marker edits remain draft-only.
- levels[].variations holds extra unique PNGs; the base image/clip is the first logical variant. Shuffle on marker entry and at cycle boundaries only. Idle pauses cycling. Global variationMs (40–5000, default 150) is stored in settings.json.
- Layers store trigger (0 manual, 1 emotion, 2 volume, 3 both), emotionId (empty = base), and inclusive minDb/maxDb matching the active marker. Toggle overrides until the condition changes; hold shows temporarily. Old layers remain manual. Schema 8.
- CI builds separate SDK/Qt targets for OBS 32.2.2, 33.0.3, latest stable and a newer pre-release if available, with weekly checks. The release binary targets 33.0.3; Actions artifacts and compile tests do not prove actual OBS runtime compatibility.
