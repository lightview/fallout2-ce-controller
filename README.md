# Fallout 2 CE — Controller Preview

[English](README.md) | [Русский](README.ru.md)

A modified fork of [Fallout 2 Community Edition](https://github.com/alexbatalov/fallout2-ce)
focused on playing classic Fallout 2 with Steam Deck controls, while keeping mouse
and keyboard input. This is **build 60 / v0.1.0-alpha.2**, an early testing preview,
not the upstream CE release. It does not include Fallout 2 or its game data.

## What is included

- Controller navigation in menus and character creation, including a QWERTY/ЙЦУКЕН
  name keyboard and repeat when allocating skill points.
- Clickable inventory categories, item details, loot and barter navigation.
- Directional ground-loot selection and View selection for corpses or combat targets.
- Skill targeting, explicit retries, and active-hand use through Down → A.
- R3 animation speeds: Down 1×, Left 2×, Right 3×, Up 5×.
- English and Russian added interface text, with built-in controls Help.

Native attacks, AP costs, item checks and scripts still handle gameplay. This is
not a rebalance pack or a replacement for sfall and its full mod API.

## Controls and language

Open **F1** in the main menu or game. On Deck use **View in the main menu**, or
**L5 → Controls / Language** outside combat. The main-menu Help label is clickable.
Use Left/Right or L1/R1 to turn pages, and B/Esc to close.

**Y on the help screen, L on a keyboard, or its EN/RU button** cycles
`AUTO → ENGLISH → RUSSIAN → AUTO`. This is saved to your existing `fallout2.cfg`:

```ini
[controller]
ui_language=auto
```

Supported values: `auto`, `english`, `russian`. Auto follows `[system] language`;
other game languages use English added labels. Russian labels need Cyrillic fonts
from a Russian game installation. You can always recover English with the ASCII
EN/RU button. A write failure leaves the choice active for this session and shows
an error in Help.

This selects **our added UI only**. Dialogue, item names, movies and game fonts
come from your installed Fallout data. To change the game's own language, install
that localization and set the matching `[system] language` before launching.
Changing a setting alone does not install a translation.

Full guides: [English controls](docs/controls.en.md) · [Русское управление](docs/controls.ru.md).
Original keyboard Help remains on Shift+F1 in the world.

## Install a preview

Use your own legally obtained Fallout 2 installation. Back up your game folder,
configuration and saves before testing. Keep a separate folder for each game/mod.
There is no need to replace a working installation to try this fork.

Download **build 60** from the [Releases page](https://github.com/lightview/fallout2-ce-controller/releases/tag/controller-v0.1.0-alpha.2).
Download the package matching your platform, extract it, read `INSTALL.en.md`,
and put the executable alongside your own `master.dat`, `critter.dat`, `data/`
and `fallout2.cfg`. Keep your existing configuration; the package does not replace it.

### Steam Deck / Linux x86_64

1. Copy your Fallout 2 data to a writable directory on Deck, for example
   `/home/deck/Games/Fallout2-ControllerPreview`.
2. Put `fallout2-ce` there and run `chmod +x fallout2-ce`.
3. Add it as a non-Steam game. Set the working directory to that game-data folder.
   Run it as a native Linux game; Proton is unnecessary.
4. If only a dead virtual controller is detected, disable Steam Input for this
   shortcut so SDL can use the native Deck controller. Trackpads should act as
   mouse and mouse clicks; avoid duplicating native pad actions with key mappings.
5. Open F1 / View on the main menu to learn the controls.

The executable uses SDL2 and zlib. Deck already supplied these for the development
builds; on a conventional Linux desktop install your distribution's SDL2 runtime
and zlib. The CI package is built on Ubuntu 22.04 for x86_64. Other architectures
are not part of this preview.

### Windows x64

Put `fallout2-ce.exe` in your game-data folder and launch it. Mouse/keyboard input
remains available. Controllers use SDL; paddles depend on the hardware/driver.
The Windows preview is not code-signed.

The executable imports the Microsoft Visual C++ runtime. If Windows reports missing
MSVCP140/VCRUNTIME140 DLLs, install the [x64 runtime from Microsoft](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).

### macOS

If a macOS artifact is present, extract the unsigned universal app and follow its
installation guide. Compilation is not a playthrough test. macOS runtime testing
and gamepad mapping still need confirmation. Source development works independently
of binary availability; see [Mac handoff](docs/mac-handoff.md).

## Compatibility and known limits

- Manual gameplay testing so far used the author's Steam Deck setup and installed
  Fallout 2 Expansion Version data. This does not certify every EV feature.
- Vanilla Fallout 2 and other CE-compatible data are intended targets; Nevada,
  Sonora, Resurrection, Fallout 1 and other conversions need separate testing.
  This is a Fallout 2 CE fork, not a universal launcher or Fallout 1 engine.
- sfall DLL hooks and all sfall extensions are not implemented. Do not copy an
  arbitrary sfall mod list and assume it works.
- Save files and mod data are not included. Do not assume saves from every other
  engine/mod combination are interchangeable. Keep backups.
- The full Deck layout uses rear paddles. Ordinary controllers do not have every
  shortcut; use the mouse/keyboard for unavailable actions. There is no complete
  in-game remapping editor yet.
- This preview needs visual/gameplay testing in both languages on real hardware.
  Automated controller tests and compilation do not cover a full campaign.

Report bugs via [Issues](https://github.com/lightview/fallout2-ce-controller/issues),
including build number, platform, game/mod version, UI/game language, reproduction
steps, expected behavior, and a screenshot or relevant log excerpt. Remove personal
paths from logs before sharing them.

Ideas and questions: [Discussions](https://github.com/lightview/fallout2-ce-controller/discussions). Code changes: fork the repository and open a pull request; the maintainer decides what to merge. See [CONTRIBUTING.md](CONTRIBUTING.md).

## Build and contribute

```sh
git clone https://github.com/lightview/fallout2-ce-controller.git
cd fallout2-ce-controller
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --config Release --parallel
```

For Linux with system SDL2/zlib add `-DFALLOUT_VENDORED=OFF`. On Linux, controller
regression tests run with `bash tools/check-controller.sh` (C++17, Python 3 and
SDL2 development headers required). The preview CI builds Linux, Windows and a macOS universal app. The previous
preview passed all three platforms; build60 also verifies the new artwork inputs.

Help has a shared UTF-8 catalog in `docs/controller-help.json`; run
`python3 tools/generate_controller_help.py` after editing it. This generates CP1251
in-game strings and both Markdown guides. Existing native game fonts require the
CP1251 encoding; the repository documentation stays UTF-8.

Development history: [DEVNOTES.md](DEVNOTES.md). Technical details:
[front end](docs/controller-front-end.md), [loot](docs/controller-ground-loot.md),
[targets](docs/controller-combat-targets.md), [skills](docs/controller-skill-targets.md),
[speed](docs/controller-animation-speed.md).

## Attribution and distribution

This is a **modified** version of alexbatalov's Fallout 2 CE, distributed under its
[Sustainable Use License 1.0](LICENSE.md). Preserve its notices and terms. It is not
affiliated with the original Fallout developers or the upstream CE maintainers.
See [NOTICE.md](NOTICE.md) for modifications and third-party artwork provenance.

**Current artwork:** build60 replaces every filter button and panel with
[project-generated images](docs/generated-inventory-art.md), including a new palette.
Text-only prompts, original generated sources and preparation hashes are included.
The current source snapshot contains no borrowed Inventory Filter sprites. Earlier
private development commits still contain the former reference assets; a source
archive exports only the current tree, without Git history. See [NOTICE.md](NOTICE.md).


This public repository starts from a clean build60 snapshot. The earlier private development history was not imported. See [snapshot provenance](docs/publication.md).
