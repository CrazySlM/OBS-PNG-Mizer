# OBS-PNG-Mizer 2.4.0 · Context Shift

**OBS Studio 33.0.3 · Windows 10/11 x64 · MIZERPK1 schema 13**

## Что изменилось

- Настройки положения и видимости частей модели и аксессуаров зависят от активного состояния и метки громкости. Выберите «Все метки», чтобы применить положение ко всем уровням, включая индивидуальные настройки. Сброс возвращает общие положения; для всех меток основной модели используется положение молчания.
- Общий список объектов с множественным выбором (Ctrl, Shift), перемещением, изменением порядка и удалением, копированием и вставкой положения. При групповом перемещении прикреплённых объектов учитываются связи. В библиотеке доступно массовое удаление моделей с проверкой источников OBS и актуального выбора.
- Автоматические IDLE и ручные анимации разделены; цикличная анимация выделена отдельно. Обновлены названия и подсказки.
- Выборочная загрузка текстур: источник OBS подготавливает активное состояние и автоматически достижимые варианты громкости, а ручное переключение ожидает готовности нового набора. Предыдущие текстуры не удаляются до переключения. Недавно использованные текстуры могут временно оставаться в ограниченном кэше. Это не гарантия определённого значения VRAM или ускорения CPU; эффект зависит от модели.
- Схема экспорта 13. Импорт схем 4–12 сохранён. Перед обновлением рекомендуется сделать копию оригинальных моделей: новые пакеты не откроются в прежних версиях плагина.

Перед эфиром проверьте свои модели и сочетания в OBS. Скриншоты используют анонимные тестовые данные. Массовая работа со списками вариантов и анимаций, отдельное дерево связей и сравнительные замеры ресурсов остаются в планах.

## English

- Context-specific object pose and visibility by model state and voice level; All levels replaces marker-specific poses. Reset restores shared placement, or the silence pose for all levels in the base.
- Ctrl/Shift selection, moving, reordering, deleting objects and copying poses; bulk model deletion validates the current selection and OBS sources.
- Separate automatic idle, manual and loop animation categories; clearer labels and help.
- Selective texture preparation keeps the current state and automatically reachable variants available, preparing the new set before manual changes. A bounded warm cache can retain recently used textures. The resource impact depends on the model; no measured performance gain is claimed.
- Export schema 13; schema 4–12 imports remain supported. Back up original models before updating; new packages are not compatible with older plugin versions.

Test your models in OBS off-stream. Bulk animation/variant-list editing, a separate hierarchy view and comparative resource profiling remain future work.

---

*Название / Named by ChatGPT: Context Shift — смена контекста состояния и громкости, а Shift используется для множественного выделения. / State- and volume-aware context changes, plus Shift multi-selection.*
