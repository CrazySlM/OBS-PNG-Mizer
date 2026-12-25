## OBS-PNG-Mizer 1.3.0

Теперь в сцене могут одновременно говорить несколько персонажей. Создайте отдельный источник OBS-PNG-Mizer для каждого и выберите в его свойствах модель и звук. У каждого источника свои реакции на голос и состояние анимации.

![Редактор 1.3 с двумя демонстрационными моделями и открытой шкалой громкости](https://github.com/CrazySlM/OBS-PNG-Mizer/releases/download/v1.3.0/editor-1.3.png)

### Редактор

- Слева расположена библиотека с поиском, созданием, копированием, переименованием, импортом, экспортом и удалением. В центре можно увеличить предпросмотр и проверить реакцию на громкость без микрофона. Справа находятся настройки.
- Цветные кнопки сверху показывают название уровня или порог в дБ. Нажмите **Шкала**, чтобы перетащить метку. Перетащите её на соседнюю, чтобы поменять уровни местами.
- При переключении вкладок выбранный уровень сохраняется. Кнопка **Показать неактивные** возвращает скрытые элементы.
- Изменения видны сразу в источниках с этой моделью. **Ctrl+S** сохраняет их. При закрытии или смене модели можно сохранить изменения, отменить их или продолжить редактирование.

### Анимации и производительность

- В редакторе кадров IDLE можно добавить временный PNG, скопировать его из предыдущего кадра и перемещать мышью. Задайте размер, поворот, прозрачность и порядок. При завершении IDLE объекты исчезают.
- Выбирайте автоматический или ручной запуск, разрешайте оба варианта и решайте, прерывать ли IDLE при смене уровня.
- В доке быстрых действий можно выбрать источник. Одинаковые текстуры одной модели используются совместно. Скрытые источники приостанавливают анимацию.

**Обновление.** Закройте OBS и установите архив Windows x64 для OBS 33.0.3. До обновления сохраните копии моделей и коллекции сцен. Поддерживается импорт пакетов схем 4–10. Новые пакеты используют схему 10 и требуют версии 1.3 или новее. После обновления проверьте звук в свойствах каждого источника.

## English

Create a separate OBS-PNG-Mizer source for each character and select its model and audio input in source properties. The new editor includes a searchable library, zoomable preview, draggable volume thresholds and per-level controls. Changes appear live. Save with **Ctrl+S** or discard them when closing.

IDLE frames now support temporary PNG objects with position, scale, rotation, opacity and stacking order. Quick actions can target an individual source. Sources using the same model share GPU textures and hidden players pause animation.

Back up your models and scene collection before installing the Windows x64 build for OBS 33.0.3. Import supports schemas 4–10. New exports require 1.3 or later. Check source audio assignments after upgrading.
