// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
namespace mizer {
inline const char *faqHtml=R"FAQ(
<h2>Первый запуск</h2>
<ol>
<li>Добавьте источник <b>OBS-PNG-Mizer</b> в сцену OBS и расположите его как обычную картинку.</li>
<li>Откройте редактор OBS-PNG-Mizer через меню «Сервис». Это отдельное окно с обычной кнопкой разворачивания на весь экран. В «Док-панелях» доступна панель «PNG-Mizer: Эмоции».</li>
<li>Выберите модель и откройте вкладку «Настройки». Укажите аудиоисточник OBS (микрофон или Voicemeeter).</li>
<li>Выберите крайнюю левую метку −60 дБ и нажмите «Выбрать PNG». Это изображение молчания.</li>
<li>Начните говорить. По шкале увидите громкость своего голоса. Добавьте метку для речи (например, −35 дБ) и назначьте ей PNG. Добавьте столько уровней, сколько нужно. Перетащите метку для изменения порога.</li>
<li>Для моргания выберите нужную метку и нажмите «+ IDLE». Загрузите моргающий PNG, установите от 3 до 7 секунд и длительность 0,12 секунды. Повторите для других меток.</li>
</ol>
<h2>Точная настройка меток и IDLE</h2>
<p>Выберите голосовую метку и введите порог в поле под шкалой. Нажмите «Применить». Метки могут пересекаться при перетаскивании, но одинаковые значения запрещены. Для IDLE выберите отдельные таймеры или общий случайный таймер. Шанс 0% исключает PNG из выбора; 100% всегда запускает выбранное IDLE. При общем таймере сначала выбирается один включённый PNG с шансом выше 0%, затем проверяется его шанс. Новый интервал начинается после показа или неудачи.</p>
<h2>Размер источника</h2>
<p>В настройках модели укажите ширину и высоту от 16 до 4096 пикселей (по умолчанию 512×512). Кнопка «Размер из PNG молчания» заполнит поля пропорциями исходной картинки; нажмите «Применить размер». PNG вписываются без растяжения, по центру снизу. При смене холста OBS может изменить размер источника в сцене; при необходимости поправьте трансформацию OBS.</p>
<p>Оценка текстур: ширина × высота × 4 байта × количество уникальных PNG. Например, 1024×512 — 2 МиБ на PNG. Во время загрузки новой модели нужна дополнительная память.</p>
<h2>Язык</h2>
<p>В настройках выберите Auto (OBS), Русский или English. Перезапустите OBS, чтобы применить язык.</p>
<h2>Дыхание и дрожание</h2>
<p>В настройках откройте «Громкость и движение». Включите нужный эффект. Режим «По громкости» усиливает движение при речи. Оба эффекта по умолчанию выключены. Режим «Постоянное» работает даже в тишине.</p>
<h2>Эмоции</h2>
<p>Нажмите «+ Эмоция», затем настройте нужные PNG и параметры. Серые значения берутся из основной модели. Измените отдельное поле, чтобы задать собственное значение; «Сброс» или «От родителя» возвращает наследование. Собственные метки появляются при первом изменении шкалы. Сброс меток сохраняет PNG и IDLE на совпадающих порогах. При добавлении первого собственного IDLE список родителя заменяется; изменение унаследованного таймера или картинки в списке копирует список в эмоцию. «Без IDLE» явно отключает IDLE; «Вернуть IDLE родителя» возвращает наследование.</p>
<p>Кнопка с названием эмоции переключает её, повторное нажатие возвращает основную модель. «Удерживать» действует до отпускания. Для быстрого переключения можно открыть док «PNG-Mizer: Эмоции» в OBS. Переключение и удержание доступны как отдельные горячие клавиши OBS (поиск PNG-Mizer).</p>
<h2>Перенос моделей</h2>
<p>В настройках нажмите «Экспорт модели» для сохранения файла .pngmizer со всеми PNG, эмоциями и их настройками. «Импорт модели» добавляет новую модель. На новом ПК выберите микрофон и назначьте горячие клавиши OBS заново.</p>
<h2>Частые вопросы</h2>
<ul>
<li><b>Не реагирует на голос?</b> Проверьте микрофон в микшере OBS, выберите его в плагине и нажмите «Обновить аудиоисточники». Порог речи должен быть ниже обычного пика речи и выше фонового шума.</li>
<li><b>PNG не видно?</b> Проверьте базовую картинку, видимость источника в сцене и дождитесь окончания загрузки. Используйте PNG с прозрачным фоном.</li>
<li><b>Моргание слишком быстрое или долгое?</b> Интервал задаётся в секундах, как и длительность. 0,12 с = 120 мс. IDLE прерывается при смене громкости.</li>
<li><b>Где модели?</b> Кнопка «Открыть папку модели» в настройках. Загруженные файлы копируются туда автоматически. При обновлении DLL модели сохраняются.</li>
<li><b>Как снизить нагрузку?</b> Закройте окно редактора, когда не нужен предпросмотр. Источник продолжит работать в сцене; текстуры остаются в видеопамяти. Размеры холста задаются в настройках модели. Большой холст увеличивает использование VRAM.</li>
</ul>
<h2>Поддержка разработки</h2><p><a href="https://boosty.to/crazyb0t">Boosty</a> · <a href="https://new.donatepay.ru/@CrazySim">DonatePay</a> · <a href="https://www.donationalerts.com/r/crazysim">DonationAlerts</a></p>
<hr><p><b>OBS-PNG-Mizer</b> · Идея и проект: CrazySlM. Реализация и документация совместно с ChatGPT (OpenAI). GPL-2.0-or-later.</p>
)FAQ";
inline const char *faqHtmlEn=R"FAQ(
<h2>First run</h2>
<ol>
<li>Add an <b>OBS-PNG-Mizer</b> source to your OBS scene and position it like an image.</li>
<li>Open OBS-PNG-Mizer from the Tools menu. The editor is a regular maximizable window. The Docks menu contains PNG-Mizer: Emotions.</li>
<li>Select a model and open Settings. Select an OBS audio source (microphone or Voicemeeter).</li>
<li>Select the leftmost −60 dB marker and click Choose PNG. This is the silent image.</li>
<li>Speak and watch the meter. Add a marker for speech (for example, −35 dB) and assign a PNG. Add as many levels as you need. Drag markers to adjust thresholds.</li>
<li>For blinking, select the desired marker and click + IDLE. Add a blinking PNG, set the interval to 3–7 seconds and duration to 0.12 seconds. Repeat for other markers.</li>
</ol>
<h2>Exact markers and idle timing</h2>
<p>Select a marker and type its threshold below the meter, then Apply. Markers may cross when dragged, but duplicate thresholds are not allowed. Choose individual timers or a shared random timer for idle. Chance 0% excludes an image; 100% always triggers when selected. The shared timer chooses one enabled PNG with positive chance, then rolls its chance. A new interval starts after playback or a failed roll.</p>
<h2>Source size</h2>
<p>In model settings, choose a width and height between 16 and 4096 pixels (default 512×512). <b>Size from silent PNG</b> fills the fields from the original image; click <b>Apply size</b>. PNGs fit the canvas without stretching, aligned bottom-center. OBS may change the source size in your scene; adjust its transform if needed.</p>
<p>Estimated texture memory: width × height × 4 bytes × unique PNG count. For example, 1024×512 requires 2 MiB per PNG. Extra RAM and VRAM are used while loading a model.</p>
<h2>Language</h2>
<p>Choose Auto (OBS), Russian or English in Settings. Restart OBS to apply the language.</p>
<h2>Breathing and shake</h2>
<p>In Settings, open Voice and motion. Enable the desired effect. By volume increases motion during louder speech. Both effects default to off. Always also works in silence.</p>
<h2>Emotions</h2>
<p>Click + Emotion, then choose PNGs and edit settings. Gray values are inherited from the base model. Edit a field to override it; Reset or Parent restores inheritance. The first marker edit creates independent markers. Resetting markers retains PNG and idle overrides on matching thresholds. Adding the first custom idle replaces the parent list; editing an inherited timer or list item copies the list into the emotion. Disable idle explicitly turns idle off; Reset idle to parent restores inheritance.</p>
<p>Click an emotion to toggle it; click again to return to the base. Hold activates it until released. Open PNG-Mizer: Emotions in the OBS Docks menu for quick switching. Toggle and hold have separate OBS hotkeys (search PNG-Mizer).</p>
<h2>Transfer models</h2>
<p>Use Export model in Settings to save a .pngmizer package with all PNGs, emotions and settings. Import model creates a new model. Re-select the microphone and assign OBS hotkeys on the destination PC.</p>
<h2>Troubleshooting</h2>
<ul>
<li><b>No response to voice?</b> Check the microphone in the OBS mixer and select the correct source. Click Refresh audio sources. Set the speech threshold below normal speech peaks but above the noise floor.</li>
<li><b>No PNG visible?</b> Check the silent image and source visibility in OBS and wait for loading. Use transparent PNGs.</li>
<li><b>Blink too fast or too slow?</b> Intervals and durations use seconds. 0.12 seconds equals 120 ms. Idle stops when the voice level changes.</li>
<li><b>Where are my models?</b> Open the model folder in Settings. Imported files are copied automatically. Updating the DLL preserves your models.</li>
<li><b>Reduce CPU usage?</b> Disable Preview or close the editor when it is not needed. The source continues to work in OBS. Textures remain in VRAM; larger canvases consume more VRAM.</li>
</ul>
<h2>Support development</h2><p><a href="https://boosty.to/crazyb0t">Boosty</a> · <a href="https://new.donatepay.ru/@CrazySim">DonatePay</a> · <a href="https://www.donationalerts.com/r/crazysim">DonationAlerts</a></p>
<hr><p><b>OBS-PNG-Mizer</b> · Idea and project: CrazySlM. Implementation and documentation in collaboration with ChatGPT (OpenAI). GPL-2.0-or-later.</p>
)FAQ";
}
