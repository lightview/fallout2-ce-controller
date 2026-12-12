# Разработка с Mac — публичный build61

Репозиторий: https://github.com/lightview/fallout2-ce-controller, ветка `main`.
Это новый репозиторий с чистого снимка. Старая приватная история не переносилась.
Если на Mac уже есть прежний клон, оставьте его отдельно и сделайте новый:

```sh
git clone https://github.com/lightview/fallout2-ce-controller.git
cd fallout2-ce-controller
```

В дальнейшем в этом новом клоне используйте `git pull --ff-only origin main`.
При локальных изменениях сначала сохраните свою работу; не применяйте reset или
force push ради устранения расхождения истории.

## Сборка

Нужны Xcode с C++ toolchain и CMake, поддерживающий CMakePresets.json.

```sh
cmake --preset macos -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build --preset macos-debug
```

Инструкции обычной CMake-сборки также есть в [README](../README.md).
Apple-приложение универсальное (Intel/Apple Silicon), без подписи и нотаризации.
Успешная компиляция не означает проверку запуска и контроллера на Mac.
Своя приобретённая игра с данными нужна отдельно; DAT и сохранения не поставляются.

## Что находится в снимке

Build61 содержит управление меню и созданием персонажа, фильтры инвентаря,
наведение лута/целей/навыков, активную руку через Вниз → A и скорости на R3.
В build61 возвращена панель из build59 с разрешения Mr.Stalin. См. [NOTICE.md](../NOTICE.md).
F1, View в главном меню или L5 вне боя открывают справку. Y/L переключает язык
наших дополнений; язык игровых диалогов и данные локализации нужны отдельно.

Справка: `docs/controller-help.json`. После правок выполните
`python3 tools/generate_controller_help.py`, чтобы обновить заголовок и инструкции.
Проверка графики: `python3 tools/prepare_inventory_filter_art.py --check` (Pillow).
Регрессионные тесты на Linux: `bash tools/check-controller.sh`.

Пакеты: [Releases](https://github.com/lightview/fallout2-ce-controller/releases).
Происхождение первого публичного снимка build60 описано в
[publication.md](publication.md). Игровые тесты build61 на Deck и Mac ещё нужны.
