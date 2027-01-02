# OBS-PNG-Mizer

[Русская версия](README.ru.md) | [Installation](docs/INSTALL.en.md) | [Specification](docs/SPEC.en.md) | [Development](docs/DEVELOPMENT.en.md) | [AI model prompt](AI-PROMPT.md)

A lightweight native PNGTuber plugin for OBS Studio, designed for streaming games on CPU-limited PCs. Models work offline. The GitHub release check at OBS startup is enabled by default. Disable it or opt into pre-releases under Plugin settings → General → Updates. Updates are installed manually.

**Target for 2.4.3** is OBS Studio 33.0.3 on Windows 10/11 x64.

**Create an import-ready model with AI:** copy the [ready-to-use AI prompt](AI-PROMPT.md) into ChatGPT, Claude or another assistant along with your character reference.

## 2.4.3 · Wardrobe

[Wardrobe: saved looks and selected accessories in quick actions](docs/RELEASE-2.4.3.md) · MIZERPK1 schema 13

## 2.4.2 · Spectrum

[Spectrum: volume gradient, clearer help and music-driven movement](docs/RELEASE-2.4.2.md) · MIZERPK1 schema 13

## 2.4.0 · Context Shift

[Context Shift: contextual object editing and selective texture loading](docs/RELEASE-2.4.0.md) · MIZERPK1 schema 13

## 2.3.0

[Unified model settings and isolated preview](docs/RELEASE-2.3.0.md)

## 2.2.0

[Visual editor, independent animation channels and outfit gallery](docs/RELEASE-2.2.0.md)

## 2.1.1

[Startup update checks and simpler model library](docs/RELEASE-2.1.1.md)

## 2.1.0

[Looks, variant anchors and GPU texture cropping](docs/RELEASE-2.1.0.md) · Windows x64 · OBS 33.0.3 · MIZERPK1 schema 12

## 2.0.0

[Frame-by-frame motion, model parts and add-ons](docs/RELEASE-2.0.0.md) · Windows x64 · OBS 33.0.3 · MIZERPK1 schema 11

## 1.3.0

[Release notes and screenshot](docs/RELEASE-1.3.0.md)

Create a new source per character. Choose its model and microphone in source properties. Edits are live for all instances using that model. Save with Ctrl+S or discard to restore the previous version. Import schemas 4–10, export schema 10.

## 1.2.1

- Restrict layers to selected markers, override placement per marker and independently inherit shake, breathing and sway.
- Layer idle events support independent timers, probability, stills, frame sequences, temporary reveal and continuation across allowed markers.
- The model stores its own mode and interval. By default the PNG changes on every marker entry and every second at steady volume. You can also choose entry only or timer only (40–5000 ms).
- Wheel-safe tabs, updated FAQ and AI prompt. Import schemas 4–9, export schema 9. Back up before upgrading and test off-stream.

## Features

- Any number of unique voice thresholds between −59 and 0 dB; silence is the permanent −60 dB state. Assign a separate PNG to each state.
- Idle PNG or animation per voice state, with a shared random timer and optional independent timers per event. Voice changes interrupt idle by default.
- Multiple models, model-specific thresholds, effects and canvas dimensions. Explicit Save, live audio tuning, duplication and local PNG copies.
- Independent source width and height (16–4096 pixels each). Fit wide or tall avatars without stretching; bottom-center alignment keeps the character grounded.
- Optional breathing and shaking: always, while speaking, or scaled by voice volume.
- Voice-reactive emotions with per-field automatic fallback to the model, plus independent marker sets and idle lists when edited. A maximizable separate editor and lightweight quick-actions dock.
- Export/import a self-contained .pngmizer model package, including all emotions and PNGs.
- Instant hover help: question marks show a popup immediately and hide it on mouse leave.
- Dark editor with live preview, hover help (?) and built-in FAQ. Russian and English interface; automatic language selection follows OBS.
- Asynchronous PNG decoding and GPU texture preloading; normal rendering uses cached textures, without decoding PNGs each frame.

## Quick start

1. Close OBS and install the Windows x64 build from [Releases](https://github.com/CrazySlM/OBS-PNG-Mizer/releases) (Actions as fallback). Follow the [installation guide](docs/INSTALL.en.md).
2. Add the **OBS-PNG-Mizer** source to a scene.
3. Open **Tools → OBS-PNG-Mizer**. The optional quick panel is under **Docks → PNG-Mizer: Quick actions**.
4. Select the model and microphone in OBS source properties. Under **Model settings → Voice levels**, select the silence marker and add its base PNG. Double-click the volume scale to add voice thresholds and assign PNGs. Enter exact dB or drag across neighboring markers.
5. Open **Idle and reactions** within the selected voice level and configure shared or independent timers. Configure breathing and shake in **Effects and voice**.
6. Under **Model settings → General → Source size**, enter width and height or choose **Size from silent PNG**. Changes apply immediately. Each model stores its own size.
7. For English/Russian, choose the language in Plugin settings → General and restart OBS. Native OBS/OS dialog buttons may follow the host language.

## Source size and performance

A 512×512 canvas costs about 1 MiB per unique RGBA texture; 1024×512 costs 2 MiB, 1920×1080 about 7.9 MiB, and 4096×4096 costs 64 MiB. These estimates exclude temporary RAM, GPU overhead, and previews. Loading a new model may temporarily retain the old textures. Use canvas dimensions close to your art and streaming resolution. The editor warns before applying dimensions estimated to require over 1 GiB of textures.

PNG files of differing aspect ratios fit inside the canvas with transparent padding. Changing models or canvas dimensions can change the source's native resolution; review the OBS scene transform, crop and bounds if necessary.

## Development and licensing

The plugin is native C++17 using libobs, Qt 6 and OBS frontend APIs. See [architecture and build instructions](docs/DEVELOPMENT.en.md), [technical specification](docs/SPEC.en.md) and [changelog](CHANGELOG.md). CI builds against OBS 33.0.3, 32.2.2 and checks the latest stable and newer pre-release SDK when available. Each build uses its own SDK/Qt; the release ZIP targets OBS 33.0.3. This does not substitute for a real OBS runtime test.

GPL-2.0-or-later. See [LICENSE](LICENSE). The project may be used, modified and redistributed under the license terms, with applicable license and attribution notices preserved. Your PNG artwork remains separate from the plugin's license.

**Credits:** CrazySlM, project direction and testing. Built with ChatGPT (OpenAI), implementation and documentation.

## Support development

[Boosty](https://boosty.to/crazyb0t) · [DonatePay](https://new.donatepay.ru/@CrazySim) · [DonationAlerts](https://www.donationalerts.com/r/crazysim). Entire plugin remains free under GPL. See [AUTHORS.md](AUTHORS.md).

### New in 1.0.0

- Audio source, smoothing, release delay and hysteresis apply immediately for the current committed model/emotion; Save persists them and Discard restores the saved values. PNG, thresholds, layers and other model edits still require Save.
- Up to 32 variants per marker including the primary image/clip. Random picks avoid consecutive repeats. Idle pauses the timer.
- Layers can activate manually, by emotion, by the active volume marker range, or both. Dock/hotkey toggle overrides the rule until its condition changes; hold temporarily shows the layer.
- Schema 8 supports new variations and layer triggers; schema 4–7 packages can still be imported. Back up models before updating.
- Compatibility builds and automated tests run on multiple OBS SDKs, including newer pre-releases when available, and once a week. The plugin has no additional runtime dependencies.

### New in 0.10.0

- Model edits stay in a draft until Save is pressed. The live preview displays the saved model. Closing, switching or exporting asks whether to save or discard changes.
- The Model tab provides a global default audio source for new/imported models. Existing models retain their own audio source.
- Layers support PNG, GIF and frame sequences, position, scale, rotation, behind/front ordering, and initial visibility. They share the avatar's motion across all emotions and can be toggled using OBS toggle/hold hotkeys. The Accessories & looks dock and preview list saved looks plus only individual items with Show in quick actions enabled under Activation conditions. All manual elements and the combination gallery remain in the look editor. Existing models retain their looks and hotkeys; opt in individual controls as needed.
- Idle deletion is moved to the bottom and requires confirmation. Schema 7 packages include layers; schemas 4–6 remain importable. Older versions cannot import new packages.

### New in 0.9.0
- Model tab for language, model management, canvas, audio and packages.
- Quick actions dock: independently hideable emotions and named idle buttons. Manual idle plays once and stops on voice-level change.
- GIF import converts to timed PNG frames; PNG frame editor for base and idle. Up to 180 frames, 256 MiB per clip at creation, minimum 40 ms.
- Shared random timer plus per-idle independent timers; existing timer settings migrate.
- New models default to voice-driven breathing and shake, optional sway. Existing model values are preserved.


