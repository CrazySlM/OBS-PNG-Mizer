# Installing OBS-PNG-Mizer for Windows x64

The [READ ME](README-RELEASE.txt) (English and Russian, included in the release ZIP) explains every step, for regular OBS, Steam, portable installs and OBS 32.

1. Close OBS Studio. Download and extract the Windows x64 plugin ZIP from [Releases](https://github.com/CrazySlM/OBS-PNG-Mizer/releases).
2. OBS 33+: copy the entire obs-png-mizer folder into `%ProgramData%\obs-studio\plugins`. Create plugins if needed. For OBS 32 or portable OBS, follow the separate instructions in the READ ME.
3. If migrating an older installation, back up only the previous plugin files outside OBS as described in the READ ME. Never remove the user configuration.
4. Start OBS, add an OBS-PNG-Mizer source, choose model and audio in its properties, and open Tools → OBS-PNG-Mizer.

Test off-stream. For updates and removal, see the READ ME. OBS logs are available under Help → Log Files.

## Runtime validation

Test off-stream: transparency, voice transitions, idle interruption, missing audio, model switching, motion, emotion hotkeys, model persistence, and CPU usage with the editor and emotion dock closed. Test two models with 512×512 and 1024×512 canvases, mixed aspect ratio PNGs, the actual source dimensions and preview. Restart OBS and check size and language persistence, FAQ and tooltips. Compare CPU usage in the same scene/game with the source disabled and enabled.

## Model transfer and migration (0.8)

Export model saves a single .pngmizer file. Import model creates a separate UUID model, and restores PNGs, canvas, emotions, overrides and timers. Choose your audio source and assign OBS hotkeys on the destination PC. Legacy static emotions become submodels with a fallback PNG, keeping their toggle hotkey ID; timed emotion duration is no longer used. Use Clear legacy PNG to restore normal parent fallback. Test switching while talking, overlapping holds, export and import, and immediate help popups. GIF and PNG sequences are supported as of 0.9.0.

## Test 0.8.1

Scroll settings over numeric fields and combo boxes; values should not change. Set an exact threshold, drag a marker across another, and verify its PNG/idle associations. Try 0%, 50%, 100%, shared intervals and random selection. Model transfer must retain these settings.

## Test 0.8.2
Close OBS before updating. For rollback, export models or copy the plugin config directory before first launch: this version saves schema 5 JSON. Open the editor via Tools and test maximize/restore via the title bar or system button. Open PNG-Mizer: Quick actions via Docks. Test emotion toggling with the editor closed, hotkeys, muted inherited fields and reset, PNG/idle overrides, and importing a previous .pngmizer.

## Test 0.9.0
Back up models (schema 6). General settings are in Model. Import GIF for base and idle, reorder frames and edit durations, export/import. Name idle, open quick actions, trigger it at another voice level and verify interruption on level change. Test mixed timers, both hideable dock sections, restart and sway.

## Test 0.10.0

Set the global default audio source in Model. Create/import a model; confirm the default is populated. Change its individual source or PNG/idle/motion; confirm the live source does not change until Save. Test discarding edits, front/back layers, multiple visible layers, toggle/hold hotkeys, and package round-trip.

## Test 1.2.1

- Back up the plugin configuration first: schema 8 exports are not importable in older versions.
- Change the audio source, smoothing, release and hysteresis; they should apply immediately. Discard restores previous values; Save persists. Other model edits still require Save.
- Add multiple PNG variants to a marker and check entry and timer changes without consecutive repeats, including 40, 1000 and 5000 ms intervals, idle interruption, marker changes and emotion inheritance.
- Test layers driven by emotion and/or marker range: toggle, hold, leaving the condition and package round-trip.
- Use the DLL built for your OBS SDK. Other Actions artifacts are compatibility builds, not proof of loaded OBS runtime behavior. Test off-stream.

