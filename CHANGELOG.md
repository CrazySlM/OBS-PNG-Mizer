# Changelog / История изменений

## 2.4.3 · Wardrobe

[Готовые образы и выбранные аксессуары в быстрых действиях / Saved looks and selected accessories in quick actions](docs/RELEASE-2.4.3.md)

*Название: ChatGPT. Wardrobe: готовые образы на вешалке, отдельные предметы под рукой. / Named by ChatGPT for a tidy wardrobe of ready-made looks and individual items.*

## 2.4.2 · Spectrum

[Цветовая шкала громкости, улучшенные подсказки и музыкальное движение / Volume gradient, clearer help and music-driven motion](docs/RELEASE-2.4.2.md)

*Название: ChatGPT. Spectrum: единый цветовой спектр превращает громкость в наглядный ориентир. / Named by ChatGPT for the shared visual spectrum of volume.*

## 2.4.1-beta.4 · Resonance: Groove (pre-release)

[Основной музыкальный ритм и непрерывное движение / Main beat tracking and continuous motion](docs/RELEASE-2.4.1-beta.4.md)

*Название: ChatGPT. Groove: модель движется в устойчивом музыкальном ритме, а не повторяет каждый отдельный звук. / Named by ChatGPT for movement that follows the musical groove rather than every transient.*

## 2.4.1-beta.3 · Resonance: Phase Lock (pre-release)

[Предсказание музыкального ритма / Predictive beat synchronization](docs/RELEASE-2.4.1-beta.3.md)

*Название: ChatGPT. Phase Lock: движение подстраивается под фазу распознанного ритма. / Named by ChatGPT for motion synchronized to the detected beat phase.*

## 2.4.1-beta.2 · Resonance: Pendulum (pre-release)

[Покачивание всей модели в такт музыке / Whole-model musical sway](docs/RELEASE-2.4.1-beta.2.md)

*Название: ChatGPT. Pendulum: маятниковое покачивание под музыку. / Named by ChatGPT for pendulum-like musical sway.*

## 2.4.1-beta.1 · Resonance (pre-release)

[Реакция всей модели на ритм отдельного источника OBS / Whole-model musical pulse from a separate OBS source](docs/RELEASE-2.4.1-beta.1.md)

*Название: ChatGPT. Resonance: модель визуально резонирует с музыкой. / Named by ChatGPT for the visual resonance with music.*

## 2.4.0 · Context Shift

[Контекстное редактирование и выборочная загрузка текстур / Contextual editing and selective texture loading](docs/RELEASE-2.4.0.md)

*Название: ChatGPT. Context Shift — настройки объектов меняются вместе с контекстом состояния и громкости, а Shift также означает массовый выбор. / Named by ChatGPT for state- and volume-aware editing and Shift selection.*

## 2.3.0

[Каскадные настройки модели и предпросмотр для тестов / Unified model settings and isolated preview](docs/RELEASE-2.3.0.md)

## 2.2.0

[Визуальный редактор, каналы анимации и сетка сочетаний](docs/RELEASE-2.2.0.md)

## 2.1.1

[Обновления при запуске и упрощённая библиотека моделей](docs/RELEASE-2.1.1.md)

## 2.1.0

[Образы и привязки частей модели / Looks and variant anchors](docs/RELEASE-2.1.0.md) · Windows x64 · OBS 33.0.3 · MIZERPK1 schema 12

## 2.0.0

[Frame-by-frame motion, model parts and add-ons](docs/RELEASE-2.0.0.md) · Windows x64 · OBS 33.0.3 · MIZERPK1 schema 11

## 1.2.1

Режим и интервал сохраняются в модели. По умолчанию PNG меняется при каждом входе на метку и каждую секунду при постоянной громкости. Можно оставить только вход или только таймер (40–5000 мс). Ранее заданные параметры модели сохраняются. Общие настройки больше не используются. Случайный выбор без повторов подряд.

The model stores its own mode and interval. By default the PNG changes on every marker entry and every second at steady volume. You can also choose entry only or timer only (40–5000 ms). Explicit model settings are preserved. Global settings are ignored. Random picks avoid consecutive repeats.

## 1.2.0 (pre-release)

- Слои можно привязать к выбранным меткам. Для каждой доступно своё положение, масштаб и поворот. Дрожание, дыхание и качание отключаются отдельно.
- IDLE разных слоёв работают одновременно. У каждого события свои интервалы, шанс и длительность (у клипа она равна сумме кадров). Можно временно показывать скрытый слой и продолжать событие при смене метки в пределах разрешённых уровней.
- Режим вариаций по таймеру или по входу на метку. Режим и интервал можно задать для модели или наследовать отдельно. Настройки модели применяются после сохранения.
- Колёсико больше не переключает вкладки редактора. Обновлены FAQ и промпт для ИИ.
- Импорт схем 4–9, экспорт схемы 9. Перед обновлением сохраните резервную копию для отката на 1.0.0. Проверьте вне эфира.

- Restrict layers to selected markers, override placement per marker and independently inherit shake, breathing and sway.
- Layer idle events support independent timers, probability, stills, frame sequences, temporary reveal and continuation across allowed markers.
- Timer or marker-entry variations with separately inherited model mode and interval. Save model edits before export.
- Wheel-safe tabs, updated FAQ and AI prompt. Import schemas 4–9, export schema 9. Back up before upgrading and test off-stream.

## 1.0.0
- Live audio source and filter tuning with draft rollback. / Источник звука и параметры громкости применяются сразу с возможностью отмены.
- Shuffled PNG variants per marker, global interval, pause for IDLE. / Вариации PNG без повторов в цикле и общий интервал.
- Automatic layer rules by emotion and/or volume marker, temporary manual override. / Автоматические слои по эмоции и/или громкости.
- Schema 8, import of schema 4–7; multi-SDK CI and weekly compatibility checks. / Схема 8, импорт старых пакетов, проверки сборки на разных версиях OBS.

## 0.10.0
- Explicit draft Save and safe discard/cancel. / Явное сохранение черновика.
- Global default audio for creation/import; model-specific overrides. / Источник звука по умолчанию при создании и импорте.
- Independent animated accessory layers, shared motion, toggle/hold hotkeys and dock block. / Слои с общим движением, переключение/удержание и док.
- Safe IDLE removal and schema 7 export/import. / Безопасное удаление IDLE и схема 7.

## 0.9.0
- GIF import as timed cached PNGs, PNG frame editor for base and idle. / Импорт GIF как PNG-кадров и редактор последовательностей.
- Named manual IDLE buttons with independent hideable emotion/IDLE sections. / Именованные ручные IDLE, отдельно скрываемые блоки дока.
- Shared random plus per-event independent timers, schema 6 migration. / Общий случайный и отдельные таймеры, миграция schema 6.
- Separate Model tab; voice-driven motion defaults, optional sway. / Вкладка «Модель», эффекты по голосу по умолчанию, раскачивание.

## 0.8.2
- Regular maximizable editor window opened from Tools; separate optional emotion-only dock. / Обычное окно редактора из «Сервис»; отдельный док только для эмоций.
- Automatic per-field inheritance with muted parent values and explicit reset; markers and idle lists detach on editing. / Автоматическое наследование отдельных параметров, серые родительские значения и сброс; метки и IDLE становятся собственными при изменении.
- Compact static UI, conditional preview/meter updates, visible-only emotion dock timer. / Компактный статичный интерфейс, перерисовка по изменению, таймер дока только при видимости.
- Schema 5 with migration of schema 4 models and packages. / Schema 5 с миграцией моделей и пакетов schema 4.

## 0.8.1
- Wheel scrolling no longer edits spin boxes or selects combo box items. / Колесо мыши прокручивает страницу, а не редактирует настройки.
- Exact dB entry and marker reordering with PNG, idle timer and inherited submodel associations preserved. / Точный ввод порога и перестановка меток с сохранением PNG, IDLE и наследования.
- Per-idle trigger chance and optional shared random timer per voice level. / Индивидуальная вероятность IDLE и общий случайный таймер на метку.
- Old models and portable packages retain their independent timers and 100% probability defaults. / Старые модели и пакеты сохраняют поведение по умолчанию.
- Test release; runtime verification in OBS pending. / Тестовый релиз; требуется проверка в OBS.

## 0.8.0
- Voice-reactive submodels with inherited/independent settings, toggle/hold. / Голосовые субмодели с наследованием, переключением и удержанием.
- Single-file model transfer, migration from 0.7. / Перенос модели одним файлом, миграция 0.7.
- Instant hover help and optional donation links. / Мгновенные подсказки и добровольная поддержка.

## 0.7.0
- Per-model rectangular canvas, independent width/height, source size from PNG and GPU memory estimate. / Прямоугольный холст каждой модели, ширина/высота, размер из PNG, оценка VRAM.
- Russian and English UI, hover help, FAQ, hotkey labels and documentation. / Русский и английский интерфейс, подсказки, FAQ, подписи клавиш и документация.
- Canvas and storage tests. / Тесты холста и хранилища.
- Experimental target: OBS 33.0.3 Windows x64. / Тестовая версия для OBS 33.0.3 Windows x64.

## 0.6.0
- Native dock, FAQ and hover help; volume-driven motion, PNG emotions and OBS hotkeys. / Док-панель, FAQ и подсказки, движение от громкости, эмоции и горячие клавиши OBS.

## 0.5.0
- Initial native PNGTuber source, audio markers, idle timers, model storage, basic motion and GPU texture preload. / Первый нативный источник, голосовые метки, IDLE, модели, движение и загрузка текстур в GPU.

