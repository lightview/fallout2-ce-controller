# Clean public snapshot — build60

Public repository: https://github.com/lightview/fallout2-ce-controller

This document describes the initial build 60 only. Build 61 uses [Inventory Filter artwork with permission](../NOTICE.md).

This repository starts from the verified `v0.1.0-alpha.2-build60-source.zip`
snapshot. The archive SHA256 is
`4f1b113832cb277d98eb053183c59f8b48c342145f64ca4714cead2403a687b4`.
The original compiled source commit was
`dc8db15afa1c1b17f66a6aae05b5f4e9957ea201` in the separate private development
repository. That commit ID is provenance, not an ancestor of this public history.

Engine source (`src/`), generated/prepared artwork (`art/`), regression tests,
CMake files and platform sources are preserved byte-for-byte from that snapshot.
Public-facing documentation and repository links are updated; contribution and
pull-request guidance is added, and Controller preview CI also runs for PRs.

The first release reuses the already validated build60 binaries for Linux/Deck,
Windows x64 and universal macOS. Their archive checksums remain unchanged.
The source ZIP asset records the original exact build inputs; GitHub's automatic
source archives additionally include these public-repository documentation changes.

No earlier branches, tags, commits, release drafts, Actions logs or local game data
were imported. Earlier development notes are text descriptions only. Previous
Inventory Filter reference images are not present in this source snapshot.
Build 60 graphics provenance is in `art/reference/controller-ui-v1.provenance.json`.

The original private repository remains separate. Existing clones of it must not
force-push their old history here. For public development, make a fresh clone:

```sh
git clone https://github.com/lightview/fallout2-ce-controller.git
cd fallout2-ce-controller
```

## По-русски

Публичная история начинается с чистого снимка build60. Игровой код, тесты и новая
графика совпадают с проверенным исходным архивом. Старые коммиты и теги, прежние
иконки, игровые данные и сохранения не переносились. Готовые бинарники build60
не пересобирались и сохраняют исходные контрольные суммы.

Для продолжения разработки с Mac или другого компьютера клонируйте этот новый
репозиторий. Прежний приватный клон можно оставить как архив разработки;
отправлять из него старые ветки или выполнять force push сюда не нужно.
