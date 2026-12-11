# Contributing / Участие в разработке

English and Russian reports and pull requests are welcome.

- **Discussions:** ideas, questions and feedback about the controls.
- **Issues:** reproducible bugs or specific feature requests. Include the build,
  platform, game/mod version, language, steps and expected result.
- **Pull requests:** fork this repository, create a branch, and explain the problem,
  resulting behavior and testing. Keep unrelated changes in separate PRs.

The maintainer reviews changes and decides whether to merge them. Opening a PR
does not grant write access to the main branch. Suggestions may be discussed,
revised or declined.

For controller or gameplay changes, run `bash tools/check-controller.sh` on Linux
with C++17, Python 3, Pillow and SDL2 development headers installed. The Controller
preview workflow also builds Linux, Windows and macOS for pull requests. Report
which hardware you tested; passing CI does not replace testing inside the game.
Keep attacks, skill checks, AP costs and item transfers on the native game paths.

After changing `docs/controller-help.json`, run
`python3 tools/generate_controller_help.py` and include the generated files.
Artwork checks use `python3 tools/prepare_inventory_filter_art.py --check`.

Preserve [LICENSE.md](LICENSE.md), existing notices and attribution. This modified
CE fork uses the Sustainable Use License 1.0, including its non-commercial terms.
Contributions must be compatible with those terms. Do not upload Fallout game
archives, saves, credentials or artwork without permission to redistribute it.

## По-русски

В **Discussions** обсуждаем идеи и управление. В **Issues** сообщаем об ошибках:
укажите билд, платформу, версию игры/мода, язык и шаги воспроизведения.
Для изменения кода сделайте fork, отдельную ветку и pull request в `main` этого
репозитория. Опишите проблему, результат исправления и проведённые проверки.
Владелец решает, принять изменение, попросить доработку или закрыть предложение.

Проверки и команды приведены выше. Для правок управления особенно важен тест
в самой игре на реальном устройстве. Сохраняйте штатные проверки навыков,
расход ОД и обработчики игровых действий. Соблюдайте исходную лицензию и авторство;
игровые DAT, сохранения и чужую графику без разрешения в репозиторий не добавляйте.
