# OBS-PNG-Mizer 2.3.0

**OBS Studio 33.0.3 · Windows x64 · MIZERPK1 schema 12**

## Интерфейс

- Предпросмотр: тест громкости, основное состояние и эмоции в одной полосе, быстрые тесты видимости слоёв, IDLE и событий, примерка образов и сочетаний. Сброс возвращает исходное состояние. Тесты не затрагивают сохранённую модель или источники OBS.
- Настройки модели: единственный редактор. У каждой метки громкости собственные спрайты, вариации и IDLE. Эффекты и голос относятся к выбранному состоянию. Части и аксессуары настраиваются только здесь, а редактирование кадров цикла и отдельных событий находится внутри «Анимация слоя».
- Настройки плагина: язык, обновления, FAQ и ресурсы.
- Образы создаются и редактируются в общих настройках модели; предпросмотр позволяет только примерять их. Сохранены привязки к частям, позиции по меткам, группировка, порядок слоёв, импорт GIF/PNG и покадровые трансформации.
- Подсказки RU/EN, сворачиваемые карточки с локальным состоянием, раздвигаемые панели, сохранение и отмена черновика. Док быстрых действий для эфира сохранён.

Формат моделей не менялся. Импорт схем 4–12 сохраняется, включая модели 1.0+. Проверьте обновление вне эфира. Скриншоты в релизе используют анонимные тестовые модели.

## English

- Three workspaces: Preview, Model settings and Plugin settings. Preview actions are isolated from live OBS sources and saved settings.
- The base model and expressions share one state strip. Voice levels contain sprites, variations and idle events; per-state effects use one editor.
- Part and accessory settings are edited once; continuous frame loops and one-shot events are nested under Layer animation.
- Look editing remains in model settings; preview supports temporary layer, idle, event and outfit tests plus the combination gallery.
- Plugin-wide language, updates, help and resource diagnostics are separate. Existing source controls, dock, model import/export and draft persistence remain available.
- Model schema 12 is unchanged, with import compatibility for schemas 4–12. Test in OBS off-stream before use.
