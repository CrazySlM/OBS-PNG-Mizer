# OBS-PNG-Mizer 2.1.1

Windows x64 · OBS Studio 33.0.3

- Из библиотеки убрали диагностику модели, выборочный импорт и экспорт элементов. Полные модели по-прежнему можно импортировать и экспортировать. Предупреждение о пропавших PNG при сохранении осталось.
- Проверка обновлений запускается при каждом старте OBS и по кнопке в разделе **Общее → Обновления**. Суточного таймера больше нет. Автопроверку можно отключить.
- Запросы идут через системный WinHTTP. Если API GitHub недоступен, плагин проверяет последний стабильный выпуск через страницу релизов. В этом режиме предварительные версии не проверяются.
- Если оба запроса не прошли, видны коды ошибок. Кнопка **Все релизы** открывает GitHub в браузере.
- Установка остаётся ручной. Закройте OBS и распакуйте ZIP в папку OBS. Формат моделей не менялся.

## English

The library now imports and exports complete models only. The separate inspection tool was removed. Saving still warns about missing images.

Checks run on each OBS startup and on demand. Disable startup checks in **General → Updates**. Windows uses WinHTTP and falls back to the latest stable release page if the GitHub API fails. Error codes and a link to all releases are available in the editor. Installation remains manual.
