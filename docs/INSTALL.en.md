# Installing OBS-PNG-Mizer for Windows x64

1. Close OBS Studio.
2. Download OBS-PNG-Mizer-v1.0.0-obs-33.0.3-windows-x64.zip from [Releases](https://github.com/CrazySlM/OBS-PNG-Mizer/releases). If using the Actions artifact instead, extract the inner ZIP first. Extract the release ZIP.
3. Copy its obs-plugins and data folders into the OBS installation root (usually C:\Program Files\obs-studio). Merge the folders; administrator permission may be required.
4. Start OBS 33.0.3, add an OBS-PNG-Mizer source, then open Tools → OBS-PNG-Mizer.
5. Choose an OBS audio source, add a base PNG for silence, create thresholds and assign a PNG to each. Add idle images and configure timers. Open Voice and motion to enable effects.
6. In Settings → Source size, set width and height independently (16–4096 px). Alternatively select Size from silent PNG, then Apply size. Images are fit without stretching, aligned bottom-center, with transparent padding. Wait for texture loading. Existing models default to 512×512. Review the scene transform when changing dimensions.
7. Select English, Russian or Auto (OBS) in the Language selector and restart OBS to apply the selection. Native OBS/system dialogs may follow the host language.
8. Add emotions under Emotions; click Edit to change their voice PNGs and inheritance. Assign separate toggle and hold keys via OBS Settings → Hotkeys, search for PNG-Mizer.

The FAQ tab and hover question marks explain the controls. Visual model edits require Save; audio tuning applies live and is persisted on Save.

## Update / uninstall

With OBS closed, replace the plugin files; model settings remain in the OBS user configuration directory. Back up that directory before testing an update. If OBS fails to launch, remove obs-plugins/64bit/obs-png-mizer.dll and data/obs-plugins/obs-png-mizer from the OBS installation. Do not delete model settings unless you intend to remove them. OBS logs are available under Help → Log Files.

## Runtime validation

This is a test build, not a guarantee of compatibility. Test off-stream: transparency, voice transitions, idle interruption, missing audio, model switching, motion, emotion hotkeys, model persistence, and CPU usage with the editor and emotion dock closed. Test two models with 512×512 and 1024×512 canvases, mixed aspect ratio PNGs, the actual source dimensions and preview. Restart OBS and check size and language persistence, FAQ and tooltips. Compare CPU usage in the same scene/game with the source disabled and enabled.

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

## Test 1.0.0

- Back up the plugin configuration first: schema 8 exports are not importable in older versions.
- Change the audio source, smoothing, release and hysteresis; they should apply immediately. Discard restores previous values; Save persists. Other model edits still require Save.
- Add multiple PNG variants to a marker and check cycles at steady volume, including 40, 150 and 5000 ms intervals, idle interruption, marker changes and emotion inheritance.
- Test layers driven by emotion and/or marker range: toggle, hold, leaving the condition and package round-trip.
- Use the DLL built for your OBS SDK. Other Actions artifacts are compatibility builds, not proof of loaded OBS runtime behavior. Test off-stream.
