OBS-PNG-Mizer | ПРОЧИТАЙ МЕНЯ
Windows 10/11, OBS Studio x64
Русский / English (below)

========================================
1. СКАЧИВАНИЕ И РАСПАКОВКА
========================================

1. На странице релиза GitHub скачайте архив с названием
   "Плагин тут / Plugin here" с номером версии (ZIP).
   Если GitHub сохраняет техническое имя файла, ориентируйтесь
   на название на странице релиза.
   Архивы с пометкой source или Source code скачивать не нужно:
   это исходный код для разработчиков, а не установщик.
2. Закройте OBS Studio. Если OBS запущен через Steam, закройте
   само приложение OBS, выходить из Steam не обязательно.
3. Откройте папку, куда скачался ZIP (обычно "Загрузки").
4. Нажмите правой кнопкой мыши (ПКМ) по архиву и выберите
   "Извлечь все..." -> "Извлечь".
5. Откройте распакованную папку. Внутри найдите папку
   obs-png-mizer и этот текстовый файл.
   Не пытайтесь запускать DLL и не копируйте сам ZIP в OBS.

========================================
2. OBS 33 И НОВЕЕ: ОБЫЧНЫЙ OBS И STEAM
========================================

Это рекомендуемый способ. Для обычной и Steam-версии OBS
на Windows путь один и тот же. Папку установки OBS искать
для этого способа не нужно.

1. Нажмите клавиши Win + E (откроется Проводник).
2. Нажмите Ctrl + L (выделится адресная строка сверху).
3. Скопируйте туда этот адрес и нажмите Enter:

   %ProgramData%\obs-studio

   Не путайте ProgramData с Program Files. Папка ProgramData
   обычно скрыта, поэтому проще вводить адрес напрямую.
4. Если папки obs-studio нет, откройте %ProgramData% и создайте
   в ней папку obs-studio. Для создания папки нажмите ПКМ
   в пустом месте -> Создать -> Папку.
5. Внутри obs-studio найдите папку plugins. Если её нет,
   создайте её с точным названием plugins.
6. Вернитесь к распакованному архиву, выделите ЦЕЛУЮ папку
   obs-png-mizer, нажмите Ctrl + C.
7. Откройте папку %ProgramData%\obs-studio\plugins
   и нажмите Ctrl + V.
8. Если Windows спрашивает, заменить ли файлы или разрешить
   копирование с правами администратора, подтвердите.
9. Проверьте, что получилась именно такая структура:

   %ProgramData%\obs-studio\plugins\obs-png-mizer\obs-png-mizer.dll
   %ProgramData%\obs-studio\plugins\obs-png-mizer\data\

   Внутри obs-png-mizer должна лежать DLL, а не ещё одна
   одноимённая папка. Не кладите DLL непосредственно в plugins.
10. Запустите OBS Studio. Если обновляете старую установку,
    сначала прочитайте раздел 5.

========================================
3. КАК НАЙТИ ПАПКУ С УСТАНОВЛЕННЫМ OBS
========================================

Она понадобится при переходе со старого способа установки,
удалении прежней копии или установке на старую версию OBS.

ОБЫЧНАЯ ВЕРСИЯ (скачана с obsproject.com):
- Найдите ярлык OBS Studio на рабочем столе.
- Нажмите ПКМ по ярлыку -> "Расположение файла".
- Если такого пункта нет, выберите "Свойства" и нажмите
  "Расположение файла" на вкладке "Ярлык".
- Откроется папка с obs64.exe, часто
  C:\Program Files\obs-studio\bin\64bit.
- Если вы в папке bin\64bit, поднимитесь на ДВА уровня:
  нажмите Alt + стрелка вверх два раза.
- Если открылся другой ярлык, нажмите ПКМ по нему
  -> "Расположение файла" ещё раз.
- В корневой папке OBS обычно есть папки bin, data и
  obs-plugins (либо core/plugins в новых версиях).
- Если ярлыка на рабочем столе нет, нажмите Win, введите
  OBS Studio, нажмите ПКМ по результату -> "Открыть
  расположение файла", затем повторите действия выше.

STEAM-ВЕРСИЯ:
- Откройте Steam -> "Библиотека".
- Найдите OBS Studio в списке слева.
- Нажмите ПКМ по OBS Studio -> "Управление" ->
  "Просмотреть локальные файлы".
- Другой способ: ПКМ -> "Свойства" -> "Установленные файлы"
  -> "Обзор".
- Steam сам откроет реальную папку установки. Она может
  находиться на любом диске, не обязательно C:.
  Не ищите её вручную по случайному адресу из интернета.

========================================
4. OBS 32: СТАРЫЙ СПОСОБ (ЕСЛИ НУЖЕН)
========================================

OBS 32 не поддерживает новую структуру OBS 33. Этот способ
также подходит для старых установок OBS 32 из Steam.
По возможности используйте актуальную стабильную OBS.

1. При закрытом OBS найдите его корневую папку по разделу 3.
2. В распакованном архиве откройте папку obs-png-mizer.
3. Скопируйте файл obs-png-mizer.dll в папку
   obs-plugins\64bit внутри корневой папки OBS.
4. В корневой папке OBS откройте data\obs-plugins.
   Создайте здесь папку obs-png-mizer, если её ещё нет.
5. Из архива откройте obs-png-mizer\data, выделите всё
   содержимое (Ctrl + A), скопируйте (Ctrl + C) и вставьте
   (Ctrl + V) в созданную папку data\obs-plugins\obs-png-mizer.
   Сами файлы должны лежать в ней, без лишней папки data.
6. Подтвердите замену файлов, если обновляете версию.
7. Запустите OBS.

Для Portable OBS 33+: вместо ProgramData (раздел 2) создайте
папку plugins в корне конкретной переносной OBS и скопируйте
в неё целиком папку obs-png-mizer из архива.

========================================
5. ОБНОВЛЕНИЕ И ПЕРЕХОД СО СТАРОЙ УСТАНОВКИ
========================================

1. Закройте OBS. При желании заранее экспортируйте модели
   через кнопку "Экспорт модели" в редакторе плагина.
2. Если ранее установили плагин по разделу 2, просто
   скопируйте новую папку obs-png-mizer поверх старой.
   Согласитесь на объединение папок и замену файлов.
3. Если переходите на OBS 33+ со старой установки:
   - Найдите корневую папку OBS по разделу 3.
   - В ней проверьте наличие obs-plugins\64bit\obs-png-mizer.dll
     и data\obs-plugins\obs-png-mizer.
   - Также проверьте старую папку
     %ProgramData%\obs-studio\plugins\obs-png-mizer\bin\64bit.
   - Если прежние файлы есть, перенесите только файлы/папку
     этого плагина в отдельную резервную папку вне OBS.
     Не удаляйте общие папки data, obs-plugins или plugins!
   - Установите новую папку по разделу 2. Не держите две
     копии DLL в разных местах.
4. Запустите OBS, проверьте, что модели и настройки на месте.
   Если всё работает, резервную копию старой DLL можно удалить.

Не удаляйте папку пользовательской конфигурации OBS
(%APPDATA%\obs-studio). В ней хранятся сцены и настройки;
файлы моделей плагина тоже хранятся отдельно от DLL.
При обычной замене плагина они сохраняются.

========================================
6. ПЕРВЫЙ ЗАПУСК
========================================

1. Откройте OBS и выберите сцену.
2. В блоке "Источники" нажмите +.
3. Выберите OBS-PNG-Mizer, нажмите OK.
4. Откройте "Сервис" -> OBS-PNG-Mizer для редактора моделей.
5. Импортируйте готовую модель или создайте новую.
6. В свойствах источника выберите модель и нужный микрофон.
7. Для управления в эфире откройте "Док-панели" и выберите
   панель PNG-Mizer: Быстрые действия.

Если источника нет, проверьте путь к DLL по разделу 2 или 4,
версию OBS ("Справка" -> "О программе") и перезапустите OBS.
Журнал можно найти в "Справка" -> "Файлы журнала".
Проверьте плагин вне эфира перед первым использованием.

========================================
7. УДАЛЕНИЕ
========================================

Закройте OBS. Удалите только папку
%ProgramData%\obs-studio\plugins\obs-png-mizer
(для OBS 33+). При старом способе удалите только DLL
obs-plugins\64bit\obs-png-mizer.dll и папку
data\obs-plugins\obs-png-mizer внутри OBS.
Для Portable удалите только plugins\obs-png-mizer в её корне.
Не удаляйте пользовательскую конфигурацию OBS.

Исходный код и лицензия: страница этого релиза на GitHub.
Лицензия и сведения об авторах также находятся в data.
https://github.com/CrazySlM/OBS-PNG-Mizer/releases

========================================
ENGLISH | READ ME
========================================

1. Download the plugin ZIP labelled "Плагин тут / Plugin here"
   followed by the version (not Source code). Close OBS, right-click the ZIP, select
   Extract All, and open the extracted folder.
2. OBS 33+ (both regular and Steam, non-portable):
   Press Win+E, then Ctrl+L, type %ProgramData%\obs-studio
   and press Enter. Create the obs-studio/plugins directories
   if they are missing. Copy the entire extracted obs-png-mizer
   folder into plugins (Ctrl+C, Ctrl+V). Confirm file replacement
   and administrator permission if requested. The DLL must be
   at %ProgramData%\obs-studio\plugins\obs-png-mizer\obs-png-mizer.dll,
   with the data folder alongside it.
3. To locate installed OBS for legacy installation or cleanup:
   Regular OBS: right-click the desktop shortcut and select
   Open file location, or Properties -> Open File Location.
   If it opens bin\64bit, go up two levels (Alt+Up twice).
   If a shortcut opens instead, repeat Open file location
   on that shortcut. Or search OBS Studio in Start and use
   Open file location.
   Steam OBS: Library -> right-click OBS Studio -> Manage ->
   Browse local files (or Properties -> Installed Files ->
   Browse). Steam opens the actual installation directory.
4. OBS 32 legacy installation: copy obs-png-mizer.dll from
   the extracted folder into OBS's obs-plugins\64bit.
   Copy the CONTENTS of obs-png-mizer\data into OBS's
   data\obs-plugins\obs-png-mizer (create it if missing).
   Do not add a second nested data folder.
   Portable OBS 33+: use plugins in the portable OBS root
   instead of ProgramData and copy the whole plugin folder.
5. Update with OBS closed. Replace the plugin folder; confirm
   merging/replacing files. When migrating from the legacy
   setup, back up only the old obs-png-mizer.dll and plugin
   data folder outside OBS (including old ProgramData
   obs-png-mizer\bin\64bit, if present). Install the new
   layout and check that models are intact. Do not remove
   %APPDATA%\obs-studio (user configuration).
6. Run OBS, add OBS-PNG-Mizer via Sources -> +, open its
   editor through Tools -> OBS-PNG-Mizer and select model
   and microphone in source properties. Test off-stream.
7. To uninstall, close OBS and remove only the installed
   obs-png-mizer plugin folder, or the legacy DLL and
   plugin-specific data folder described above.
   Never delete shared OBS folders or user configuration.
8. Source code is downloadable separately from the same
   GitHub release; license and author notices are in data.
