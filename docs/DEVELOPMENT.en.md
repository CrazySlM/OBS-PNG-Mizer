# Architecture and build

- state: OBS-independent voice, idle, emotion and motion state machine.
- store: JSON with atomic writes, UUID model directories and local PNG copies. Model schema 3 adds canvas dimensions; global settings preserve the language and active model.
- canvas: aspect-preserving RGBA premultiplied image fit, bottom-center alignment and transparent padding.
- engine: shared runtime, audio callback publishes peak using atomics, PNG decoding on background worker, staged GPU uploads. The old texture set remains until replacement is ready. At most four uploads per video frame with an approximate 4 MiB target (a single large image may exceed it). Dimensions publish atomically with the completed set. Steady-state rendering uses one cached texture per output frame.
- window: Qt dock, models, live volume meter, markers, preview and editors. Hidden dock does not refresh its preview.
- hotkeys: OBS native registration using stable UUIDs; OBS profile stores bindings.
- help and i18n: bilingual embedded FAQ and strings. Global language preference applied at startup.
- plugin: registers native source callbacks, dock and Tools action.

Graphics work follows graphics context → mutex order. Audio callback does not wait for the engine mutex. GUI does not perform GPU operations. Audio uses a weak OBS source reference, with periodic reconnection. Models share one active runtime across source instances.

An RGBA texture uses approximately width × height × 4 bytes excluding overhead. Changing thresholds without changing PNG files or dimensions does not decode again. Larger canvases increase GPU memory, temporary RAM and upload cost; no per-frame image decoding is added.

## Build

GitHub Actions builds the OBS 33.0.3 development SDK and matching Qt dependencies, then builds the Windows x64 module and runs Release tests. It packages the DLL, bilingual guides, license and corresponding source.

Core-only build:
```sh
cmake -S . -B build-core -DMIZER_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

With matching OBS/Qt SDKs, configure CMake with CMAKE_PREFIX_PATH pointing to SDK directories, build Release, set Qt bin on PATH and run ctest. The canvas test exercises rectangular fitting, transparent padding, saved dimensions and language persistence. See the Windows workflow for exact SDK and toolchain settings.

Actual runtime behavior, ABI compatibility, scene transforms and CPU overhead must be checked in installed OBS.

## v0.8
VoiceProfile and Submodel separate voice/motion overrides from the shared model. resolveProfile resolves inheritance only on switching or editing. Selection stores a persistent choice and a stack of held submodels. Engine preloads all referenced textures. Schema 4 migrates legacy emotions to fallback PNG submodels and preserves toggle hotkey IDs; .hold is appended for hold bindings. The portable package MIZERPK1 is not ZIP: 8-byte magic, big-endian uint64 JSON length, UTF-8 JSON, then each unique referenced PNG in lexicographically sorted filename order encoded as big-endian uint64 size followed by original bytes. Only safe filenames from validated model JSON are used. Tests cover package round trips and migration. Instant help uses a Qt tooltip widget shown/hidden directly on enter/leave/hide.

### v0.8.1
ScrollSafe ignores QWheelEvent and allows parent propagation. moveMarker reorders the entire Level and moves matching inherited submodel overrides. Shared idle uses a single countdown and a precomputed eligible list. Random draws occur at scheduling/expiry, not per tick; 0/100% need no chance roll. Optional schema-4 fields: chance, randomIdle, groupMin, groupMax.

### v0.8.2
The editor is a regular Qt::Window with maximize/restore, not an OBS dock. A separate EmotionDock shows current-model emotion buttons; a visible-only 200 ms timer reads the active ID without requesting QImage or enabling audio metering. Schema 5 stores per-field override bits, including zero and false. Schema 4 migrates old group flags to masks. Marker sets and idle lists detach on first edit; resolveProfile stays outside rendering. Schema 4 packages remain readable; schema 5 requires v0.8.2+. Preview and meter repaint only when displayed data changes.

### v0.9.0
Qt decodes GIF once on import, saving timed PNG frames in schema 6. Engine preloads only PNG; Playback advances a cursor at 30 Hz; sway uses the GPU matrix. Creation limits: 180 frames, 256 MiB decoded images/textures per clip, minimum 40 ms. Named idle and independent flag support mixed scheduling; manual playback validates model/emotion, threshold, index and name. Voice-level changes interrupt idle. MIZERPK1 includes every referenced PNG; schema 4/5 imports, old randomIdle=false becomes per-idle independent=true. Existing motion settings are preserved.

## v1.0.0

- Audio source and smooth/release/hysteresis are copied independently from the draft, with no texture reload or visual draft changes. Discard restores saved values. Marker edits remain draft-only.
- levels[].variations holds extra unique PNGs; the base image/clip is the first logical variant. Shuffle on marker entry and at cycle boundaries only. Idle pauses cycling. Global variationMs (40–5000, default 150) is stored in settings.json.
- Layers store trigger (0 manual, 1 emotion, 2 volume, 3 both), emotionId (empty = base), and inclusive minDb/maxDb matching the active marker. Toggle overrides until the condition changes; hold shows temporarily. Old layers remain manual. Schema 8.
- CI builds separate SDK/Qt targets for OBS 32.2.2, 33.0.3, latest stable and a newer pre-release if available, with weekly checks. The release binary targets 33.0.3; Actions artifacts and compile tests do not prove actual OBS runtime compatibility.


## 1.2.0

- Restrict layers to selected markers, override placement per marker and independently inherit shake, breathing and sway.
- Layer idle events support independent timers, probability, stills, frame sequences, temporary reveal and continuation across allowed markers.
- Timer or marker-entry variations with separately inherited model mode and interval. Save model edits before export.
- Wheel-safe tabs, updated FAQ and AI prompt. Import schemas 4–9, export schema 9. Back up before upgrading and test off-stream.

Compatibility policy: preserve imports from 1.0.0 onwards. Keep the independent schema 8 package fixture and add regression coverage for each format change. Full-canvas textures preserve alignment and instantaneous access. Cropping accessories would require storing the original pivot and margins. Defer that change until memory profiling in 1.3.
