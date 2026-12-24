## OBS-PNG-Mizer v1.0.0 (стабильный / stable release)

Windows x64, целевая версия OBS Studio 33.0.3.

- Мгновенное применение аудиоисточника, сглаживания, задержки спада и гистерезиса. Сохранение закрепляет изменения, отмена возвращает прежние. Визуальные изменения ждут сохранения.
- Вариации PNG для одной метки громкости, случайные циклы без повторов. Интервал общий, 150 мс по умолчанию, 40–5000 мс. IDLE временно приостанавливает смену.
- Автоматическая активация слоёв по эмоции, активной метке громкости или обоим условиям. Ручные кнопки и бинды остаются.
- Схема 8, импорт пакетов схем 4–7. Создайте резервную копию модели перед обновлением.
- Автоматические тесты на нескольких SDK OBS пройдены. Работа релизной версии в OBS подтверждена владельцем проекта 24.12.2026.

EN: Live audio tuning, shuffled voice PNG variations with a shared interval, automatic layer activation rules, schema 8 with backwards import support, multi-SDK compatibility CI. The owner manually tested the released build in OBS and confirmed that it works on 2026-12-24.

Install: close OBS, back up model data, merge obs-plugins and data into the OBS directory. The release ZIP targets OBS 33.0.3. See INSTALL.md and INSTALL.en.md for installation. Other SDK builds are available via Actions; runtime compatibility is not guaranteed.

Для создания готовых моделей с помощью нейронок: [промпт / AI model prompt](https://github.com/CrazySlM/OBS-PNG-Mizer/blob/main/AI-PROMPT.md).
