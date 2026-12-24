## OBS-PNG-Mizer v1.0.0 (тестовый / test pre-release)

Windows x64, целевая версия OBS Studio 33.0.3.

- Мгновенное применение аудиоисточника, сглаживания, задержки спада и гистерезиса. Сохранение закрепляет изменения, отмена возвращает прежние. Визуальные изменения ждут сохранения.
- Вариации PNG для одной метки громкости, случайные циклы без повторов. Интервал общий, 150 мс по умолчанию, 40–5000 мс. IDLE временно приостанавливает смену.
- Автоматическая активация слоёв по эмоции, активной метке громкости или обоим условиям. Ручные кнопки и бинды остаются.
- Схема 8, импорт пакетов схем 4–7. Создайте резервную копию модели перед обновлением.
- Сборки и автоматические тесты на нескольких SDK OBS. Реальную работу в OBS следует проверить вне эфира.

EN: Live audio tuning, shuffled voice PNG variations with a shared interval, automatic layer activation rules, schema 8 with backwards import support, multi-SDK compatibility CI.

Install: close OBS, back up model data, merge obs-plugins and data into the OBS directory. The release ZIP targets OBS 33.0.3. See INSTALL.md and INSTALL.en.md for validation. Other SDK builds are available via Actions; runtime compatibility is not guaranteed.
