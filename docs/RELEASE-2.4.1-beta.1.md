# OBS-PNG-Mizer 2.4.1-beta.1 · Resonance

**Предварительный релиз / Pre-release · Windows x64 · OBS Studio 33.0.3 · MIZERPK1 schema 13**

## Музыкальная пульсация

- В свойствах источника OBS-PNG-Mizer включите «Реакция на музыку», выберите второй источник звука и настройте силу (0–15%), чувствительность к ритму и плавность. По умолчанию эффект выключен. Музыкальный источник должен быть активен в OBS.
- Лёгкий детектор ритмических ударов анализирует резкие изменения энергии с акцентом на низкие частоты; модель плавно пульсирует целиком, включая её аксессуары, части и IDLE. Это не BPM-трекер: результат зависит от композиции и настроек.
- Настройки хранятся в конкретном источнике OBS. Микрофон, артикуляция, эмоции, анимации и формат .pngmizer не изменяются.
- При отключении или отсутствии сигнала пульсация затухает. Дополнительные текстуры не создаются; анализ не ведётся, когда эффект выключен или источник модели скрыт.
- Оставьте немного свободного места вокруг модели, если её изображение занимает весь холст. Проверьте силу пульсации, задержку и нагрузку с любимой музыкой вне эфира. Работа на реальных музыкальных треках и в запущенном OBS требует пользовательской проверки.

Это отдельная бета, остальные задачи не включены. Стабильный релиз 2.4.0 остаётся доступен.

## English

- In OBS-PNG-Mizer source properties, enable **React to music**, select a separate audio source and adjust pulse strength (0–15%), beat sensitivity and smoothing. Off by default. The selected music source must be active in OBS.
- Lightweight bass-weighted onset detection drives a shared, smooth scale pulse for the entire model, including its parts, accessories and IDLE overlays. It is not a tempo/BPM tracker; results depend on the music and sensitivity.
- Settings are per OBS source. Voice/lip sync, expressions, animations and model package schema are unchanged.
- The pulse settles when disabled or when audio stops. No additional textures are created. No analysis while the effect is disabled or the model source is hidden.
- Leave some space around the model if it fills the canvas. Test with your own music off-stream, including latency and CPU usage. Actual OBS runtime testing and real-world music testing remain necessary.

This opt-in beta contains only the music feature; stable 2.4.0 remains available.

---

*Название / Named by ChatGPT: Resonance — модель визуально резонирует с ритмом музыки. / The model visually resonates with the beat.*
