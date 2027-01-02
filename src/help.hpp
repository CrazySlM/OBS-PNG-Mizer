// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
namespace mizer {
// Keep individual UTF-8 string literals below MSVC's 16380-byte limit.
inline const char *faqHtml=R"FAQ(
<h2>Редактор модели</h2>
<p><b>Предпросмотр</b> позволяет временно проверить эмоции, громкость, слои, анимации и сочетания. Эти действия не меняют сохранённую модель и эфир. Сброс теста возвращает исходное состояние. Для изменения модели откройте <b>Настройки модели</b>. Основная модель и эмоции расположены в одной строке. <b>Настройки плагина</b> содержат язык, обновления, FAQ и ресурсы.</p>
<p>Уровни громкости содержат спрайты и свои IDLE; эффекты и голос настраиваются для выбранного состояния. В Частях модели и Аксессуарах откройте нужную карточку. Постоянный цикл и отдельные события находятся внутри Анимации слоя. Образы создаются и редактируются только в Настройки модели → Общее → Образы.</p>
<p>Цвет каждой метки соответствует её порогу на единой шкале −60…0 дБ: от синего к красно-розовому. Ползунок теста меняет цвет по текущему значению. Наведите мышь на знак вопроса или выберите его клавишей Tab; Esc закрывает подсказку.</p>
<h2>Части модели</h2>
<p>Добавьте отдельные PNG, укажите, к чему прикрепить объект и задайте ось от нижнего центра холста. Скопируйте кадр и измените X, Y, масштаб или поворот. Поза меняется на границе кадра. Для синхронного движения задайте одинаковую длину циклов. Чтобы наследовать движение скрытого прикреплённого объекта, включите соответствующую настройку части.</p>
<p>При потере PNG отмените сохранение для ручного восстановления.</p>
<h2>Первый запуск</h2>
<p>Изменения сразу видны в источниках выбранной модели. Ctrl+S сохраняет их. При выходе без сохранения восстанавливается предыдущая версия.</p><p>В разделе Анимации откройте редактор кадров. Добавьте объект PNG, переместите его на холсте и скопируйте в следующий кадр при необходимости.</p>
<h3>Слои</h3><p>Добавьте PNG, GIF или последовательность кадров в разделе Части модели или Аксессуары. Укажите положение, размер, поворот и расположение перед или за аватаром. Порядок в списке определяет наложение внутри каждой группы: нижний элемент рисуется последним. В условиях активации отметьте «Показывать в быстрых действиях» для отдельных предметов, которыми хотите управлять в док-панели и предпросмотре. Горячие клавиши OBS для переключения и удержания доступны независимо от этой галочки. Дрожание, дыхание и качание отключаются отдельно. В разделе «Метки и положение» выберите допустимые уровни и настройте положение для каждой метки. Выберите состояние и отдельную метку в общей строке. «Все метки» применяет изменение положения ко всем уровням выбранного состояния, включая индивидуальные положения. Сброс в состоянии возвращает общие положения, а в основной модели при выборе всех меток — положение молчания. Ctrl и Shift выделяют несколько объектов в списке; перетаскивание перемещает выбранные объекты, не удваивая движение прикреплённых частей. Пустой список при включённом фильтре скрывает слой даже при удержании. IDLE разных слоёв независимы. Для появления скрытого слоя разрешите показ события на скрытом слое. За пределами выбранных меток событие прерывается. Активация: вручную, по эмоции, по диапазону активной метки или обоим условиям. Переключение вручную переопределяет автоматическое условие до его следующего изменения, удержание временно показывает слой.</p>
<h3>Вариации речи</h3><p>Добавьте PNG через «+ Вариации PNG» на выбранной метке (до 32 вместе с основным). В разделе Общее настройте вариации. Режим и интервал сохраняются в модели. По умолчанию PNG меняется при каждом входе на метку и каждую секунду при постоянной громкости. Можно оставить только вход или только таймер (40–5000 мс). IDLE приостанавливает смену.</p>
<ol>
<li>Добавьте источник <b>OBS-PNG-Mizer</b> в сцену OBS и расположите его как обычную картинку.</li>
<li>Откройте редактор OBS-PNG-Mizer через меню «Сервис». Это отдельное окно с обычной кнопкой разворачивания на весь экран. В «Док-панелях» доступна панель «PNG-Mizer: Быстрые действия».</li>
<li>В свойствах каждого источника OBS-PNG-Mizer выберите модель и микрофон.</li>
<li>В Настройки модели → Уровни громкости выберите крайнюю левую метку −60 дБ и нажмите «Выбрать PNG». Это изображение молчания.</li>
<li>Начните говорить. По шкале увидите громкость своего голоса. Добавьте метку для речи (например, −35 дБ) и назначьте ей PNG. Добавьте столько уровней, сколько нужно. Перетащите метку для изменения порога.</li>
<li>Для моргания выберите нужную метку, откройте IDLE и реакции и добавьте анимацию. Загрузите моргающий PNG, установите от 3 до 7 секунд и длительность 0,12 секунды. Повторите для других меток.</li>
</ol>
<h2>Точная настройка меток и IDLE</h2>
<p>Выберите голосовую метку и введите порог в поле под шкалой. Нажмите «Применить». Метки могут пересекаться при перетаскивании, но одинаковые значения запрещены. У каждой метки общий случайный таймер. Галочка «Отдельный таймер» исключает конкретный IDLE из общего и задаёт ему собственный интервал. Шанс 0% исключает PNG из выбора; 100% всегда запускает выбранное IDLE. При общем таймере сначала выбирается один включённый PNG с шансом выше 0%, затем проверяется его шанс. Новый интервал начинается после показа или неудачи.</p>
<h2>Размер источника</h2>
<p>В Настройки модели → Общее укажите ширину и высоту от 16 до 4096 пикселей (по умолчанию 512×512). Кнопка «Размер из PNG молчания» заполнит поля пропорциями исходной картинки; размер применяется сразу. PNG вписываются без растяжения, по центру снизу. При смене холста OBS может изменить размер источника в сцене; при необходимости поправьте трансформацию OBS.</p>
<p>Оценка текстур: ширина × высота × 4 байта × количество уникальных PNG. Например, 1024×512 — 2 МиБ на PNG. Во время загрузки новой модели нужна дополнительная память.</p>
)FAQ"
R"FAQ(<h2>Язык</h2>
<p>В Настройки плагина → Общее выберите Auto (OBS), Русский или English. Перезапустите OBS, чтобы применить язык.</p>
<h2>Дыхание и дрожание</h2>
<p>В Настройках модели откройте Эффекты и голос. Включите нужный эффект. Режим «По громкости» усиливает движение при речи. Для новых моделей оба эффекта по умолчанию включены в режиме «По громкости». Раскачивание задаётся в градусах (0 отключает его). Режим «Постоянное» работает даже в тишине.</p>
<h2>Эмоции</h2>
<p>Нажмите + рядом с основной моделью, затем настройте нужные PNG и параметры. Серые значения берутся из основной модели. Измените отдельное поле, чтобы задать собственное значение; «Сброс» возвращает общие настройки. Собственные метки появляются при первом изменении шкалы. Сброс меток сохраняет PNG и IDLE на совпадающих порогах. При добавлении первого собственного IDLE общий список заменяется; изменение унаследованного таймера или картинки в списке копирует список в эмоцию. «Без IDLE» явно отключает IDLE; «Вернуть общие анимации» возвращает наследование.</p>
<p>Выберите основную модель или эмоцию в общей строке состояния. Для эфира используйте док или горячие клавиши. Для быстрого переключения можно открыть док «PNG-Mizer: Быстрые действия» в OBS. Переключение и удержание доступны как отдельные горячие клавиши OBS (поиск PNG-Mizer).</p>
<h2>GIF и редактор кадров</h2>
<p>PNG/GIF принимает обычную картинку или GIF. GIF один раз превращается в последовательность PNG с длительностями кадров, хранится в модели и заранее загружается в VRAM. Основной образ зациклен, IDLE проигрывается один раз. Кнопка «Редактор кадров» позволяет добавлять PNG, менять порядок и длительность. До 180 кадров, до 256 MiB текстур на анимацию при импорте/редактировании, минимум 40 мс на кадр.</p>
<h2>Ручные анимации</h2><p>Укажите название рядом с «Включено». Док «PNG-Mizer: Быстрые действия» показывает все именованные IDLE текущей основной модели или активной эмоции независимо от громкости. Кнопка запускает один показ вне расписания; смена голосовой метки прерывает его. Выключенный автозапуск не мешает ручному запуску. Блоки «Эмоции» и IDLE можно скрывать независимо.</p>
<h2>Загрузка текстур</h2><p>Источник OBS держит текстуры текущего состояния и всех автоматически доступных уровней. При ручном переключении новый набор подготавливается заранее, предыдущий кадр остаётся видимым. Редактор при открытом предпросмотре загружает весь черновик; при скрытии освобождает его набор. Расход VRAM зависит от размеров изображений и недавно использованных текстур.</p><h2>Перенос моделей</h2>
<p>В библиотеке нажмите «Экспорт модели» для сохранения файла .pngmizer со всеми PNG, эмоциями и их настройками. «Импорт модели» добавляет новую модель. На новом ПК выберите микрофон и назначьте горячие клавиши OBS заново.</p>
<h2>Частые вопросы</h2>
<ul>
<li>Если модель не реагирует на голос, проверьте микшер OBS, привязку звука в свойствах источника и пороги в редакторе.</li>
<li><b>PNG не видно?</b> Проверьте базовую картинку, видимость источника в сцене и дождитесь окончания загрузки. Используйте PNG с прозрачным фоном.</li>
<li><b>Моргание слишком быстрое или долгое?</b> Интервал задаётся в секундах, как и длительность. 0,12 с = 120 мс. IDLE прерывается при смене громкости.</li>
<li><b>Где модели?</b> Кнопка «Открыть папку модели» в Настройки модели → Общее. Загруженные файлы копируются туда автоматически. При обновлении DLL модели сохраняются.</li>
<li><b>Как снизить нагрузку?</b> Закройте окно редактора, когда не нужен предпросмотр. Источник продолжит работать в сцене; текстуры остаются в видеопамяти. Размеры холста задаются в настройках модели. Большой холст увеличивает использование VRAM.</li>
</ul>
<h2>Поддержка разработки</h2><p><a href="https://boosty.to/crazyb0t">Boosty</a> · <a href="https://new.donatepay.ru/@CrazySim">DonatePay</a> · <a href="https://www.donationalerts.com/r/crazysim">DonationAlerts</a></p>
<h3>Как менять одежду и причёски?</h3>
<p>Укажите одинаковое имя группы и включите Один вариант. В Настройки модели → Общее → Образы выберите сочетание, запомните его, нажмите Применить и сохраните модель. Готовые образы доступны в доке «Аксессуары и образы» и предпросмотре. Все ручные элементы и сетка сочетаний остаются в редакторе образов. Для нескольких аксессуаров выключите Один вариант. Кнопка Все завершает изолированный просмотр.</p>
<hr><p><b>OBS-PNG-Mizer</b> · Идея и проект: CrazySlM. Реализация и документация совместно с ChatGPT (OpenAI). GPL-2.0-or-later.</p>
)FAQ";
inline const char *faqHtmlEn=R"FAQ(
<h2>Model editor</h2>
<p><b>Preview</b> temporarily tests expressions, volume, layers, animations and combinations. Test actions do not change the saved model or live OBS sources. Reset test restores the initial state. Edit in <b>Model settings</b>. The base model and expressions share one strip. <b>Plugin settings</b> contains language, updates, FAQ and resources.</p>
<p>Voice levels contain their own sprites and idle events; Effects and voice applies to the selected state. Under Model parts or Accessories, expand a card, then Layer animation to edit the continuous loop or individual events. Create and edit looks only in Model settings → General → Looks.</p>
<p>Each marker color corresponds to its threshold on the common −60 to 0 dB scale, from blue to rose. The test slider changes color with its current value. Hover a question mark or focus it with Tab; Esc dismisses the help.</p>
<h2>Model parts</h2>
<p>Add PNG parts, choose a parent and set the pivot relative to the bottom centre. Duplicate frames and edit offset, rotation and scale. The pose changes at frame boundaries. Enable Follow hidden parent to inherit motion when the parent is hidden. If a PNG is missing, cancel saving to restore it manually.</p>
<h2>First run</h2>
<p>Edits appear live. Ctrl+S saves the model. Discard restores the last saved version. Add temporary objects in the IDLE frame editor and drag them on the canvas.</p>
<h3>Layers</h3><p>Add PNG, GIF or a frame sequence in Layers. Set position, scale, angle and front/back placement. Lower entries in each group are drawn last. Under Activation conditions, enable Show in quick actions for individual items you want to control in the dock and preview. OBS toggle/hold hotkeys are available independently of this setting. Toggle shake, breathing and sway separately. Under Markers and placement, select allowed levels and override placement per marker. Uncheck to reset. An empty restricted list hides even held layers. Layer idle events run independently. Enable Reveal hidden layer for temporary appearances. Leaving the allowed markers cancels the event. Activation: manual, emotion, active marker range, or both conditions. Toggle overrides the automatic condition until it changes; hold temporarily shows the layer.</p>
<h3>Voice variations</h3><p>Add PNGs via + PNG variations on a marker (up to 32 including the base). The model stores its own mode and interval. By default the PNG changes on every marker entry and every second at steady volume. You can also choose entry only or timer only (40–5000 ms). Idle pauses cycling.</p>
<ol>
<li>Add an <b>OBS-PNG-Mizer</b> source to your OBS scene and position it like an image.</li>
<li>Open OBS-PNG-Mizer from the Tools menu. The editor is a regular maximizable window. The Docks menu contains PNG-Mizer: Quick actions.</li>
<li>Choose a model and audio input in each OBS source’s properties.</li>
<li>In Model settings → Voice levels, select the leftmost −60 dB marker and click Choose PNG. This is the silent image.</li>
<li>Speak and watch the meter. Add a marker for speech (for example, −35 dB) and assign a PNG. Add as many levels as you need. Drag markers to adjust thresholds.</li>
<li>For blinking, select the desired marker, open Idle and reactions and add an animation. Add a blinking PNG, set the interval to 3–7 seconds and duration to 0.12 seconds. Repeat for other markers.</li>
</ol>
<h2>Exact markers and idle timing</h2>
<p>Select a marker and type its threshold below the meter, then Apply. Markers may cross when dragged, but duplicate thresholds are not allowed. Every marker has a shared random timer. Enable Independent timer on a specific idle to give it a separate countdown instead. Chance 0% excludes an image; 100% always triggers when selected. The shared timer chooses one enabled PNG with positive chance, then rolls its chance. A new interval starts after playback or a failed roll.</p>
<h2>Source size</h2>
<p>In Model settings → General, choose a width and height between 16 and 4096 pixels (default 512×512). <b>Size from silent PNG</b> fills the fields from the original image; the new size applies live. PNGs fit the canvas without stretching, aligned bottom-center. OBS may change the source size in your scene; adjust its transform if needed.</p>
<p>Estimated texture memory: width × height × 4 bytes × unique PNG count. For example, 1024×512 requires 2 MiB per PNG. Extra RAM and VRAM are used while loading a model.</p>
)FAQ"
R"FAQ(<h2>Language</h2>
<p>Choose Auto (OBS), Russian or English in Plugin settings → General. Restart OBS to apply the language.</p>
<h2>Breathing and shake</h2>
<p>Open Model settings → Effects and voice. Enable the desired effect. By volume increases motion during louder speech. New models default to both effects on in By volume mode. Sway is optional; 0 disables it. Always also works in silence.</p>
<h2>Emotions</h2>
<p>Click + next to Base model in Model settings, then choose PNGs and edit settings. Gray values are inherited from the base model. Edit a field to override it; Reset restores shared settings. The first marker edit creates independent markers. Resetting markers retains PNG and idle overrides on matching thresholds. Adding the first custom idle replaces the shared list; editing an inherited timer or list item copies the list into the emotion. Disable idle explicitly turns idle off; Reset to shared animations restores inheritance.</p>
<p>Select the base model or an expression in the state strip. For live control use the dock or OBS hotkeys. Open PNG-Mizer: Quick actions in the OBS Docks menu for quick switching. Toggle and hold have separate OBS hotkeys (search PNG-Mizer).</p>
<h2>GIF and frame editor</h2>
<p>PNG/GIF accepts static images or GIF. GIF is decoded once on import into timed PNG frames stored in the model and preloaded to VRAM. Base clips loop; idle plays once. Frame editor lets you add PNGs, reorder frames and set durations. Up to 180 frames, 256 MiB texture budget per clip on import/edit, minimum 40 ms per frame.</p>
<h2>Manual animations</h2><p>Enter a name next to Enabled. The PNG-Mizer: Quick actions dock shows all named idle events of the active model/emotion, regardless of volume. Click to play once outside the schedule; changing voice marker interrupts playback. Automatic playback can be disabled without disabling the manual button. Emotion and idle sections can be hidden independently.</p>
<h2>Contextual placement</h2><p>Select a model state and voice marker. All levels edits every marker in that state, replacing custom poses. Reset All in an expression restores the corresponding base poses; Reset All in the base model uses its silence pose. Ctrl and Shift select multiple objects for move, reorder and delete. The object reveal control affects only the canvas.</p><h2>Texture loading</h2><p>The OBS source loads the current state and automatically reachable voice levels. Manual switches prepare a new set before displaying it. The editor loads the whole draft while preview is active and releases it when hidden. VRAM depends on cropped image dimensions and recently used textures.</p><h2>Transfer models</h2>
<p>Use Export model in the library to save a .pngmizer package with all PNGs, emotions and settings. Import model creates a new model. Re-select the microphone and assign OBS hotkeys on the destination PC.</p>
<h2>Troubleshooting</h2>
<ul>
<li>Check the OBS mixer, source audio assignment and voice thresholds if the model does not respond.</li>
<li><b>No PNG visible?</b> Check the silent image and source visibility in OBS and wait for loading. Use transparent PNGs.</li>
<li><b>Blink too fast or too slow?</b> Intervals and durations use seconds. 0.12 seconds equals 120 ms. Idle stops when the voice level changes.</li>
<li><b>Where are my models?</b> Open the model folder in Model settings → General. Imported files are copied automatically. Updating the DLL preserves your models.</li>
<li><b>Reduce CPU usage?</b> Disable Preview or close the editor when it is not needed. The source continues to work in OBS. Textures remain in VRAM; larger canvases consume more VRAM.</li>
</ul>
<h2>Support development</h2><p><a href="https://boosty.to/crazyb0t">Boosty</a> · <a href="https://new.donatepay.ru/@CrazySim">DonatePay</a> · <a href="https://www.donationalerts.com/r/crazysim">DonationAlerts</a></p>
<h3>How can I switch hair and clothing?</h3>
<p>Enter the same group name for alternatives and enable Exclusive. Open Model settings → General → Looks, save a combination, press Apply and save the model. Switch saved looks in the Accessories & looks dock or try them in preview. All manual items and the combination gallery remain in the look editor. Disable Exclusive for multiple accessories. Click All to exit solo view.</p>
<hr><p><b>OBS-PNG-Mizer</b> · Idea and project: CrazySlM. Implementation and documentation in collaboration with ChatGPT (OpenAI). GPL-2.0-or-later.</p>
)FAQ";
}

