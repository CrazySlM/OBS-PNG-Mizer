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
- Asynchronous PNG decode, cached GPU textures, no per-frame disk access, no browser, no network. Hidden sources do not animate; closed dock does not update the preview.
- No GIF, video, sprite sheets or Twitch integration.

## Acceptance criteria

CI state-machine tests and canvas/storage tests, Windows x64 compilation and archive integrity are necessary but not sufficient. Manual OBS 33.0.3 validation must cover transparency, voice and idle transitions, missing microphone/PNG, persistence and legacy migration, switching size/model, motions, emotions and hotkeys, language restart, 500 PNGs, 12-hour stability, and performance with the dock closed. A CPU overhead goal of 0.5% on an i7-7700 is a target, not a measured result.
