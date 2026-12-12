# Inventory Filter in build 61

[Mr.Stalin’s Inventory Filter](https://gitverse.ru/FalloutMods/Fallout2-InventoryFilter) supplied five category buttons
and the panel frame, used with permission. See [NOTICE.md](../NOTICE.md).
The project added All, Books and Keys. Eight categories have normal, hover and
selected states at 32×20. The large panel uses 48×30 buttons.

The indexed PNGs in `art/inventory-filter/` are the source for this release.
To update a sprite, update its SHA256 in `manifest.json`, run
`python3 tools/prepare_inventory_filter_art.py` with Pillow installed, then run
`python3 tools/prepare_inventory_filter_art.py --check`. The latter verifies
hashes, geometry, palette, distinct states and the embedded C++ data.
The [preview](../art/inventory-filter/native-sprites-preview.png) shows the
sprites before the game maps them to its active palette.

---

# Inventory Filter: образец графики для CE

Исследовано 2026-11-14 по установленной пользователем EV и скриншоту
инвентаря. Графический интерфейс build42 проверен пользователем; build43
дорабатывает сброс фильтра, размер, размещение и оформление подсказки.
В build44 дисплей обычного инвентаря состыкован с верхом левой панели:
от её левого края до правого края инвентаря, без вертикального зазора.

## Подтверждено файлами и просмотром изображений

Источник: `D:\games\Fallout 2 (Expansion Version)\mods\InventoryFilter.dat`.
Несмотря на суффикс `.dat`, в этой установке это каталог с распакованным модом.
Панель на скриншоте пользователя соответствует изображениям этого мода.

- `pcx\InvFilterArt\common\main.pcx`: металлическая панель 50×190 пикселей.
- `pcx\InvFilterArt\common\btn_<category>_off.pcx`: обычная кнопка 32×20.
- `btn_<category>_hover_off.pcx`: изображение при наведении мыши, 32×20.
- `btn_<category>_on.pcx`: выбранная категория, 32×20.
- Набор категорий изображений: `melee`, `weapon`, `ammo`, `armor`, `drug`,
  `tool`, `misc`. Это кулак, пистолет, патроны, броня, лекарства,
  инструменты и мешочек. Состояния и сами пиктограммы просмотрены напрямую.
- В `InvenFilter.ini` есть `OldPosition` для расположения интерфейса торговли,
  отдельные горячие клавиши игрока и другой стороны, `ToolGroupPids` для
  дополнительных предметов и настройки панели обмена.
- В `scripts\gl_InvenFilter.int` найдены имена процедур и строки ресурсов:
  `CreateInvenFilterLeftMenu` (строка по смещению 0x81e),
  `CreateInvenFilterRightMenu` (0x83a), `CreateButton` (0xa20),
  `ButtonHOn` (0xa30), `ButtonHOff` (0xa3c), путь к `main.pcx` (0x1ab7),
  шаблон `PCX\InvFilterArt\common\btn_` (0x1cc2).

Это отдельный Inventory Filter, работающий через sfall. Графика кнопок
самостоятельная: для неё не нужно подбирать предметные FID из `inven.lst`.
Смещения выше относятся к исследованному локальному INT, не ко всем версиям.

## Предложение переноса в CE

- Использовать исходные изображения для соответствующих категорий;
  не заменять их увеличенными иконками предметов, как в старых билдах.
- Нажатие мышью и L1 должны вызывать одну и ту же существующую механику
  фильтра; выбранное состояние должно быть единым для обоих способов ввода.
- Привязывать панель к координатам окна инвентаря/лута/торговли, а не к
  абсолютным координатам экрана. Геометрию каждого экрана проверять отдельно.
- Сохранить нашу текстовую индикацию категории и количества.
- У нас 8 состояний: ВСЁ, ОРУЖИЕ, ПАТРОНЫ, МЕДИКАМЕНТЫ, КНИГИ, БРОНЯ,
  КЛЮЧИ, РАЗНОЕ. Нельзя молча назначать кулак/инструменты книгам/ключам:
  в найденном наборе нет самостоятельных кнопок ВСЁ/КНИГИ/КЛЮЧИ.
- Точные координаты оригинальных панелей торговли и обработки клика ещё
  не восстановлены. Статическое наличие имён процедур не является
  наблюдением работы исходного мода.

Справочный лист оригинальных кнопок (увеличение 3× без сглаживания):
`C:\Users\Mechrevo\.codex\visualizations\2026\11\13\01a1d664-d985-7d90-97bb-e1ea83d6c77f\inventory-filter-original-buttons.png`.

## Пробные дополнительные изображения

По предложению пользователя через встроенный image_gen создан сравнительный
эскиз ВСЁ/КНИГИ/КЛЮЧИ с тремя состояниями. Сохранён в
`art/reference/category-buttons-extra-draft-v1.png`; точный промпт рядом в
`category-buttons-extra-draft-v1.prompt.txt`.
Сам крупный эскиз сохранён как референс. Для build42 из него подготовлены
спрайты 32×20 в art/inventory-filter, также сохранены исходные состояния
пяти используемых категорий. tools/prepare_inventory_filter_art.py создаёт
PNG и встроенный src/inventory_filter_art.h. Модуль
src/inventory_filter_ui.cc переводит палитру и создаёт нативные кнопки.
Тесты модуля прошли; визуальный игровой тест на Deck ещё предстоит.
В build43 средний столбец категории КНИГИ берётся из
`art/reference/category-buttons-single-book-v2.png` (одна книга, сгенерирована
встроенным image_gen; точный промпт рядом). ALL/KEYS остаются из первого
референса. На Deck исходные пиксельные кнопки увеличиваются до 48×30.
Начальное состояние/ВСЁ не выделяет ни одну кнопку, повторный клик по
активной категории снимает фильтр. Торговые панели привязаны к внешнему
фону диалога; inventory/loot — к верхней границе соответствующего окна.
Условия автора на распространение исходной графики Inventory Filter
пока не подтверждены; наличие файлов в установке не устанавливает лицензию.
