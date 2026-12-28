# Repository agent instructions

## Independent UI/UX quality gate

For tasks that change the editor, dock or model workflow, delegate a separate UI/UX QA pass to an agent when delegation is available. The QA agent reviews the actual implementation independently, exercises it with fixtures and reports reproducible findings and limitations before the PR is merged. If independent delegation is unavailable, perform and document the same checks yourself.

- One editor/owner for each property. Avoid duplicate controls, unnecessary panels and nested scrolling. Preview contains temporary tests only; editing belongs to Model settings. Plugin-wide settings remain separate.
- Base and expressions share one state strip. Layer frames are edited under Layer animation, with continuous loops and events distinguished.
- Test RU and EN labels and meaningful tooltips, including hover, visible focus, layout, resizing and scrolling at 1280×720 and 1460×850. Expand and collapse nested sections; check for clipping, empty space and unintended changes to panel widths. Inspect the actual captures, not merely the existence of files.
- Test the quick preview controls, gallery, model selection, save/cancel and draft behavior. Temporary tests must never change saved model state or live OBS sources. Preserve dock controls, model format compatibility and existing data.
- Run state tests and the isolated Qt editor smoke/capture tests. The Windows workflow must pass its required jobs before merge. A stubbed editor does not substitute for a real OBS runtime check; report any runtime checks that could not be performed.

```sh
cmake -S . -B build-core -DMIZER_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-core --parallel
ctest --test-dir build-core --output-on-failure
cmake -S . -B capture -DMIZER_BUILD_PLUGIN=OFF -DMIZER_EDITOR_CAPTURE=ON
cmake --build capture --target editor-capture --parallel 2
QT_QPA_PLATFORM=offscreen capture/editor-capture
```

Visual artifacts: `editor-2.3.png`, `combinations-2.3.png`, `settings-2.3.png` (names follow the release version). Use anonymous fixture data. Report observed UI regressions with steps, screen size, language, severity and suggested fix; re-test any fixes before release.
