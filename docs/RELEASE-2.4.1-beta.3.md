# OBS-PNG-Mizer 2.4.1-beta.3 · Resonance: Phase Lock

**Экспериментальный предварительный релиз / Experimental pre-release · Windows x64 · OBS Studio 33.0.3 · MIZERPK1 schema 13**

- Гибридный детектор ритма: анализ обнаруженных ударов за последние 5 секунд, оценка среднего темпа (примерно 48–240 BPM), средней энергии ударов и ожидаемой фазы. Накопление от 3 секунд; разброс интервалов и пропущенные удары учитываются при оценке уверенности.
- Пока темп не определён, пульсация и покачивание реагируют как прежде. При устойчивом темпе движение начинается заранее, чтобы пик огибающей пришёлся ближе к очередному удару. При сбивке алгоритм переходит к обычной реакции и адаптируется. Допускается не более одного предсказанного движения после последнего обнаруженного удара; отключение, mute и перерыв аудиопакетов сбрасывают состояние.
- Все существующие настройки музыкальной реакции сохранены. Новых обязательных настроек нет. Микрофон, эмоции, IDLE и формат .pngmizer не меняются. Обработка выполняется без буфера самого звука, FFT и задержки аудиодорожки; хранится фиксированное число отметок.
- Ограничения беты: распознавание зависит от материала, чувствительности и стабильности темпа; сложные ритмы могут выглядеть иначе, чем ожидается. Реальное совпадение со слышимым звуком зависит также от OBS, звуковых задержек и частоты кадров. Перекрывающиеся огибающие могут изменить момент максимального наклона. Проверьте ровный бит, смену трека, тишину, оба режима и расход CPU непосредственно в OBS. Синтетические проверки 44.1/48 кГц, 90/120/180 BPM дали среднюю ошибку синхронизации огибающей 0–10 мс относительно обнаруженных ударов; это не замер воспроизведения OBS.
- Beta.1 и beta.2 не обнаруживают новую бету с тем же номером версии автоматически; скачайте пакет вручную. Стабильный релиз без изменений.

## English

- Hybrid rhythm detector: rolling five-second onset history, robust average tempo (roughly 48–240 BPM), mean onset energy and predicted beat phase. At least three seconds of consistent evidence are required before prediction.
- Pulse and sway initially react as before. Once the tempo is reliable, motion begins in advance of the next expected beat; unstable tempo falls back to onset-driven motion. At most one extra predicted motion can occur after the last detected onset. Muting, detachment and discontinuous audio packets reset the detector.
- Existing source settings, voice, expressions, IDLE and package schema are unchanged. No FFT, audio buffering or audio-track delay is introduced; only a fixed-size event history is stored.
- Experimental: tempo recognition depends on the track, sensitivity and regularity. Overlapping motion envelopes, playback latency and frame rate can affect the actual visual alignment. Synthetic 44.1/48 kHz tests at 90/120/180 BPM measured 0–10 ms mean envelope timing error relative to detected onsets, not OBS playback. Test real music, stop/start, both modes and CPU usage in OBS.
- Update manually from beta.1/beta.2; the stable release is unchanged.

---

*Название / Named by ChatGPT: Phase Lock: движение подстраивается под фазу распознанного ритма. / Motion locks to the detected beat phase.*
