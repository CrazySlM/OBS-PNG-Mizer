# Changelog / История изменений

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
