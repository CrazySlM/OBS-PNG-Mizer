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
