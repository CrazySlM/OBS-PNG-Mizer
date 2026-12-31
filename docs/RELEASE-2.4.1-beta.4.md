# OBS-PNG-Mizer 2.4.1-beta.4 · Resonance: Groove

**Экспериментальный предварительный релиз / Experimental pre-release · Windows x64 · OBS Studio 33.0.3 · MIZERPK1 schema 13**

- Анализ низких, средних и высоких частот с независимым обнаружением ударов. Выраженные басовые и среднечастотные транзиенты получают больший вес, чем высокочастотные звуки.
- Ритмическая сетка: короткое окно 5 с, длинное до 15 с, основной темп примерно 48–240 BPM. Сетка учитывает силу и фазу ударов, заполненность ритма, противодействует удвоению темпа и кратким сбивкам. Для первоначальной синхронизации требуются несколько согласованных оценок (обычно около 5 с, на медленном или сложном ритме дольше). При смене темпа синхронизация плавно корректируется.
- Пока ритм не определён, сохраняется непосредственная реакция на отдельные удары. При устойчивом темпе модель движется по ритмической сетке, игнорируя дополнительные звуки между ударами. Покачивание поочерёдно стало непрерывным, как движение маятника; пульсация и наклон в одну сторону тоже синхронизируются с сеткой. Параметр плавности регулирует форму движения. При потере ритма эффект плавно возвращается к непосредственной реакции, при тишине затухает. После последнего подтверждённого удара сетка может продолжиться примерно на два удара, затем отключается; mute, скрытие/отключение источника и перерыв аудиопакетов сбрасывают состояние.
- Новых настроек нет. Направление, угол, точка наклона, чувствительность, сила пульсации, отдельный источник музыки, микрофон, эмоции, IDLE и формат .pngmizer сохранены. Буфер самого звука, FFT и нейросети не используются.
- Синтетические проверки: устойчивые темпы 50–231 BPM, 44.1/48 кГц, басовые удары с высокочастотными и среднечастотными вставками, пропуски ударов, короткая громкая сбивка, переходы 120→180 и 120→240 BPM, 100 случайных последовательностей (около 0,48% времени временной фиксации на случайном темпе), тишина, плавность фазы и безопасная форма движения. Это не заменяет тест на реальных композициях в OBS. Основной музыкальный размер может быть неоднозначен, особенно в музыке без выраженных ударных, с синкопами либо переменным темпом. Воспроизведение и OBS могут вносить дополнительную задержку.
- Переход с beta.1–beta.3 вручную через архив; стабильный релиз и остальные задачи без изменений.

## English

- Three weighted frequency bands, independent transient detection; bass and midrange transients take priority over treble.
- Beat grid based on a rolling five-second window and up to fifteen seconds of history, roughly 48–240 BPM. Weighted phase fit and grid coverage resist double-time subdivisions and brief fills. Initial lock requires multiple consistent estimates (typically around five seconds, longer for slow or ambiguous rhythm). Continuous phase correction adapts to sustained tempo changes.
- Reactive motion until the main tempo is reliable. When locked, intervening transients no longer start individual motions. Alternating sway becomes continuous, with fixed-direction sway and pulse synced to the grid. Smoothing adjusts the motion shape. Loss of lock crossfades back to reactive motion; silence fades out. Up to around two additional beats may occur after the last confirmed beat before fade-out. Muting, detachment and discontinuous packets reset tracking.
- Existing source settings, voice, expressions, IDLE and package schema unchanged. No FFT, neural networks or raw audio buffering.
- Synthetic tests cover stable tempos, mixed-frequency transients, missed beats, fills, tempo changes including sustained double-time, 100 random interval sequences (about 0.48% of simulated time temporarily locked), silence and phase continuity. Real OBS playback and ambiguous musical meters still require testing.
- Update manually from earlier betas. The stable release is unchanged.

---

*Название / Named by ChatGPT: Groove: движение следует основному музыкальному ритму, а не каждому звуку. / Motion follows the musical groove rather than each transient.*
