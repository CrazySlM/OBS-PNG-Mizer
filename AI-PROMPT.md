# OBS-PNG-Mizer | AI model builder | Context Shift (unreleased) | MIZERPK1 | schema 13

Скопируй весь документ вместе с ТЗ и референсами. Рабочий язык ответа выбирай по пользователю.

## Изменение существующей модели

Если пользователь приложил исходную модель, сохрани оригинал и верни полную обновлённую модель отдельным файлом .pngmizer. Сохрани все незатронутые PNG, метки громкости, эмоции, образы, настройки и ID связей. Новым частям и эмоциям назначь уникальные ID. Проверь, что все ссылки разрешаются внутри готовой модели.

## Части модели

В layers задай part=true для составных частей, false для аксессуаров. У постоянно видимых частей enabled=true и trigger=0. parent содержит ID родительского слоя или пустую строку. Не создавай циклов. pivotX и pivotY в пикселях относительно нижнего центра общего холста, ось Y вниз. При followHidden=true учитывай движение скрытого родителя.

Пример animation слоя или его события для дискретного движения без интерполяции. В пакет входит один arm.png.

```json
[{"image":"arm.png","seconds":0.12,"dx":0,"dy":0,"zoom":1,"rotation":0},
 {"image":"arm.png","seconds":0.12,"dx":3,"dy":-5,"zoom":1,"rotation":25}]
```

Смещения dx и dy от −8192 до 8192, zoom от 0.01 до 10, rotation от −360 до 360 градусов. По умолчанию 0, 0, 1, 0. Для общего цикла синхронизируй суммы длительностей. Сворачивание карточек в пакет не входит.

## Положение и видимость в состояниях (schema 13)

Существующие поля `x,y,scale,angle` и массив `poses` (по dB) задают общие положения; сохраняй их без изменений при редактировании других состояний. Новое необязательное поле `layers[i].contexts` — объект с ключами ID состояний. Пустой ключ `""` используется для общей видимости. Для состояния допустимы `allPose`, `poses` (объект с ключами строковых dB), `allVisible` и `visibility` (объект dB → boolean). Пример:

```json
{"contexts":{"":{"allVisible":true},"angry":{"allPose":{"x":12,"y":-8,"scale":1,"angle":-7},"poses":{"-20":{"x":18,"y":-13,"scale":1,"angle":-10}},"visibility":{"-60":false}}}}
```

Индивидуальный порог имеет приоритет над allPose/allVisible состояния, затем применяются общие настройки. Не дублируй PNG для одного объекта в разных состояниях. Сохраняй формат 12 при целевой версии 2.3.0; формат 13 нужен только для Context Shift. `events[].automatic` отделяет IDLE от ручного запуска, `button` управляет ручным вызовом, `name` — названием.

## Контракт

Цель по умолчанию = один импортируемый файл `<имя>.pngmizer`. Превью или согласование без сборки выполняй, только если это текущая задача. ТЗ определяет художественные решения и бюджет. Формат определяет целевая версия плагина. Для другой версии сверь её src/store.cpp (сериализация), src/state.hpp и src/state.cpp (состояния), src/engine.cpp (рендер). Не переноси поля между версиями вслепую.

Порядок работы = ТЗ → карта состояний → эталон → спрайты → проверка различий → сборка → обратное чтение → выдача. При провале проверки исправь причину и повтори зависимые проверки. Не выдавай промежуточный файл за готовый.

## 1. Спланируй модель

- Извлеки из запроса имя, стиль, уровни, эмоции, IDLE, вариации, слои и исключения. Уточни только существенные пробелы одним сообщением. Если ТЗ утверждено или выбор делегирован, приступай сразу. При отсутствии инструментов сообщи, какой этап недоступен.
- По умолчанию 3 уровня (молчание, речь, громкая речь), моргание на каждом. Дополнительные функции включай по ТЗ. Для каждого сочетания (эмоция, dB) запланируй основной PNG, варианты, допустимые IDLE, видимые слои и области разрешённых изменений. Это рабочие данные вне model.json.
- Общий холст всех PNG совпадает с width × height модели. Обычно 512–750 px по длинной стороне, сохрани пропорции. 750 px = ориентир, технический диапазон каждой стороны 16–4096. Для детальной модели допустимо 100–200 МБ VRAM, если это улучшает результат. Нижней границы нет. Размер пакета считай отдельно.

## 2. Создай и проверь графику

1. Зафиксируй эталон позы, нижний центр, масштаб, силуэт, палитру, свет, ракурс и направление взгляда. Настоящие RGBA PNG, прозрачный фон, без шахматки, посторонних надписей и линий движения. Запас сверху и по бокам для крайних поз. Обрезка персонажа только снизу. При нарезке листа сохраняй одинаковые границы ячеек.
2. Собирай речь из одной основы и сменной области рта. Сначала очерти точную маску рта и движущейся челюсти на эталоне. Плечо, шея, оперение и одежда за пределами маски остаются попиксельно одинаковыми. Исключи общую деформацию кадра. Молчание с закрытым ртом, дальше возрастающее раскрытие, крик по ТЗ. Вариации одного уровня должны читаться при одинаковой громкости.
3. Для моргания меняй только область глаз на соответствующем голосовом кадре той же эмоции. Проверь, что при моргании не сбрасывается эмоция. Один IDLE замещения общий для вариантов уровня. Проверь переход из каждого варианта, при необходимости используй узкий диапазон форм рта или другую схему сборки.
4. В выразительных IDLE допустимы наклоны головы, чихание, потягивание, движения лап, ушей и перьев. Планируй начало, действие, возврат. Ориентир для сложного IDLE в молчании до 1.5 с, на речи до 0.25 с. Подбирай промежуточные кадры по плавности. Проверь прерывание на каждом кадре, контакт с предметами и возврат без скачка.
5. Проверь контактный лист на светлом и тёмном фоне, затем последовательности в реальном темпе и размере стрима. Сравни соседние кадры и каждый с эталоном. Отдельно проверь края, анатомию, лишние детали, цвета, обрезку и наложение аксессуаров.

### Выбор способа сборки

- Для точной синхронизации нарисуй тело, рот, глаза и реквизит отдельными деталями, затем собери итоговые PNG до упаковки. Для одинаковых кадров повторно используй одно имя PNG.
- Модульный вариант для неподвижной позы: тело без рта на заднем слое (behind=true, trigger=0, enabled=true), рот на прозрачном холсте в levels, аксессуары спереди. Для замены глаз оставь лицо без глаз на теле и включи глаза в голосовые PNG вместе с ртом. Синхронизируй follow-флаги. Ручной слой можно отключить. Если IDLE меняет силуэт тела, используй цельные кадры вместо постоянного тела, иначе останется старый силуэт.
- Порядок отрисовки: задние слои → голосовой кадр или замещающий IDLE → передние слои → objects текущего кадра IDLE. Смещения от нижнего центра, x вправо, y вниз. poses зависит от метки, не отслеживает голову внутри IDLE. Независимые таймеры слоёв не гарантируют одновременного движения деталей.
- Оценка основных текстур в байтах = width × height × 4 × (число уникальных имён PNG + число уникальных пар (имя, opacity) у объектов с opacity ≠ 100). Даже маленький объект вписывается в полный холст. Сжатие PNG влияет на диск. Пиковая VRAM при подмене модели и служебные расходы сюда не входят.

## 3. Собери JSON модели

Схема 13. Пример полноценной простой модели с тремя уровнями, морганием
на каждом и двумя вариантами речи. Это **шаблон**: замени имя, список
меток, имена файлов и настройки по согласованному ТЗ. Не включай
не созданные изображения. Если вариации не нужны, оставь пустой массив.

```json
{
  "schema": 13, "variationMode": 2, "variationMs": 1000,
  "name": "Example",
  "width": 640,
  "height": 640,
  "audioUuid": "",
  "smooth": 0.05,
  "release": 0.15,
  "hysteresis": 2,
  "effects": {
    "breath": true, "breathPercent": 1.5, "breathPeriod": 4,
    "breathMode": 2, "breathAngle": 0,
    "shake": true, "shakePixels": 2, "shakeHz": 8, "shakeMode": 2
  },
  "levels": [
    {
      "db": -60, "image": "silent.png", "variations": [], "animation": [],
      "ownIdle": false, "groupMin": 3, "groupMax": 7,
      "idle": [
        {"image":"silent_blink.png","min":3,"max":7,"duration":0.12,
         "enabled":true,"chance":100,"independent":false,"name":"","animation":[]}
      ]
    },
    {
      "db": -38, "image": "talk.png", "variations": ["talk_alt.png"], "animation": [],
      "ownIdle": false, "groupMin": 3, "groupMax": 7,
      "idle": [
        {"image":"talk_blink.png","min":3,"max":7,"duration":0.12,
         "enabled":true,"chance":100,"independent":false,"name":"","animation":[]}
      ]
    },
    {
      "db": -20, "image":"loud.png", "variations": [], "animation": [],
      "ownIdle": false, "groupMin": 3, "groupMax": 7,
      "idle": [
        {"image":"loud_blink.png","min":3,"max":7,"duration":0.12,
         "enabled":true,"chance":100,"independent":false,"name":"","animation":[]}
      ]
    }
  ],
  "submodels": [],
  "layers": []
}
```

Правила полей:

- `label` у уровня до 64 символов. Пустое значение показывает дБ.

- `levels`: уникальные целочисленные пороги в дБ от -60 до 0 включительно,
  сортируй по возрастанию. Метка -60 обязательна, остальные от -59 до 0.
  Для 7 уровней можно начать с -60, -48, -40, -32, -24, -16, -8. Это
  предлагаемые пороги, а не универсальная калибровка микрофона.
  Укажи рабочий `image` для каждой основной метки.
- `smooth` в секундах 0–2, `release` в секундах 0–3, `hysteresis` в дБ 0–10.
  Аудиоисточник локален OBS; не выдумывай его UUID. При импорте будет выбран
  локальный источник по умолчанию, а пользователь сможет его поменять.
- `effects`: breathPercent 0–5%, breathPeriod 1–10 сек, breathAngle 0–5°,
  shakePixels 0–15 px, shakeHz 1–30 Гц. Для `breathMode` и `shakeMode`:
  0 = постоянно, 1 = при речи, 2 = зависит от громкости. Отключить эффект
  можно его флагом `false`.
- `variations`: до 31 дополнительного уникального PNG на метку, не включая
  основной PNG. При смене выбирается случайный вариант без повторов подряд.
  В корне укажи variationMode (0 только таймер, 1 только вход на метку,
  2 оба способа) и variationMs (40–5000 мс). По умолчанию используй
  variationMode=2 и variationMs=1000. Для OBS-PNG-Mizer 1.0.0
  используй схему 8 без новых полей и событий слоёв, адаптируй проверку схемы.
- `idle`: моргания или дополнительные события, не отдельные метки.
  `groupMin/groupMax` и `min/max/duration` в секундах (0.01–86400,
  max ≥ min), `chance` 0–100%, `enabled` разрешает автозапуск.
  `independent:false` использует общий таймер метки; true — свой.
  Автозапуск требует enabled=true, automatic=true и chance>0. Для кнопки нужны button=true и непустое name. Только ручной запуск: automatic=false. interrupt=true разрешает прерывание сменой метки. При false активная метка удерживается до конца IDLE. По умолчанию automatic, button, interrupt включены.
  Без IDLE ставь `[]`.
- `animation`: если нужна покадровая анимация, у основного уровня, IDLE
  или слоя укажи массив `[{"image":"frame_01.png","seconds":0.12},
  {"image":"frame_02.png","seconds":0.12}]`. Поле `image` должно совпадать
  с первым кадром. До 180 кадров, 0.04–60 сек на кадр; держи клип в пределах
  256 МиБ декодированных изображений. Для IDLE длительность всей анимации
  определяется суммой кадров. Не встраивай GIF-файлы, только отдельные PNG.

### Временные объекты IDLE

По умолчанию keepBase=false заменяет голосовой кадр. При keepBase=true отображается основной image или animation метки без выбора вариации. Кадр IDLE всё равно требует image, можно сослаться на основной PNG. Массив objects задавай заново в каждом кадре IDLE, максимум 16 объектов снизу вверх. x/y от -8192 до 8192, scale 0.01–10, angle от -360 до 360 градусов, opacity целое 0–100. Пример события для silent.png при наличии spark.png:

```json
{"name":"Искра","enabled":true,"automatic":false,"button":true,"interrupt":true,
 "keepBase":true,"image":"silent.png","min":30,"max":60,"duration":0.2,
 "chance":100,"independent":true,"animation":[
   {"image":"silent.png","seconds":0.1,"objects":[{"image":"spark.png","x":0,"y":0,"scale":1,"angle":0,"opacity":100}]},
   {"image":"silent.png","seconds":0.1,"objects":[{"image":"spark.png","x":0,"y":-8,"scale":1,"angle":0,"opacity":60}]}
 ]}
```

### Опционально: эмоции и слои

**Эмоции** (`submodels`): объект с собственными `id` (уникальная строка,
лучше UUID), `name`, `defaultImage:""`, `inheritMarkers:true`,
`overrides:0`, `smooth`, `release`, `hysteresis`, `effects` и
`levels` точно такого же формата, как у основной модели. Скопируй
все пороги основной модели, подставь спрайты эмоции. `overrides:0`
наследует все настройки звука и движения; `inheritMarkers:false`
позволяет отдельный набор порогов с обязательной меткой -60.
При собственном облике эмоции ставь `ownIdle:true` у её меток, задавай
свои моргания или пустой список, иначе унаследуется обычное моргание.
Пустой `image` и пустой `animation` у метки эмоции наследуют основной
облик и варианты. Для полноценной эмоции лучше задать собственные PNG.
Если нет эмоций, оставь `submodels:[]`.

**Слои** (`layers`): пример объекта для аксессуара:

```json
{
  "id":"hat", "name":"Шапка", "image":"hat.png", "animation":[],
  "x":0, "y":0, "scale":1, "angle":0, "behind":false, "enabled":false,
  "trigger":0, "emotionId":"", "minDb":-60, "maxDb":0
}
```

- `id` уникальный в списке слоёв; допустимы A–Z, a–z, 0–9, _ и - (1–100).
  `x/y` смещение в пикселях холста, -8192…8192 (x вправо, y вниз);
  `scale` 0.01–4, `angle` -180…180°. `behind` рисует позади модели.
  Порядок элементов массива задаёт порядок наложения внутри передней/задней группы.
- `trigger:0` ручное переключение, `enabled` задаёт стартовую видимость.
  1 = по эмоции, 2 = по диапазону громкости, 3 = оба условия. Для 1 и 3
  `emotionId` это ID существующей эмоции, пустая строка = базовая модель.
  Для 2 и 3 диапазон `minDb/maxDb` включительный, проверяется активная
  метка, не мгновенный уровень микрофона; -60 ≤ minDb ≤ maxDb ≤ 0.
- Для модульной модели в 2.1 добавляй слою group (имя группы), exclusive (один вариант на группу), locked (зафиксировать положение), followHidden (наследовать движение скрытого родителя). По умолчанию группа пустая, флаги false. Используй одинаковый exclusive внутри группы.
- Для волос и одежды выбирай trigger=0 и один enabled=true на каждую эксклюзивную группу. Включай исходные варианты в набор. Совместимые аксессуары оставляй в группе с exclusive=false. Для моргания используй отдельный слой глаз с events и keep=true на всех нужных метках.
- В корне модели сохраняй именованные образы, например `"looks":{"Повседневный":["body","hair1","shirt2","glasses"]}`. Включай все нужные ручные части, в том числе общие. Автоматические части продолжают реагировать на эмоцию и громкость.
- Для индивидуальной подгонки аксессуара добавляй в его слой `"anchors":{"hair1":{"x":3,"y":-4,"scale":1,"angle":5}}`. Ключ равен ID варианта. Применяется первая видимая привязка в порядке слоёв. Смещение локальное. Для переноса движения задавай parent. Не обрезай PNG вручную.
- Дополнительные поля слоя в 2.0.0 (пример). Фильтр restricted=true
  разрешает слой только на перечисленных метках даже при удержании.
  По умолчанию restricted=false, poses и events пустые, все follow-флаги true.
  Добавь нужные ключи в объект слоя. poses заменяет общее положение на указанной
  метке. Для временного появления скрытого слоя ставь reveal=true.
  keep=true сохраняет IDLE при переходах между разрешёнными метками.
  Таймеры независимы, секунды и шанс как у IDLE выше. При animation
  длительность равна сумме кадров. Не записывай горячие клавиши.

```json
{
  "restricted":true, "markers":[-60,-38],
  "followShake":false, "followBreath":true, "followSway":true,
  "poses":[{"db":-38,"x":0,"y":-8,"scale":1,"angle":2}],
  "events":[{"image":"hat_alt.png","animation":[],"enabled":true,
             "min":3,"max":7,"duration":0.25,"chance":60,"keep":true,"reveal":true}]
}
```

  Сочетания назначаются после импорта в OBS → Настройки → Горячие клавиши.
  Если слоёв нет, оставь `layers:[]`.

## 4. Упакуй настоящий .pngmizer

Это **не ZIP**. Бинарный формат MIZERPK1:
1. 8 ASCII-байтов `MIZERPK1`.
2. 8 байтов длины JSON: unsigned uint64, big-endian.
3. Ровно столько байтов JSON в UTF-8, без BOM.
4. Каждый уникальный непустой PNG, на который реально ссылается модель, ровно
   один раз, **в лексикографическом порядке имени с учётом регистра (ASCII)**:
   8 байтов длины PNG (uint64 big-endian), далее сами байты PNG.
   Имя файла отдельно не пишется, счётчика PNG нет. Никаких каталогов,
   ZIP-заголовков или лишних байтов после последнего PNG.

Допустимые имена файлов: `[A-Za-z0-9_-]{1,100}.png`. Используй нижний
регистр, без путей, пробелов, Unicode и зарезервированных имён Windows
(CON, PRN, AUX, NUL, COM1…COM9, LPT1…LPT9). JSON максимум 16 МиБ,
один PNG максимум 128 МиБ, весь пакет максимум 4 ГиБ.

Сохрани JSON как `model.json` и PNG рядом в папке модели, затем запусти
этот Python 3 скрипт в этой папке (Pillow уже должен быть доступен либо
устанавливается отдельно в разрешённой среде; он нужен только для проверки,
не для OBS). Он рассчитан на канонические данные из этой инструкции:
не дублируй метки, не добавляй неизвестные поля, не указывай одновременно
разные `image` и первый кадр `animation`, оставляй пустые массивы где нужно.

Для каждой пары с локальным изменением подготовь отдельную запись в рабочем qa.json. Формат записи [эталон, проверяемый PNG, маска разрешённых изменений]. Маска = одноканальный PNG размера холста, белый разрешает изменения, чёрный защищает. Создай маски по анатомии до сравнения, не выводи их из разницы кадров. Для шаблона:

```json
[
  ["silent.png","talk.png","mouth_mask.png"],
  ["silent.png","loud.png","mouth_mask.png"],
  ["talk.png","talk_alt.png","mouth_mask.png"],
  ["silent.png","silent_blink.png","eyes_mask.png"],
  ["talk.png","talk_blink.png","eyes_mask.png"],
  ["loud.png","loud_blink.png","eyes_mask.png"]
]
```

Расширь список для всех эмоций и локальных изменений. Если таких пар нет, используй []. Проверь полноту списка вручную. Маски и qa.json в пакет не входят. Запускай Python без -O.

```python
import io, json, re, struct
from pathlib import Path
from PIL import Image, ImageChops

if not __debug__:
    raise RuntimeError('Enable assertions')

m = json.loads(Path("model.json").read_text(encoding="utf-8"))
assert m["schema"] == 12
w, h = m["width"], m["height"]
assert type(w) is int and type(h) is int and 16 <= w <= 4096 and 16 <= h <= 4096
files = set()
overlays = set()
assert m['variationMode'] in (0, 1, 2) and 40 <= m['variationMs'] <= 5000

def add(name):
    if not name:
        return
    assert re.fullmatch(r"[a-z0-9_-]{1,100}\.png", name), name
    assert not re.fullmatch(r"(?i:con|prn|aux|nul|com[1-9]|lpt[1-9])", name[:-4]), name
    files.add(name)

def sprite(o, is_idle=False):
    image = o.get("image", "")
    add(image)
    frames = o.get("animation", [])
    assert len(frames) <= 180
    if frames:
        assert image == frames[0]["image"]
    for f in frames:
        assert f["image"] and 0.04 <= f["seconds"] <= 60
        add(f["image"])
        assert is_idle or not f.get("objects")
        assert len(f.get("objects", [])) <= 16
        for obj in f.get("objects", []):
            add(obj["image"])
            opacity = obj.get("opacity", 100)
            assert obj["image"] and type(opacity) is int and 0 <= opacity <= 100
            assert -360 <= obj.get("angle", 0) <= 360 and .01 <= obj.get("scale", 1) <= 10
            assert all(abs(obj.get(k, 0)) <= 8192 for k in ("x", "y"))
            if opacity != 100:
                overlays.add((obj["image"], opacity))

base_dbs = [l["db"] for l in m["levels"]]
for p in [m, *m.get("submodels", [])]:
    add(p.get("defaultImage", ""))
    levels = p["levels"]
    dbs = [l["db"] for l in levels]
    assert all(type(db) is int and -60 <= db <= 0 for db in dbs)
    assert dbs == sorted(set(dbs)) and dbs[0] == -60
    if p is not m and p.get("inheritMarkers", True):
        assert dbs == base_dbs
    for l in levels:
        sprite(l)
        if p is m and not m.get("layers") and not m.get("submodels") and not any(v.get("idle") for v in m["levels"]):
            assert l["image"]
        variants = l.get("variations", [])
        assert len(variants) <= 31 and len(variants) == len(set(variants))
        assert not variants or l["image"]
        assert l["image"] not in variants
        for v in variants:
            assert v
            add(v)
        for idle in l.get("idle", []):
            assert idle["image"]
            sprite(idle, is_idle=True)
            assert .01 <= idle["min"] <= idle["max"] <= 86400
            assert .01 <= idle["duration"] <= 86400 and 0 <= idle["chance"] <= 100

for group in ("submodels", "layers"):
    ids = [x["id"] for x in m.get(group, [])]
    assert all(re.fullmatch(r"[a-zA-Z0-9_-]{1,100}", i) for i in ids)
    assert len(ids) == len(set(ids))

for layer in m.get("layers", []):
    assert layer["image"]
    sprite(layer)
    for event in layer.get("events", []):
        assert event["image"]
        sprite(event)
        assert 0.01 <= event["min"] <= event["max"] <= 86400
        assert 0 <= event["chance"] <= 100
    assert layer["trigger"] in (0, 1, 2, 3)
    assert -60 <= layer["minDb"] <= layer["maxDb"] <= 0
    if layer["trigger"] in (1, 3) and layer["emotionId"]:
        assert layer["emotionId"] in {s["id"] for s in m["submodels"]}

    for target, pose in layer.get("anchors", {}).items():
        assert target != layer["id"] and target in {v["id"] for v in m["layers"]}
        assert 0.01 <= pose.get("scale", 1) <= 4
        assert -360 <= pose.get("angle", 0) <= 360
        assert all(abs(pose.get(k, 0)) <= 8192 for k in ("x", "y"))

manual = {v["id"] for v in m["layers"] if v["trigger"] == 0}
for title, ids in m.get("looks", {}).items():
    assert title.strip() and set(ids) <= manual
    for group in {v.get("group") for v in m["layers"] if v.get("exclusive") and v["id"] in manual}:
        assert group and sum(v["id"] in ids and v.get("group") == group for v in m["layers"]) == 1

def png(name):
    data = Path(name).read_bytes()
    assert 0 < len(data) <= 128 * 1024**2
    with Image.open(io.BytesIO(data)) as im:
        assert im.format == "PNG", name
        im.verify()
    with Image.open(io.BytesIO(data)) as im:
        im.load()
        assert im.size == (w, h), (name, im.size)
        alpha = im.convert("RGBA").getchannel("A")
        lo, hi = alpha.getextrema()
        assert lo == 0 and hi > 0, f"Missing transparency or visible content: {name}"
    return data

def visible(name):
    with Image.open(name) as im:
        rgba = im.convert("RGBA")
        rgba.paste((0, 0, 0, 0), mask=rgba.getchannel("A").point(lambda a: 255 if a == 0 else 0))
        return rgba

checks = json.loads(Path("qa.json").read_text(encoding="utf-8"))
for a, b, mask in checks:
    assert a in files and b in files and mask not in files
    with Image.open(mask) as allowed:
        assert allowed.mode == "L" and allowed.size == (w, h)
        assert {v for count, v in allowed.getcolors()} == {0, 255}
        diff = ImageChops.difference(visible(a), visible(b))
        delta = Image.new("L", (w, h))
        for channel in diff.split():
            delta = ImageChops.lighter(delta, channel)
        assert delta.getbbox(), ("identical", a, b)
        leak = ImageChops.subtract(delta, allowed).getbbox()
        assert leak is None, ("outside mask", a, b, leak)

textures = len(files) + len(overlays)
print(f"QA pairs: {len(checks)}, textures: {textures}, estimated VRAM: {w*h*4*textures/1e6:.2f} MB")
manifest = json.dumps(m, ensure_ascii=False, separators=(",", ":"),
                      allow_nan=False).encode("utf-8")
assert 0 < len(manifest) <= 16 * 1024**2
names = sorted(files)
assets = [(name, png(name)) for name in names]
assert len(assets) and 16 + len(manifest) + sum(8 + len(b) for _, b in assets) <= 4 * 1024**3
out = Path("Model.pngmizer")  # выбери понятное имя файла
with out.open("wb") as f:
    f.write(b"MIZERPK1")
    f.write(struct.pack(">Q", len(manifest)))
    f.write(manifest)
    for _, data in assets:
        f.write(struct.pack(">Q", len(data)))
        f.write(data)

# Независимо перечитай файл и сравни каждую запись с оригиналом.
with out.open("rb") as f:
    assert f.read(8) == b"MIZERPK1"
    n, = struct.unpack(">Q", f.read(8))
    assert json.loads(f.read(n).decode("utf-8")) == m
    for name, data in assets:
        n, = struct.unpack(">Q", f.read(8))
        assert n == len(data) and f.read(n) == data, name
    assert f.read(1) == b""
print(f"Verified: {out}, {len(assets)} PNG files, {out.stat().st_size} bytes")
```

## 5. Проверь и отдай результат

Перед ответом проверь все спрайты глазами и кодом; соответствие порогов,
эмоций, IDLE и слоёв ТЗ; совпадение размеров; отсутствие пропущенных PNG
или лишних записей. Перечитай пакет, как показано выше. Если есть OBS с
плагином, импортируй и проверь в рабочей или безопасной тестовой сцене;
если нет, не заявляй, что проверил работу непосредственно в OBS.

Отдай пользователю ссылку на фактически созданный файл `.pngmizer`,
укажи уровни, функции, размер файла, оценку VRAM, охват проверок и ограничения.
Отдельный лист спрайтов или ZIP нужен только по запросу, он не заменяет
готовый пакет. В OBS: Сервис → OBS-PNG-Mizer → Модель → Импорт, затем
выбрать нужный локальный аудиоисточник и настроить пороги при необходимости.
Горячие клавиши назначаются в настройках самого OBS.

---


