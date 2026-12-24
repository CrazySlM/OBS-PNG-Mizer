## OBS-PNG-Mizer v0.10.0 (тестовый / test pre-release)

Windows x64, OBS Studio 33.0.3.

- Явное сохранение изменений модели, защита от случайной потери черновика.
- Общий аудиоисточник по умолчанию при создании и импорте, индивидуальные источники сохраняются.
- Дополнительные PNG/GIF/кадровые слои с общим движением, положением, масштабом, поворотом, отдельным блоком дока и горячими клавишами переключения/удержания.
- Удаление IDLE внизу карточки с подтверждением.
- Формат пакета schema 7; импорт старых пакетов schema 4–6.

EN: Explicit draft Save, default audio for model creation/import, independent animated accessory layers with shared motion and native OBS toggle/hold hotkeys, safe idle deletion, schema 7 packages.

Install: close OBS, extract the ZIP, merge obs-plugins and data into the OBS directory. Back up model data first. This release is built and automatically tested by GitHub Actions; actual OBS rendering and UI require manual verification. / Требуется ручная проверка работы в OBS. See INSTALL.md and INSTALL.en.md.
