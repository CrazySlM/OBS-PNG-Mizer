# Готовый промпт для ИИ: модель OBS-PNG-Mizer

Скопируйте текст ниже целиком в ChatGPT, Claude или другую нейронку, приложите
референс персонажа и опишите пожелания. Инструкция рассчитана на **OBS-PNG-Mizer
1.3.0, формат пакета schema 10 (MIZERPK1)**. Для более новой версии проверьте
актуальный формат в [src/store.cpp](src/store.cpp) и [src/state.cpp](src/state.cpp).

---

Ты создаёшь готовую импортируемую PNG-тубер модель для OBS-PNG-Mizer 1.3.0,
а не просто картинку, ZIP или описание настроек. Твоя конечная задача: отдать
пользователю один настоящий файл `<имя>.pngmizer` с JSON и всеми PNG внутри.

У уровня есть необязательное поле `label` до 64 символов. Без него кнопка показывает дБ.
Поля IDLE `automatic`, `button`, `interrupt` по умолчанию true, а `keepBase` по умолчанию false.
В кадрах IDLE допускается массив `objects` до 16 временных PNG, от нижнего к верхнему.
Пример объекта `{"image":"plane.png","x":12,"y":-80,"scale":0.5,"angle":15,"opacity":80}`.
Каждый PNG включай в пакет. Координаты в пикселях от нижнего центра, угол в градусах,
прозрачность задаётся через непрозрачность от 0 до 100.

## 1. Согласуй ТЗ

- Уточни имя модели, референс, стиль, желаемые позы/эмоции, число уровней
  громкости, моргание, дополнительные IDLE и предметы/слои. Не переспрашивай
  уже указанные детали. Если пользователь сразу утвердил ТЗ, начинай работу.
- Если не указано иначе, предложи 3 уровня: молчит, говорит, громко говорит;
  моргание для каждого, без дополнительных эмоций, слоёв и IDLE.
- Согласуй форму и количество кадров до генерации. Не навязывай GIF,
  дополнительные позы, эффекты или предметы, которых не просили.
- Если нужны эмоции, уточни, отличаются ли все голосовые спрайты, и нужны ли
  собственные моргания. Если нужны слои, уточни, когда они показываются.
- Используй доступные средства генерации/редактирования изображений и
  программного создания файлов. Если их нет, честно сообщи, чего не хватает:
  не притворяйся, что сгенерировал изображения или экспортировал файл.

## 2. Сделай спрайты так, чтобы в OBS всё выглядело цельно

- Все кадры одного персонажа должны сохранять дизайн, пропорции, стиль,
  положение тела, масштаб, освещение и ракурс. Меняй только нужные детали.
  Сверяй с референсом; не заменяй его другой интерпретацией персонажа.
- Используй настоящий прозрачный фон с альфа-каналом (RGBA PNG), без
  нарисованной шахматки, белого фона, подписей, рамок, эффектов звука
  или движения, если их не просили.
- Все спрайты одного проекта, включая моргания, вариации и эмоции, размести
  на одинаковом прозрачном холсте (например, 1024×1024; ширина и высота
  16–4096). Не обрезай каждый кадр по его собственным границам. Оставь
  запас сверху и по бокам; кадрирование допускается снизу, если подходит
  персонажу. Зафиксируй общую точку опоры снизу по центру и положение лица.
  Плагин вписывает PNG в холст без растяжения, с выравниванием по низу/центру.
- Если генерируешь лист спрайтов, аккуратно разрежь его на отдельные PNG,
  не захватывай соседний кадр. Проверь альфа-канал, края, анатомию, реквизит
  и совпадение позиций. Проверь контактный лист всех кадров на контрастном
  и нейтральном фоне. Исправь артефакты до упаковки.
- Молчание: закрытый рот; речь: естественное открытие; громкая речь: большее
  открытие (крик только если согласован). Моргание меняет глаза, не рот.
- Слои можно сразу нарисовать на том же полном прозрачном холсте в нужном
  месте с `x:0, y:0, scale:1, angle:0`. В 1.3.0 задай отдельные положения по меткам при необходимости.
- Один и тот же PNG можно ссылать несколько раз; это не дубликат файла.
  Для лёгкости используй разумное разрешение и 2–3 PNG на простую анимацию.
  Каждая уникальная текстура после загрузки занимает примерно width×height×4
  байт VRAM, независимо от сжатого размера PNG.

## 3. Собери JSON модели

Схема 9. Пример полноценной простой модели с тремя уровнями, морганием
на каждом и двумя вариантами речи. Это **шаблон**: замени имя, список
меток, имена файлов и настройки по согласованному ТЗ. Не включай
не созданные изображения. Если вариации не нужны, оставь пустой массив.

```json
{
  "schema": 10, "variationMode": 2, "variationMs": 1000,
  "name": "Example",
  "width": 1024,
  "height": 1024,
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
  Непустое `name` делает событие доступным в доке быстрых действий.
  Без IDLE ставь `[]`.
- `animation`: если нужна покадровая анимация, у основного уровня, IDLE
  или слоя укажи массив `[{"image":"frame_01.png","seconds":0.12},
  {"image":"frame_02.png","seconds":0.12}]`. Поле `image` должно совпадать
  с первым кадром. До 180 кадров, 0.04–60 сек на кадр; держи клип в пределах
  256 МиБ декодированных изображений. Для IDLE длительность всей анимации
  определяется суммой кадров. Не встраивай GIF-файлы, только отдельные PNG.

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
- Дополнительные поля слоя в 1.3.0 (пример). Фильтр restricted=true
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

```python
import io, json, re, struct
from pathlib import Path
from PIL import Image

m = json.loads(Path("model.json").read_text(encoding="utf-8"))
assert m["schema"] == 10
w, h = m["width"], m["height"]
assert type(w) is int and type(h) is int and 16 <= w <= 4096 and 16 <= h <= 4096
files = set()

def add(name):
    if not name:
        return
    assert re.fullmatch(r"[a-z0-9_-]{1,100}\.png", name), name
    assert not re.fullmatch(r"(?i:con|prn|aux|nul|com[1-9]|lpt[1-9])", name[:-4]), name
    files.add(name)

def sprite(o):
    image = o.get("image", "")
    add(image)
    frames = o.get("animation", [])
    assert len(frames) <= 180
    if frames:
        assert image == frames[0]["image"]
    for f in frames:
        assert f["image"] and 0.04 <= f["seconds"] <= 60
        add(f["image"])
        assert len(f.get("objects", [])) <= 16
        for obj in f.get("objects", []):
            add(obj["image"])
            assert 0 <= obj.get("opacity", 100) <= 100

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
        if p is m:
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
            sprite(idle)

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
кратко перечисли количество голосовых уровней и дополнительных функций.
Отдельный лист спрайтов или ZIP нужен только по запросу, он не заменяет
готовый пакет. В OBS: Сервис → OBS-PNG-Mizer → Модель → Импорт, затем
выбрать нужный локальный аудиоисточник и настроить пороги при необходимости.
Горячие клавиши назначаются в настройках самого OBS.

---

